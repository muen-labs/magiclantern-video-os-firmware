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
#include "gui-common.h"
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
/* 700D is the dedicated 4K-class shooter profile: its in-core tally starts
 * enabled.  70D/6D keep the original opt-in default. */
#if defined(CONFIG_700D)
#define VIDEOOS_TALLY_DEFAULT 1
#else
#define VIDEOOS_TALLY_DEFAULT 0
#endif
CONFIG_INT(VIDEOOS_TALLY_ENABLED_KEY, videoos_tally_enabled, VIDEOOS_TALLY_DEFAULT);
CONFIG_INT("videoos.quick_modal.request", videoos_quick_modal_request, 0);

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
static int vo70_bottom_synced;

void videoos_hud_native_write_speed_update(int speed_x100, int fits)
{
    vo70_write_speed_x100 = speed_x100;
    vo70_write_speed_fits = fits;
}

static int vo70_active(void)
{
    /* 700D/70D expose Canon's Q menu as gui_state 9, but 6D's gui_state is
     * not equivalent; its boolean UNAVI flag works there.  Using the 700D/
     * 70D gui_state test on 6D hid the strip in ordinary LiveView. */
#if defined(CONFIG_6D)
    return lv && is_movie_mode() && !gui_menu_shown() && !UNAVI &&
           get_global_draw();
#else
    return lv && is_movie_mode() && !gui_menu_shown() &&
           gui_state == GUISTATE_IDLE && get_global_draw();
#endif
}

int videoos_hud_native_is_active(void)
{
    return vo70_active();
}

#if defined(CONFIG_700D)
/* 700D icon rail, visually matching the EOS M HUD: three 58px circles at the
 * right edge.  Q opens Canon Q, layout-grid opens the LVGL quick landing and
 * settings opens the Video OS menu.  Kept in the core autoexec so it does
 * not depend on a loadable HUD module. */
#define VON_RAIL_W 58
#define VON_RAIL_X 646
#define VON_RAIL_HIT_PAD 8
#define VON_RAIL_Q_Y 116
#define VON_RAIL_GRID_Y 202
#define VON_RAIL_SETTINGS_Y 288

static int vo70_rail_drawn;
static int vo70_rail_touch_active;
static int vo70_rail_touch_consumed;
static uint32_t vo70_rail_touch_at_ms;

