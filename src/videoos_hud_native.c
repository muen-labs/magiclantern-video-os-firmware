/*
 * Video OS native LiveView header (70D, 6D).
 *
 * First proof for the accepted minimal HUD: a compact dark top strip with
 * two real L/R audio meters, STBY/REC + HH:MM:SS:FF, and the white RAW tag.
 * It uses BMP drawing in autoexec, not the LVGL menu renderer.  The stock
 * bottom bar is intentionally left alone for this first on-camera trial.
 */

#include "dryos.h"
#include "bmp.h"
#include "lens.h"
#include "lvinfo.h"
#include "menu.h"
#include "audio.h"
#include "fps.h"
#include "propvalues.h"
#include "config.h"
#include "consts.h"
#include "zebra.h"
#include "videoos_hud_native.h"
#include "videoos_tally.h"

#ifdef FEATURE_VIDEOOS_HUD_NATIVE

#define VON_W 720
#define VON_BAR_H 32

#define VON_VU_X 4
#define VON_VU_Y 4
#define VON_VU_W 160

/* FULL is the default for this first proof so the meters can be inspected
 * immediately.  RED ONLY follows the accepted automatic-reveal behaviour. */
CONFIG_INT("videoos.hud.vu", videoos_hud_vu_mode, 1);
CONFIG_INT(VIDEOOS_TALLY_ENABLED_KEY, videoos_tally_enabled, 0);

static int vo70_drawn;
static int vo70_drawn_y;
static int vo70_prev_recording;
static uint32_t vo70_rec_start_ms;
static uint32_t vo70_last_draw_ms;
static int vo70_status_state = -1;
static int vo70_status_x;
static int vo70_status_w;
static volatile int vo70_write_speed_x100 = -1;
static volatile int vo70_write_speed_fits;
static int vo70_vu_drawn;
static int vo70_tally_frame_on;
static int vo70_tally_y;

void videoos_hud_native_write_speed_update(int speed_x100, int fits)
{
    vo70_write_speed_x100 = speed_x100;
    vo70_write_speed_fits = fits;
}

static int vo70_active(void)
{
    return lv && is_movie_mode() && !gui_menu_shown() && get_global_draw();
}

static void vo70_centered_text(uint32_t font, int y, int width, const char *text)
{
    int w = bmp_string_width(font, text);
    bmp_printf(font, (width - w) / 2, y, "%s", text);
}

static void vo70_timecode(char *buf, size_t buf_size)
{
    uint32_t elapsed_ms = 0;
    if (RECORDING && vo70_rec_start_ms)
    {
        uint32_t now = get_ms_clock();
        if (now >= vo70_rec_start_ms) elapsed_ms = now - vo70_rec_start_ms;
    }

    uint32_t seconds = elapsed_ms / 1000;

    /* HH:MM:SS only.  The old frame field was derived from a coarse camera
     * clock, not the MLV frame counter, so it could not be trusted as FF.
     * ML's tiny printf path does not render %u; use signed integers. */
    int hh = (int)(seconds / 3600);
    int mm = (int)((seconds / 60) % 60);
    int ss = (int)(seconds % 60);
    snprintf(buf, buf_size, "%02d:%02d:%02d", hh, mm, ss);
}

static void vo70_update_recording_clock(void)
{
    int recording = RECORDING ? 1 : 0;
    if (recording && !vo70_prev_recording)
        vo70_rec_start_ms = get_ms_clock();
    if (!recording)
        vo70_rec_start_ms = 0;
    vo70_prev_recording = recording;
}

static void vo70_draw_vu(int bar_y, int tally_on)
{
    uint8_t bg = tally_on ? COLOR_RED : COLOR_BLACK;
    int quiet = 0;
    if (sound_recording_enabled())
    {
        struct audio_level *levels = get_audio_levels();
        int db0 = audio_level_to_db(levels[0].peak_fast);
        int db1 = audio_level_to_db(levels[1].peak_fast);
        quiet = videoos_hud_vu_mode == 0 && db0 < -3 && db1 < -3;
    }

    if (!sound_recording_enabled() || quiet)
    {
        if (vo70_vu_drawn)
        {
            bmp_fill(bg, 0, bar_y + VON_VU_Y, 248, 24);
            vo70_vu_drawn = 0;
        }
        return;
    }

    vo70_vu_drawn = 1;
    audio_draw_hud_meters(VON_VU_X, bar_y + VON_VU_Y, VON_VU_W, bg);
}

static void vo70_draw_status(int bar_y, int tally_on)
{
    char tc[16];
    vo70_timecode(tc, sizeof(tc));

    uint8_t bg = tally_on ? COLOR_RED : COLOR_BLACK;
    uint32_t state_font = FONT(FONT_MED,
                               RECORDING ? (tally_on ? COLOR_WHITE : COLOR_RED) : COLOR_GREEN1,
                               bg);
    uint32_t tc_font = FONT(FONT_MED, COLOR_WHITE, bg);
    const char *state = RECORDING ? "REC" : "STBY";
    int state_w = bmp_string_width(state_font, state);
    int tc_w = bmp_string_width(tc_font, tc);
    int gap = 8;
    int dot_w = RECORDING ? 12 : 0;
    int total = dot_w + state_w + gap + tc_w;
    int x = (VON_W - total) / 2;
    int y = bar_y + (VON_BAR_H - fontspec_font(state_font)->height) / 2;

    /* Clear only the previous state/timecode box when STBY <-> REC changes
     * its width (the REC dot makes it wider).  Normal timecode ticks have a
     * fixed width and redraw in place. */
    int recording = RECORDING ? 1 : 0;
    if (vo70_status_state >= 0 && vo70_status_state != recording)
        bmp_fill(bg, vo70_status_x, bar_y, vo70_status_w, VON_BAR_H);

    if (RECORDING)
    {
        fill_circle(x + 3, bar_y + VON_BAR_H / 2, 3,
                    tally_on ? COLOR_WHITE : COLOR_RED);
        x += dot_w;
    }
    bmp_printf(state_font, x, y, "%s", state);
    x += state_w + gap;
    bmp_printf(tc_font, x, y, "%s", tc);
    vo70_status_state = recording;
    vo70_status_x = (VON_W - total) / 2;
    vo70_status_w = total;
}

static void vo70_tally_paint_frame(int top)
{
    const int e = VIDEOOS_TALLY_EDGE;
    const int w = VON_W;
    const int h = VIDEOOS_TALLY_HEIGHT;
    if (top + e >= h - e) return;
    bmp_fill(COLOR_RED, 0, top, w, e);
    bmp_fill(COLOR_RED, 0, top + e, e, h - top - e);
    bmp_fill(COLOR_RED, w - e, top + e, e, h - top - e);
    bmp_fill(COLOR_RED, 0, h - e, w, e);
}

static void vo70_tally_erase_frame(int top, int restore_hud_background)
{
    const int e = VIDEOOS_TALLY_EDGE;
    const int w = VON_W;
    const int h = VIDEOOS_TALLY_HEIGHT;
    bmp_fill(restore_hud_background ? COLOR_BLACK : COLOR_EMPTY,
             0, top, w, e);
    if (top + e < h - e)
    {
        bmp_fill(COLOR_EMPTY, 0, top + e, e, h - top - e);
        bmp_fill(COLOR_EMPTY, w - e, top + e, e, h - top - e);
    }
    bmp_fill(COLOR_EMPTY, 0, h - e, w, e);
    vo70_tally_frame_on = 0;
}