static int vo70_rail_sqrt(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

static void vo70_rail_circle(int colour, int x, int y, int d)
{
    int d2 = d * d;
    for (int row = 0; row < d; row++)
    {
        int dy = 2 * row + 1 - d;
        int dx = vo70_rail_sqrt(d2 - dy * dy);
        int left = (d - dx) / 2;
        int right = (d + dx - 1) / 2;
        if (right >= left)
            bmp_fill(colour, x + left, y + row, right - left + 1, 1);
    }
}

static void vo70_rail_draw_q(int x, int y)
{
    vo70_rail_circle(COLOR_TRANSPARENT_BLACK, x, y, VON_RAIL_W);
    uint32_t font = FONT(FONT_LARGE, COLOR_WHITE, COLOR_BLACK);
    int tw = bmp_string_width(font, "Q");
    int th = fontspec_font(font)->height;
    bmp_printf(font, x + (VON_RAIL_W - tw) / 2,
               y + (VON_RAIL_W - th) / 2, "Q");
}

static void vo70_rail_draw_grid(int x, int y)
{
    int ox = x + 15;
    int oy = y + 15;
    for (int row = 0; row < 2; row++)
        for (int col = 0; col < 2; col++)
            bmp_draw_rect_chamfer(COLOR_WHITE, ox + col * 15,
                                  oy + row * 15, 12, 12, 3, 1);
}

static void vo70_rail_draw_settings(int x, int y)
{
    int ox = x + 14;
    int oy = y + 14;
    draw_line(ox + 12, oy + 8,  ox + 29, oy + 8,  COLOR_WHITE);
    draw_line(ox + 12, oy + 9,  ox + 29, oy + 9,  COLOR_WHITE);
    draw_circle(ox + 7, oy + 8, 5, COLOR_WHITE);
    draw_circle(ox + 7, oy + 8, 4, COLOR_WHITE);
    draw_line(ox + 1, oy + 21, ox + 16, oy + 21, COLOR_WHITE);
    draw_line(ox + 1, oy + 22, ox + 16, oy + 22, COLOR_WHITE);
    draw_circle(ox + 22, oy + 21, 5, COLOR_WHITE);
    draw_circle(ox + 22, oy + 21, 4, COLOR_WHITE);
}

static int vo70_rail_active(void)
{
    return vo70_active() && !RECORDING;
}

static int vo70_rail_hit(int px, int py, int y)
{
    return px >= VON_RAIL_X - VON_RAIL_HIT_PAD &&
           px < VON_RAIL_X + VON_RAIL_W + VON_RAIL_HIT_PAD &&
           py >= y - VON_RAIL_HIT_PAD &&
           py < y + VON_RAIL_W + VON_RAIL_HIT_PAD;
}

static void vo70_rail_clear(void)
{
    if (vo70_rail_drawn)
    {
        bmp_fill(COLOR_EMPTY, VON_RAIL_X - 2, VON_RAIL_Q_Y - 2,
                 VON_RAIL_W + 4,
                 VON_RAIL_SETTINGS_Y + VON_RAIL_W - VON_RAIL_Q_Y + 4);
        vo70_rail_drawn = 0;
    }
    vo70_rail_touch_active = 0;
    vo70_rail_touch_consumed = 0;
}

static void vo70_rail_reset_touch(void)
{
    vo70_rail_touch_active = 0;
    vo70_rail_touch_consumed = 0;
}

void videoos_hud_native_redraw_rail(void)
{
    if (!vo70_rail_active())
    {
        vo70_rail_clear();
        return;
    }

    /* Touch-up may be consumed elsewhere while opening the menu. */
    if (vo70_rail_touch_active &&
        (uint32_t)(get_ms_clock() - vo70_rail_touch_at_ms) > 500)
        vo70_rail_reset_touch();

    vo70_rail_draw_q(VON_RAIL_X, VON_RAIL_Q_Y);

    vo70_rail_circle(COLOR_TRANSPARENT_BLACK, VON_RAIL_X, VON_RAIL_GRID_Y,
                     VON_RAIL_W);
    vo70_rail_draw_grid(VON_RAIL_X, VON_RAIL_GRID_Y);

    vo70_rail_circle(COLOR_TRANSPARENT_BLACK, VON_RAIL_X, VON_RAIL_SETTINGS_Y,
                     VON_RAIL_W);
    vo70_rail_draw_settings(VON_RAIL_X, VON_RAIL_SETTINGS_Y);
    vo70_rail_drawn = 1;
}

int videoos_hud_native_handle_event(struct event *event)
{
    /* 700D has a free SET button in Movie LiveView.  Use it for the quick
     * landing; Trash deliberately falls through to the normal Video OS home. */
    if (!IS_FAKE(event) && event->param == BGMT_PRESS_SET && vo70_active())
    {
        set_config_var("videoos.quick_modal.request", 1);
        gui_open_menu();
        lens_display_set_dirty();
        return 0;
    }

    if (!vo70_rail_active())
    {
        vo70_rail_reset_touch();
        return 1;
    }

    switch (event->param)
    {
        case BGMT_TOUCH_1_FINGER:
        {
            int x, y;
            if (!gui_touch_get_xy(event, &x, &y))
                return 1;
            vo70_rail_touch_at_ms = get_ms_clock();
            if (vo70_rail_touch_active)
                return vo70_rail_touch_consumed ? 0 : 1;
            vo70_rail_touch_active = 1;
            vo70_rail_touch_consumed = 0;

            if (vo70_rail_hit(x, y, VON_RAIL_Q_Y))
            {
                vo70_rail_touch_consumed = 1;
                fake_simple_button(BGMT_Q);
                lens_display_set_dirty();
                return 0;
            }
            if (vo70_rail_hit(x, y, VON_RAIL_GRID_Y))
            {
                vo70_rail_touch_consumed = 1;
                set_config_var("videoos.quick_modal.request", 1);
                gui_open_menu();
                lens_display_set_dirty();
                return 0;
            }
            if (vo70_rail_hit(x, y, VON_RAIL_SETTINGS_Y))
            {
                vo70_rail_touch_consumed = 1;
                gui_open_menu();
                lens_display_set_dirty();
                return 0;
            }
            return 1;
        }
        case BGMT_UNTOUCH_1_FINGER:
            if (vo70_rail_touch_consumed)
            {
                vo70_rail_reset_touch();
                return 0;
            }
            vo70_rail_reset_touch();
            return 1;
        default:
            return 1;
    }
}
#else
void videoos_hud_native_redraw_rail(void) {}
int videoos_hud_native_handle_event(struct event *event)
{
    (void)event;
    return 1;
}
#endif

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

static void vo70_draw_vu(int bar_y)
{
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
            bmp_fill(COLOR_BLACK, 0, bar_y + VON_VU_Y, 248, 24);
            vo70_vu_drawn = 0;
        }
        return;
    }

    vo70_vu_drawn = 1;
    audio_draw_hud_meters(VON_VU_X, bar_y + VON_VU_Y, VON_VU_W);
}