static void vo70_draw_top(void)
{
    int y = get_ml_topbar_pos();
    uint32_t now = get_ms_clock();
    int first = !vo70_drawn || y != vo70_drawn_y;
    int resumed = vo70_drawn && (uint32_t)(now - vo70_last_draw_ms) > 500;
    if (first && vo70_tally_frame_on)
        vo70_tally_erase_frame(vo70_tally_y, 0);
    if (first && vo70_drawn)
    {
        /* Also repairs the old location if the screen layout changes. */
        bmp_fill(COLOR_EMPTY, 0, vo70_drawn_y, VON_W, VON_BAR_H);
    }

    vo70_update_recording_clock();
    /* While Tally is active the entire HUD header is the recording surface.
     * Use the same solid red as the frame and switch information to
     * high-contrast white/yellow/black so every field remains readable. */
    int tally_on = RECORDING && videoos_tally_enabled;
    uint8_t bg = tally_on ? COLOR_RED : COLOR_BLACK;
    int bg_changed = tally_on != vo70_tally_frame_on;
    /* Do not clear and redraw the whole strip every tick: that was visibly
     * flickering on the camera.  Repaint the background only on first use,
     * layout/menu change, or recording/tally transition. */
    if (first || resumed || bg_changed)
        bmp_fill(bg, 0, y, VON_W, VON_BAR_H);
    vo70_draw_vu(y, tally_on);
    vo70_draw_status(y, tally_on);

    uint32_t raw_font = FONT(FONT_MED_LARGE, COLOR_WHITE, bg);
    int raw_w = bmp_string_width(raw_font, "RAW");
    int raw_x = VON_W - 12 - raw_w;
    int raw_y = y + (VON_BAR_H - fontspec_font(raw_font)->height) / 2;
    bmp_printf(raw_font, raw_x, raw_y, "RAW");

    int info_x = raw_x - 12;
    #ifdef EFIC_CELSIUS
    int temp = EFIC_CELSIUS;
    /* Always show the live EFIC temperature left of RAW.  It is useful for
     * monitoring heat even below the original 50 C warning threshold. */
    uint8_t temp_fg;
    if (tally_on)
        temp_fg = temp >= 60 ? COLOR_BLACK :
                  temp >= 50 ? COLOR_YELLOW : COLOR_WHITE;
    else
        temp_fg = temp >= 60 ? COLOR_RED :
                  temp >= 50 ? COLOR_ORANGE : COLOR_WHITE;
    uint32_t tf = FONT(FONT_MED, temp_fg, bg);
    int tw = bmp_string_width(tf, "100"SYM_DEGREE"C");
    info_x -= tw;
    bmp_printf(tf, info_x,
               y + (VON_BAR_H - fontspec_font(tf)->height) / 2,
               "%3d"SYM_DEGREE"C", temp);
    info_x -= 12;
    #endif

    if (vo70_write_speed_x100 >= 0)
    {
        int speed = vo70_write_speed_x100;
        char sbuf[20];
        snprintf(sbuf, sizeof(sbuf), "%5d.%dMB/s", speed / 100, (speed / 10) % 10);
        uint8_t speed_fg;
        if (tally_on)
            speed_fg = vo70_write_speed_fits ? COLOR_WHITE : COLOR_YELLOW;
        else
            speed_fg = vo70_write_speed_fits ? COLOR_GREEN1 : COLOR_ORANGE;
        uint32_t sf = FONT(FONT_MED, speed_fg, bg);
        info_x -= bmp_string_width(sf, sbuf);
        bmp_printf(sf, info_x,
                   y + (VON_BAR_H - fontspec_font(sf)->height) / 2,
                   "%s", sbuf);
    }

    /* Optional recording tally: the native HUD owns all four edges, so no
     * loadable module is needed.  Paint on transition, not every tick. */
    if (tally_on)
    {
        if (first || resumed || bg_changed)
            vo70_tally_paint_frame(y);
        vo70_tally_frame_on = 1;
        vo70_tally_y = y;
    }
    else if (vo70_tally_frame_on)
    {
        vo70_tally_erase_frame(vo70_tally_y, 1);
    }

    vo70_drawn = 1;
    vo70_drawn_y = y;
    vo70_last_draw_ms = now;
}

void videoos_hud_native_audio_tick(void)
{
    if (vo70_active())
        vo70_draw_top();
    else if (vo70_tally_frame_on)
        vo70_tally_erase_frame(vo70_tally_y, 0);
}

int videoos_hud_native_redraw(int top, int bottom)
{
    if (!top || bottom)
        return 0;

    if (vo70_active())
    {
        vo70_draw_top();
        return 1;
    }

    if (vo70_drawn)
    {
        bmp_fill(COLOR_EMPTY, 0, vo70_drawn_y, VON_W, VON_BAR_H);
        vo70_drawn = 0;
        vo70_status_state = -1;
    }
    if (vo70_tally_frame_on)
        vo70_tally_erase_frame(vo70_tally_y, 0);
    if (!RECORDING)
    {
        vo70_prev_recording = 0;
        vo70_rec_start_ms = 0;
    }
    return 0;
}

#else

int videoos_hud_native_redraw(int top, int bottom)
{
    (void)top;
    (void)bottom;
    return 0;
}

void videoos_hud_native_write_speed_update(int speed_x100, int fits)
{
    (void)speed_x100;
    (void)fits;
}

void videoos_hud_native_audio_tick(void)
{
}

#endif