static void vo70_draw_status(int bar_y)
{
    char tc[16];
    vo70_timecode(tc, sizeof(tc));

    uint32_t state_font = FONT(FONT_MED, RECORDING ? COLOR_RED : COLOR_GREEN1, COLOR_BLACK);
    uint32_t tc_font = FONT(FONT_MED, COLOR_WHITE, COLOR_BLACK);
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
        bmp_fill(COLOR_BLACK, vo70_status_x, bar_y, vo70_status_w, VON_BAR_H);

    if (RECORDING)
    {
        fill_circle(x + 3, bar_y + VON_BAR_H / 2, 3, COLOR_RED);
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
    /* Header stays black: red top line starts just below the 32px strip. */
    const int line_y = top + VON_BAR_H;
    if (line_y + e >= h - e) return;
    bmp_fill(COLOR_RED, 0, line_y, w, e);
    bmp_fill(COLOR_RED, 0, line_y + e, e, h - line_y - e);
    bmp_fill(COLOR_RED, w - e, line_y + e, e, h - line_y - e);
    bmp_fill(COLOR_RED, 0, h - e, w, e);
}

static void vo70_tally_erase_frame(int top)
{
    const int e = VIDEOOS_TALLY_EDGE;
    const int w = VON_W;
    const int h = VIDEOOS_TALLY_HEIGHT;
    const int line_y = top + VON_BAR_H;
    if (line_y + e < h - e)
    {
        bmp_fill(COLOR_EMPTY, 0, line_y, w, e);
        bmp_fill(COLOR_EMPTY, 0, line_y + e, e, h - line_y - e);
        bmp_fill(COLOR_EMPTY, w - e, line_y + e, e, h - line_y - e);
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
    if (first) vo70_bottom_synced = 0;
    if (first && vo70_tally_frame_on)
        vo70_tally_erase_frame(vo70_tally_y);
    if (first && vo70_drawn)
    {
        /* Also repairs the old location if the screen layout changes. */
        bmp_fill(COLOR_EMPTY, 0, vo70_drawn_y, VON_W, VON_BAR_H);
    }

    vo70_update_recording_clock();
    /* Do not clear and redraw the whole strip every tick: that was visibly
     * flickering on the camera.  Text uses opaque background glyphs, VU
     * draws its own background.  Only paint the full background on first
     * use, after a layout change, or when returning from the menu. */
    if (first || resumed)
        bmp_fill(COLOR_BLACK, 0, y, VON_W, VON_BAR_H);
    vo70_draw_vu(y);
    vo70_draw_status(y);

    uint32_t raw_font = FONT(FONT_MED_LARGE, COLOR_WHITE, COLOR_BLACK);
    int raw_w = bmp_string_width(raw_font, "RAW");
    int raw_x = VON_W - 12 - raw_w;
    int raw_y = y + (VON_BAR_H - fontspec_font(raw_font)->height) / 2;
    bmp_printf(raw_font, raw_x, raw_y, "RAW");

    int info_x = raw_x - 12;
    #ifdef EFIC_CELSIUS
    int temp = EFIC_CELSIUS;
    /* Always show the live EFIC temperature left of RAW.  It is useful for
     * monitoring heat even below the original 50 C warning threshold. */
    uint32_t tf = FONT(FONT_MED,
                       temp >= 60 ? COLOR_RED :
                       temp >= 50 ? COLOR_ORANGE : COLOR_WHITE,
                       COLOR_BLACK);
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
        uint32_t sf = FONT(FONT_MED,
                           vo70_write_speed_fits ? COLOR_GREEN1 : COLOR_ORANGE,
                           COLOR_BLACK);
        info_x -= bmp_string_width(sf, sbuf);
        bmp_printf(sf, info_x,
                   y + (VON_BAR_H - fontspec_font(sf)->height) / 2,
                   "%s", sbuf);
    }

    /* Optional recording tally: the native HUD owns all four edges, so no
     * loadable module is needed.  Paint on transition, not every tick. */
    if (RECORDING && videoos_tally_enabled)
    {
        /* Reassert every HUD tick: camera/other overlay redraws can erase
         * parts of a one-shot border, which made it appear intermittently. */
        vo70_tally_paint_frame(y);
        vo70_tally_frame_on = 1;
        vo70_tally_y = y;
    }
    else if (vo70_tally_frame_on)
    {
        vo70_tally_erase_frame(vo70_tally_y);
    }

    vo70_drawn = 1;
    vo70_drawn_y = y;
    vo70_last_draw_ms = now;

    /*
     * LiveView's stock bottom bar normally has its own, later slot in the
     * display loop.  On boot that made the custom header appear first and
     * the bottom strip follow noticeably later.  Draw the stock bottom bar
     * once here, while we already hold BMP_LOCK and have just activated the
     * native header.  should_draw_bottom_bar() keeps its normal guards; if
     * it is not ready yet, the following audio ticks retry until it is.
     */
    if (!vo70_bottom_synced && should_draw_bottom_bar())
    {
        draw_ml_bottombar();
        vo70_bottom_synced = 1;
    }
}

void videoos_hud_native_audio_tick(void)
{
    if (vo70_active())
        vo70_draw_top();
    else
    {
        vo70_bottom_synced = 0;
        if (vo70_tally_frame_on)
            vo70_tally_erase_frame(vo70_tally_y);
    }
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
    vo70_bottom_synced = 0;
    if (vo70_tally_frame_on)
        vo70_tally_erase_frame(vo70_tally_y);
    if (!RECORDING)
    {
        vo70_prev_recording = 0;
        vo70_rec_start_ms = 0;
    }

    /* The native header owns the top strip in Movie LiveView even while it is
     * deliberately hidden for Canon's Q/INFO UI.  Do not let update_lens_display
     * fall through to draw_ml_topbar(): that stock ML strip couples with the
     * native HUD and leaks through Canon's overlay. */
    return lv && is_movie_mode();
}

#else

int videoos_hud_native_is_active(void) { return 0; }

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

void videoos_hud_native_redraw_rail(void) {}
int videoos_hud_native_handle_event(struct event *event)
{
    (void)event;
    return 1;
}

#endif
