/*
 * Canon-style video-only menu, first LVGL camera preview.
 *
 * This is the VIDEO MENU prototype drawn with LVGL: icon tabs, numbered
 * pages, two-column rows, an inline choice list, the outside-border green
 * cursor and the bottom help bar.
 *
 * RAW capture and the Screen tab's live overlays/scopes are wired through
 * ML's menu API.  The remaining rows still carry the React prototype's
 * presentation state; the stock ML menus remain the fallback for real
 * settings that have not been wired here yet.
 */
#include <dryos.h>
#include <menu.h>
#include <property.h>
#include <lens.h>
#include <shoot.h>
#ifdef MODULE
#include <module.h>
#include <config.h>
#endif
#include <stdio.h>
#include <string.h>

/* Core-backed camera identity; also stubbed by the host render test. */
extern int is_camera(const char *model, const char *version);

#include "lvgl.h"
#include "lvgl_port.h"
#include "lvgl_font.h"
#include "canon_menu.h"
#include "canon_menu_data.h"
#include "canon_i18n.h"

/* fps-engio.c: base camera shutter and the timer-tick-to-time conversion. */
extern int get_current_shutter_reciprocal_x1000(void);
extern int get_shutter_speed_us_from_timer(int timer);
extern int shutter_finetune_get_adjusted_timer(void);
extern int fps_get_current_x1000(void);
extern int __recording;
extern int __recording_custom;
extern int auto_iso_range;
#ifdef MODULE
/* Core helper in propvalues.c (weak, so the module still loads on a core
 * without it).  Uses the core's PROP_VIDEO_MODE snapshot from boot. */
extern WEAK_FUNC(ret_0) int videoos_set_movie_mode(int resolution, int fps);
#else
extern int videoos_set_movie_mode(int resolution, int fps);
#endif
static void overlay_set_value(const char *id, const char *text);

/* Core config API: the Video OS SD rows control the real sd_clock module. */
extern int get_config_var(const char *name);
extern int set_config_var(const char *name, int new_value);
extern void config_save(void);

#ifdef MODULE
CONFIG_INT("videoos.menu_beep", videoos_menu_beep, 1);
#else
int videoos_menu_beep = 1;
#endif

#ifdef MODULE
#include <beep.h>
extern int beep_enabled;
/* Short ML beep as feedback for accepted touch / menu actions.  beep()
 * itself honours the ML safety gate (no beep while recording or in movie
 * LiveView with Canon audio, unless "Beep in movie mode" is enabled) and
 * beep_enabled.  The host test has no audio backend. */
static void videoos_feedback_beep(void)
{
    if (beep_enabled && videoos_menu_beep && !__recording && !__recording_custom)
        beep();
}
#else
static void videoos_feedback_beep(void)
{
}
#endif

LV_FONT_DECLARE(ml_font_sans_14)
LV_FONT_DECLARE(ml_font_sans_16)
LV_FONT_DECLARE(ml_font_sans_18)
LV_FONT_DECLARE(ml_font_sans_20)
LV_FONT_DECLARE(ml_font_sans_22)
LV_FONT_DECLARE(ml_font_sans_24)
LV_FONT_DECLARE(ml_font_sans_28)
LV_FONT_DECLARE(ml_font_sans_32)

#define C_SCREEN      0x0c0d0e
#define C_TOPBAR      0x121212
#define C_PAGEBAR     0x101112
#define C_ROW         0x0f1112
#define C_ROW_ACTIVE  0x111416
#define C_TEXT        0xe6e6e6
#define C_TEXT_ACTIVE 0xf0f0f0
#define C_DIM         0x8a8a8a
#define C_FAINT       0x666666
#define C_BORDER      0x333638
#define C_LINE        0x292b2d
#define C_WARN        0xe76d00  /* COLOR_ORANGE: warning/advice text only */
#define C_GREEN       0x01ad01
#define C_PANEL       0x121416
#define C_OPTION      0x131517
#define C_OPTION_ON   0x24272a
#define C_TRACK_OFF   0x222426
#define C_SWITCH_OFF  0x3b3f42

/* FontAwesome angle-right (LV_SYMBOL_RIGHT, U+F054), a plain right chevron. */
#define CHEVRON_RIGHT "\xEF\x81\x94"

#define CANON_TAB_SLOTS      7
#define CANON_PAGE_SLOTS     5
#define CANON_ROW_SLOTS      7
#define CANON_OPTION_SLOTS   6
#define CANON_MAX_Y_70D       1222
#define CANON_MAX_Y_6D        1216

/* Camera-test scale: 28px primary text (was 20), 48px rows (was 37).
 * Seven rows fit; longer pages scroll to keep the focused row visible. */
#define TOPBAR_H     52
#define PAGEBAR_Y    52
#define PAGEBAR_H    44
#define ROW_X        0
#define ROW_Y        96
#define ROW_W        720
#define ROW_H        48
#define ROW_LABEL_X  28
#define ROW_LABEL_W  288
#define ROW_VALUE_X  322
#define ROW_VALUE_W  330
#define ROW_ICON_X   680
#define BOTTOM_Y     432
#define ACCORDION_X  298
#define ACCORDION_W  422
#define OPTION_X     (ACCORDION_X + 2)
#define OPTION_W     (720 - OPTION_X - 2)
#define OPTION_H     46
#define OPTION_Y     (ROW_Y + ROW_H + 2)

/*
 * Video OS-only palette.  Each pair is anchored to the portable ML 8-bit
 * palette, so the small LCD can show it without losing the intended colour.
 * The simplified ML menu renderer has its own fixed blue THEME_ACCENT and
 * never reads this list.
 */
struct video_theme_tokens
{
    const char *label;
    uint32_t accent;
    uint32_t light;
};

static const struct video_theme_tokens video_themes[] =
{
    { "Orange",     0xe76d00, 0xd95e4c },
    { "Dark Red",   0xc80000, 0xea0001 },
    { "Dark Blue",  0x0042d4, 0x20bbd9 },
    { "Dark Green", 0x009900, 0x01ad01 },
};

#define VIDEO_THEME_COUNT (int)(sizeof(video_themes) / sizeof(video_themes[0]))

#ifdef MODULE
CONFIG_INT("videoos.theme", videoos_menu_theme, 0);
CONFIG_INT("videoos.language", videoos_menu_language, 0);
#else
int videoos_menu_theme = 0;
int videoos_menu_language = 0;
#endif

static int video_theme_index(void)
{
    return videoos_menu_theme >= 0 && videoos_menu_theme < VIDEO_THEME_COUNT
         ? videoos_menu_theme : 0;
}

static uint32_t video_theme_accent(void)
{
    return video_themes[video_theme_index()].accent;
}

static uint32_t video_theme_light(void)
{
    return video_themes[video_theme_index()].light;
}

static const char *const tab_icon[CANON_TAB_SLOTS] =
{
    "\xEF\x80\xBD",  /* FontAwesome video-camera */
    "CP",
    "\xEF\x80\x88",  /* film */
    "\xEF\x80\xA8",  /* volume-up */
    "\xEF\x89\xAC",  /* tv: Screen */
    "\xEF\x82\xAD",  /* FontAwesome wrench: Preferences */
    "\xEF\x80\x85",  /* star */
};

static const char *values[CANON_VALUE_COUNT];
static char resbuf[48];
static char shutterbuf[24];
static int shutter_fine_offset;

/* Built from the attached lens's reported raw aperture range.  These back a
 * temporary choice list; the underlying table is still ML's Canon table. */
#define APERTURE_MENU_MAX 96
static canon_option_t aperture_options[APERTURE_MENU_MAX];
static char aperture_option_labels[APERTURE_MENU_MAX][16];
static uint8_t aperture_option_raw[APERTURE_MENU_MAX];
static int aperture_option_count;

#define ISO_MENU_MAX 40
static canon_option_t iso_options[ISO_MENU_MAX];
static char iso_option_labels[ISO_MENU_MAX][16];
static uint8_t iso_option_raw[ISO_MENU_MAX];
static int iso_option_count;

struct canon_ui
{
    int built;
    int tab;
    int page;
    int focus;                  /* canonical row index */
    int open;                   /* canonical row index, -1 when closed */
    int option_cursor;
    int option_scroll;
    int row_scroll;
    int guide_preview;
    int tab_row;                /* 0: top icon tabs active; 1: numbered pages active */
    int content_active;         /* 0: tab navigation only, no item focus ring yet */
    int close_focus;            /* D-pad focus on the top-right X */
    char note[256];
    int note_warning;

    lv_obj_t *root;
    lv_obj_t *tab_box[CANON_TAB_SLOTS];
    lv_obj_t *tab_text[CANON_TAB_SLOTS];
    lv_obj_t *page_text[CANON_PAGE_SLOTS];
    lv_obj_t *page_line[CANON_PAGE_SLOTS];
    lv_obj_t *title;
    lv_obj_t *close_box;
    lv_obj_t *close_glyph;

    lv_obj_t *row_box[CANON_ROW_SLOTS];
    lv_obj_t *row_label[CANON_ROW_SLOTS];
    lv_obj_t *row_value[CANON_ROW_SLOTS];
    lv_obj_t *row_meta[CANON_ROW_SLOTS];
    lv_obj_t *row_chevron[CANON_ROW_SLOTS];
    lv_obj_t *row_line[CANON_ROW_SLOTS];
    lv_obj_t *row_track[CANON_ROW_SLOTS];
    lv_obj_t *row_knob[CANON_ROW_SLOTS];

    lv_obj_t *panel;
    lv_obj_t *option_box[CANON_OPTION_SLOTS];
    lv_obj_t *option_label[CANON_OPTION_SLOTS];
    lv_obj_t *option_detail[CANON_OPTION_SLOTS];
    lv_obj_t *option_line[CANON_OPTION_SLOTS];
    lv_obj_t *marker;

    lv_obj_t *hint;
    lv_obj_t *output;

    /* View-only guide preview (not recorded; a static layout test, not a
     * replacement for Canon's live image). */
    lv_obj_t *preview;
    lv_obj_t *g43, *g169, *g239;
    lv_obj_t *g43_label, *g169_label, *g239_label;

    /* Quick landing: eight overlay toggles in a 4x2 grid plus actions. */
    int quick_modal;
    int quick_focus;
    int quick_touch_latched;
    lv_obj_t *quick;
    lv_obj_t *quick_button[8];
    lv_obj_t *quick_glyph[8];
    lv_obj_t *quick_name[8];
    lv_obj_t *quick_action[3];
    lv_obj_t *quick_action_label[3];
    lv_obj_t *quick_action_icon;   /* Video OS icon, separate so it can be themed */
};

static struct canon_ui v;
static int home_active = 0;

#define QUICK_MODAL_COUNT 8
#define QUICK_MODAL_COLUMNS 4
#define QUICK_ACTION_COUNT 3
#define QUICK_MODAL_TILE  80
#define QUICK_MODAL_GAP   44
#define QUICK_MODAL_X     134
#define QUICK_MODAL_Y     118
#define QUICK_ACTION_W        164
#define QUICK_ACTION_H        48
#define QUICK_ACTION_GAP      18
#define QUICK_ACTION_CLOSE_W  48
#define QUICK_ACTION_TOTAL_W  (2 * QUICK_ACTION_W + QUICK_ACTION_CLOSE_W + 2 * QUICK_ACTION_GAP)
#define QUICK_ACTION_X        ((720 - QUICK_ACTION_TOTAL_W) / 2)

static int quick_action_x(int j)
{
    return QUICK_ACTION_X + j * (QUICK_ACTION_W + QUICK_ACTION_GAP);
}

static int quick_action_w(int j)
{
    return j < QUICK_ACTION_COUNT - 1 ? QUICK_ACTION_W : QUICK_ACTION_CLOSE_W;
}
#define QUICK_ACTION_Y        376

struct quick_item
{
    const char *id;     /* id used by overlay_toggle_write() */
    const char *entry;  /* Overlay menu entry */
    const char *label;
    const char *glyph;  /* Lucide font glyph UTF-8 */
    uint32_t codepoint;
};

static const struct quick_item quick_items[QUICK_MODAL_COUNT] =
{
    { "zebras",      "Zebras",       "Zebra",        "\xEE\x96\x89", 0xE589 },
    { "falseColor",  "False color",  "False color",  "\xEE\x91\xA8", 0xE468 },
    { "focusPeak",   "Focus Peak",   "Focus peak",   "\xEE\x8A\x9E", 0xE29E },
    { "magicZoom",   "Magic Zoom",   "Magic Zoom",   "\xEE\x86\xB6", 0xE1B6 },
    { "vectorscope", "Vectorscope",  "Vectorscope",  "\xEE\x9F\x88", 0xE7C8 },
    { "histogram",   "Histogram",    "Histogram",    "\xEE\x8A\xA3", 0xE2A3 },
    { "waveform",    "Waveform",     "Waveform",     "\xEE\x98\x8D", 0xE60D },
    { "spotmeter",   "Spotmeter",    "Spotmeter",    "\xEE\x82\xAC", 0xE0AC },
};

static lv_color_t canon_colour(uint32_t rgb)
{
    return lv_color_hex(lvgl_port_colour_hex(rgb));
}

static void set_hidden(lv_obj_t *obj, int hidden)
{
    lv_obj_set_hidden(obj, hidden ? 1 : 0);
}

static void set_text(lv_obj_t *label, const char *text)
{
    const char *old = lv_label_get_text(label);
    if (old == NULL || strcmp(old, text) != 0)
        lv_label_set_text(label, text);
}

static void set_text_colour(lv_obj_t *obj, uint32_t rgb)
{
    lv_obj_set_style_text_color(obj, canon_colour(rgb), LV_PART_MAIN);
}

static void set_bg(lv_obj_t *obj, uint32_t rgb)
{
    lv_obj_set_style_bg_color(obj, canon_colour(rgb), LV_PART_MAIN);
}

static lv_obj_t *make_box(lv_obj_t *parent, uint32_t rgb, int x, int y, int w, int h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, canon_colour(rgb), LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

static lv_obj_t *make_guide_box(lv_obj_t *parent, uint32_t rgb, int x, int y, int w, int h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(obj, canon_colour(rgb), LV_PART_MAIN);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, uint32_t rgb,
                            const char *text, int x, int y, int w)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    set_text_colour(label, rgb);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(label, text ? text : "");
    lv_obj_set_pos(label, x, y);
    if (w > 0) lv_obj_set_width(label, w);
    lv_obj_set_style_max_height(label, lv_font_get_line_height(font) + 1, LV_PART_MAIN);
    return label;
}

static int find_value_id(const char *id)
{
    /* Resolution is no longer a visible choice row — its dimensions now
     * live in gray beside Aspect ratio — but the computed value is still
     * stored so the aspect readout can refresh. */
    if (strcmp(id, "resolution") == 0)
        return 21;
    for (int i = 0; i < CANON_ROW_COUNT; i++)
        if (strcmp(canon_rows[i].id, id) == 0)
            return canon_rows[i].value_id;
    return -1;
}

/* Snapshot of PROP_VIDEO_MODE supplied by the module property handler.
 * prop_get_value() is not exported to modules on the 70D. */
static unsigned char movie_mode_cache[32];
static unsigned movie_mode_cache_len;

void canon_menu_video_mode_update(const void *buf, unsigned len)
{
    if (buf && len > 0 && len <= sizeof(movie_mode_cache))
    {
        memcpy(movie_mode_cache, buf, len);
        movie_mode_cache_len = len;
    }
}

#ifdef MODULE
PROP_HANDLER(PROP_VIDEO_MODE)
{
    canon_menu_video_mode_update(buf, len);
}
#endif

/* Apply a real mlv_lite value through ML's supported menu-script API.  The
 * submenu created by menu_add_internal("RAW video", ...) is looked up by
 * that name.  Returns 1 on success; INT_MIN if the menu was not found. */
static int real_raw_set(const char *entry, int value);

/* Canon's movie-mode property on DIGIC V: buf[0] = crop, buf[1] = resolution
 * (0 = 1080p, 1 = 720p), buf[2] = fps.  This is the same property the camera's
 * own Movie menu writes.  Do not touch it during any recording.
 *
 * On the 70D, 24p/30p use the normal 1080p 3x3 readout, while 60p is Canon's
 * 720p 5x3 line-skipped readout.  MLV Lite's aspect is kept in step: 3:2 for
 * 1080p 24/30p, 16:9 for 720p60. */
static int set_movie_fps(int fps)
{
    if (fps != 24 && fps != 30 && fps != 60) return 0;
    if (fps == 60 && !is_camera("70D", "1.1.2")) return 0;
    if (__recording || __recording_custom) return 0;

    int is_70d = is_camera("70D", "1.1.2");
    if (is_70d)
    {
        /* Set MLV Lite's aspect first, so a refused Canon switch leaves the
         * recorder in its previous aspect.  The core helper uses the full
         * PROP_VIDEO_MODE snapshot kept from boot; the module's own property
         * handler gets no initial value on the 70D. */
        int aid = find_value_id("aspect");
        int previous_aspect = (aid >= 0 && strcmp(values[aid], "16:9") == 0) ? 10 : 12;
        int aspect_index = (fps == 60) ? 10 : 12; /* 16:9 / 3:2 */
        if (real_raw_set("Aspect ratio", aspect_index) != 1) return 0;
        if (!videoos_set_movie_mode((fps == 60) ? 1 : 0, fps))
        {
            real_raw_set("Aspect ratio", previous_aspect);
            return 0;
        }
        if (aid >= 0) values[aid] = (fps == 60) ? "16:9" : "3:2";
        return 1;
    }

    if (movie_mode_cache_len < 3) return 0;

    unsigned char buf[32];
    size_t len = movie_mode_cache_len;
    memcpy(buf, movie_mode_cache, len);
    buf[0] = 0;                         /* crop mode off */
    buf[1] = (fps == 60) ? 1 : 0;       /* 720p for 60p, 1080p otherwise */
    buf[2] = (unsigned char)fps;
    if (!prop_request_change_wait(PROP_VIDEO_MODE, buf, len, 1000)) return 0;
    memcpy(movie_mode_cache, buf, len);
    return 1;
}

static void sync_fps_value_from_camera(void)
{
    int fid = find_value_id("fps");
    if (fid < 0) return;
    if (video_mode_fps == 24) values[fid] = "24p";
    else if (video_mode_fps == 25) values[fid] = "25p";
    else if (video_mode_fps == 30) values[fid] = "30p";
    else if (video_mode_fps == 60) values[fid] = "60p";
}

static int fps_value_is_60p(void)
{
    int fid = find_value_id("fps");
    return fid >= 0 && strcmp(values[fid], "60p") == 0;
}

static void sync_aspect_value_from_camera(void)
{
    int aid = find_value_id("aspect");
    if (aid >= 0) values[aid] = fps_value_is_60p() ? "16:9" : "3:2";
}

static void format_lens_aperture(int raw, char *out, int size)
{
    if (!raw)
    {
        snprintf(out, size, "—");
        return;
    }
    const char *formatted = lens_format_aperture(raw);
    snprintf(out, size, "%s", formatted ? formatted : "—");
}

/* Mirror the live lens task.  Never cache a synthetic f-number here. */
static void sync_aperture_value_from_camera(void)
{
    int aid = find_value_id("aperture");
    if (aid < 0) return;
    static char aperture_display[16];
    format_lens_aperture(lens_info.raw_aperture, aperture_display, sizeof(aperture_display));
    values[aid] = aperture_display;
}

/* Rebuild choices from the lens's reported min/max raw stops.  Canon's raw
 * values step in eighths of a stop; ordinary selectable values are the
 * half/third-stop codes accepted by lens_set_rawaperture(), plus both lens
 * endpoints.  No hardcoded f-number range is involved. */
static void build_aperture_options(void)
{
    aperture_option_count = 0;
    int lo = lens_info.raw_aperture_min;
    int hi = lens_info.raw_aperture_max;
    if (!lens_info.lens_exists || lo <= 0 || hi < lo) return;

    for (int raw = lo; raw <= hi && aperture_option_count < APERTURE_MENU_MAX; raw++)
    {
        int r = raw & 7;
        if (raw != lo && raw != hi && r != 0 && r != 3 && r != 4 && r != 5)
            continue;
        int n = aperture_option_count++;
        format_lens_aperture(raw, aperture_option_labels[n], sizeof(aperture_option_labels[n]));
        aperture_options[n].label = aperture_option_labels[n];
        aperture_options[n].detail = "";
        aperture_options[n].locked = 0;
        aperture_option_raw[n] = (uint8_t)raw;
    }
}

static void sync_iso_value_from_camera(void)
{
    int iid = find_value_id("iso");
    if (iid < 0) return;
    static char iso_display[16];
    if (!lens_info.raw_iso)
        snprintf(iso_display, sizeof(iso_display), "Auto");
    else
        snprintf(iso_display, sizeof(iso_display), "%d", raw2iso(lens_info.iso_equiv_raw));
    values[iid] = iso_display;
}

static int shutter_us_for_raw(int raw)
{
    if (raw >= 70 && raw - 15 < (int)COUNT(values_shutter))
    {
        int reciprocal = values_shutter[raw - 15];
        return reciprocal ? 1000000 / reciprocal : 0;
    }
    if (raw >= 15 && raw < 70 && raw - 15 < (int)COUNT(values_shutter))
        return values_shutter[raw - 15] * 100000;
    return 0;
}

/* Choose the camera's nearest available base shutter for an angle, then use
 * ML's shutter fine-tuning register to remove most of the remaining error.
 * Fine-tuning is in sensor timer ticks, so convert through the live timer
 * rather than assuming a fixed microsecond step. */
static int apply_shutter_angle(int angle_hundredths)
{
    int fps_x1000 = fps_get_current_x1000();
    if (angle_hundredths <= 0 || fps_x1000 <= 0) return 0;
    if (__recording || __recording_custom) return 0;

    int64_t target_us = ((int64_t)angle_hundredths * 1000000000LL)
        / ((int64_t)36000 * fps_x1000);

    /* A movie shutter is always in the reciprocal range (raw >= 70).
     * Only Canon's accepted half/third-stop raw codes are candidates. */
    int best_raw = -1;
    int best_err = 0x7fffffff;
    for (int raw = 70; raw <= 160; raw++)
    {
        int r = raw & 7;
        if (r != 0 && r != 3 && r != 4 && r != 5) continue;
        int us = shutter_us_for_raw(raw);
        if (!us) continue;
        int64_t err64 = (int64_t)us - target_us;
        int err = err64 < 0 ? -(int)err64 : (int)err64;
        if (err < best_err) { best_err = err; best_raw = raw; }
    }
    if (best_raw < 0 || !lens_set_rawshutter(best_raw)) return 0;

    /* Read the base timer after the property change, with any previous
     * fractional trim removed.  get_adjusted_timer() is in same units as
     * ML's shutter.finetune setting. */
    if (menu_set_value_from_script("Image Fine-tuning", "Shutter fine-tuning", 0) != 1)
        return 0;
    shutter_fine_offset = 0;
    msleep(50);
    int base_timer = shutter_finetune_get_adjusted_timer();
    int base_us = get_shutter_speed_us_from_timer(base_timer);
    if (base_timer <= 0 || base_us <= 0) return 0;

    int64_t timer64 = ((int64_t)target_us * base_timer + base_us / 2) / base_us;
    int timer = (int)timer64;
    int offset = timer - base_timer;
    if (offset > 500) offset = 500;
    if (offset < -500) offset = -500;

    if (menu_set_value_from_script("Image Fine-tuning", "Shutter fine-tuning", offset) != 1)
        return 0;
    shutter_fine_offset = offset;
    int sid = find_value_id("shutterFineTune");
    if (sid >= 0)
    {
        snprintf(shutterbuf, sizeof(shutterbuf), "%d", offset);
        values[sid] = shutterbuf;
    }
    return 1;
}

/* Build from ML's actual Canon ISO table, not the old Video OS preset list.
 * D+ (Highlight Tone Priority) raises MIN_ISO to raw 80 = ISO 200.  When ML
 * digital ISO gain is active, preserve that gain offset and expose only the
 * native stops ML itself uses in that mode; labels show the equivalent ISO. */
static void build_iso_options(void)
{
    iso_option_count = 0;
    int gain = get_digic_iso_gain_movie();
    int offset = (gain != 1024 && is_movie_mode()) ? gain_to_ev_scaled(gain, 8) - 80 : 0;
    int min_raw = MIN_ISO;
    for (int i = 0; i < (int)COUNT(values_iso) && iso_option_count < ISO_MENU_MAX; i++)
    {
        int raw = codes_iso[i];
        int iso = values_iso[i];
        if (iso == 0)
        {
            /* Auto first, as on the camera. */
        }
        else
        {
            if (raw < min_raw || raw > MAX_ISO) continue;
            if (offset ? !is_native_iso(iso) : !is_round_iso(iso)) continue;
            if (raw + offset <= 0) continue;
        }
        int n = iso_option_count++;
        if (iso == 0)
            snprintf(iso_option_labels[n], sizeof(iso_option_labels[n]), "Auto");
        else
            snprintf(iso_option_labels[n], sizeof(iso_option_labels[n]), "%d", raw2iso(raw + offset));
        iso_options[n].label = iso_option_labels[n];
        iso_options[n].detail = "";
        iso_options[n].locked = 0;
        iso_option_raw[n] = (uint8_t)raw;
    }
}

/* Full-width 3x3 readout ceiling.  6D: 1216 lines (1824 x 1216 at 3:2);
 * 70D: 1222 lines (1832 x 1222 at 3:2).  mlv_lite clamps the derived height
 * to the camera's current jpeg height; these are its 1080p movie values. */
static int canon_max_y(void)
{
    return is_camera("6D", "1.1.6") ? CANON_MAX_Y_6D : CANON_MAX_Y_70D;
}

static int parse_int_prefix(const char *s)
{
    while (*s == ' ') s++;
    int n = 0;
    while (*s >= '0' && *s <= '9')
        n = n * 10 + (*s++ - '0');
    return n;
}

static int parse_signed_int(const char *s)
{
    while (*s == ' ') s++;
    int sign = 1;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') s++;
    return sign * parse_int_prefix(s);
}

static int parse_hundredths(const char *s)
{
    int whole = 0, frac = 0, nd = 0;
    while (*s >= '0' && *s <= '9') whole = whole * 10 + (*s++ - '0');
    if (*s == '.')
    {
        s++;
        while (*s >= '0' && *s <= '9' && nd < 2)
        {
            frac = frac * 10 + (*s++ - '0');
            nd++;
        }
        while (nd++ < 2) frac *= 10;
    }
    return whole * 100 + frac;
}

/* Displayed frame = raw width × derived height.  Follow mlv_lite's
 * calc_res_y, clamp to the live vertical max, then align the height for the
 * format (lossless: even; uncompressed: 14→multiple8, 12→multiple4,
 * 10→even).  1080p 24/30p is 3:2 open gate; 720p60 is 5x3 (3 columns binned,
 * 5 rows covered per sampled line) and therefore needs the 1.67x stretch. */
static void refresh_resolution_text(void)
{
    int rid = find_value_id("resolution");
    int aid = find_value_id("aspect");
    int qid = find_value_id("dataFormat");
    if (rid < 0 || aid < 0) return;
    int width = parse_int_prefix(values[rid]);
    const char *ratio = values[aid];
    const char *colon = NULL;
    for (const char *p = ratio; *p; p++) if (*p == ':') { colon = p; break; }
    int n = colon ? parse_hundredths(ratio) : 0;
    int d = colon ? parse_hundredths(colon + 1) : 0;
    if (width <= 0 || n <= 0 || d <= 0) return;

    int height;
    if (fps_value_is_60p())
    {
        /* mlv_lite: round(w*d/n / (5/3)) + 1 = round(w*d*3/(n*5)) + 1. */
        int num = width * d * 3;
        int den = n * 5;
        height = (num + den / 2) / den + 1;
        int max_y = 692; /* 720p-class live maximum */
        if (height > max_y) height = max_y;
    }
    else
    {
        height = (width * d) / n + 1;
        int max_y = canon_max_y();
        if (height > max_y) height = max_y;
    }

    const char *format = qid >= 0 ? values[qid] : "14-bit lossless";
    if (strstr(format, "lossless"))
    {
        height &= ~1;
    }
    else
    {
        int bpp = parse_int_prefix(format);
        if (bpp <= 0) bpp = 14;
        int remainder = ((width * bpp) / 8) % 8;
        if (remainder == 0) height &= ~1;
        else if (remainder == 4) height &= ~3;
        else height &= ~7;
    }
    snprintf(resbuf, sizeof(resbuf), "%d \xC3\x97 %d", width, height);
    values[rid] = resbuf;
}

/* Apply a real mlv_lite value through ML's supported menu-script API.  The
 * submenu created by menu_add_internal("RAW video", ...) is looked up by
 * that name.  Returns 1 on success; INT_MIN if the menu was not found. */
static int real_raw_set(const char *entry, int value)
{
    return menu_set_value_from_script("RAW video", entry, value);
}

/* Canon's native Auto ISO range is a two-byte property:
 * low byte = maximum ISO code, high byte = minimum ISO code.
 * It is safer than ML's disabled lvae_iso_min/max experiment. */
static const struct { const char *label; int raw; } auto_iso_min_options[] =
{
    { "100", 72 }, { "200", 80 }, { "400", 88 },
    { "800", 96 }, { "1600", 104 }, { "3200", 112 },
};
static const struct { const char *label; int raw; } auto_iso_max_options[] =
{
    { "800", 96 }, { "1600", 104 }, { "3200", 112 },
    { "6400", 120 }, { "12800", 128 },
};

static int auto_iso_raw_for_label(int is_min, const char *label)
{
    int count = is_min ? (int)COUNT(auto_iso_min_options)
                       : (int)COUNT(auto_iso_max_options);
    for (int i = 0; i < count; i++)
    {
        const char *candidate = is_min ? auto_iso_min_options[i].label
                                       : auto_iso_max_options[i].label;
        if (strcmp(candidate, label) == 0)
            return is_min ? auto_iso_min_options[i].raw : auto_iso_max_options[i].raw;
    }
    return -1;
}

static const char *auto_iso_label_for_raw(int is_min, int raw)
{
    int count = is_min ? (int)COUNT(auto_iso_min_options)
                       : (int)COUNT(auto_iso_max_options);
    for (int i = 0; i < count; i++)
    {
        if (is_min && auto_iso_min_options[i].raw == raw)
            return auto_iso_min_options[i].label;
        if (!is_min && auto_iso_max_options[i].raw == raw)
            return auto_iso_max_options[i].label;
    }
    return NULL;
}

static void sync_auto_iso_limits_from_camera(void)
{
    uint32_t range = (uint32_t)auto_iso_range;
    const char *min_label = auto_iso_label_for_raw(1, (int)((range >> 8) & 0xff));
    const char *max_label = auto_iso_label_for_raw(0, (int)(range & 0xff));
    if (min_label) overlay_set_value("minMovieAutoIso", min_label);
    if (max_label) overlay_set_value("maxMovieAutoIso", max_label);
}

static int set_auto_iso_limit(int is_min, const char *label)
{
    int raw = auto_iso_raw_for_label(is_min, label);
    if (raw < 0) return 0;

    uint32_t old_range = (uint32_t)auto_iso_range;
    uint32_t new_range = is_min
        ? (old_range & ~0xff00U) | ((uint32_t)raw << 8)
        : (old_range & ~0xffU) | (uint32_t)raw;
    if ((new_range & 0xffffU) == (old_range & 0xffffU)) return 1;

    int ack = prop_request_change_wait(PROP_AUTO_ISO_RANGE, &new_range, 2, 250);
    if (ack && (((uint32_t)auto_iso_range & 0xffffU) == (new_range & 0xffffU)))
        return 1;

    /* The camera may clamp or reject a limit. Put back what was there and
     * let the caller display the actual value again. */
    if (ack)
    {
        uint32_t restore = old_range;
        prop_request_change_wait(PROP_AUTO_ISO_RANGE, &restore, 2, 250);
    }
    sync_auto_iso_limits_from_camera();
    return 0;
}

/* One-time base profile required for a sensible open-gate screen on 70D:
 * aspect 3:2 (index 12) for 1080p 24/30p, or 16:9 (index 10) for 720p60,
 * 14-bit lossless (index 3), and Preview=Real-time (Auto 0, Real-time 1). */
static int apply_real_open_gate_defaults(void)
{
    int ok = 1;
    int aspect_index = (is_camera("70D", "1.1.2") && fps_value_is_60p()) ? 10 : 12;
    if (real_raw_set("Aspect ratio", aspect_index) != 1) ok = 0;
    if (real_raw_set("Data format", 3) != 1) ok = 0;
    if (real_raw_set("Preview", 1) != 1) ok = 0;
    return ok;
}

/* -------------------------------------------------------------------------
 * Screen > Overlays / Scopes are real 70D ML settings.
 *
 * The stock 70D build proved these feature callbacks work; the previous
 * Canon-screen version updated only its local mock state.  Keep that mock
 * state as the row's display string, but mirror every change into ML and
 * seed it from ML when the menu is built.  Menu/submenu names and numeric
 * values below come from src/zebra.c, src/histogram.c and
 * src/vectorscope.c.
 * ---------------------------------------------------------------------- */

static char zebra_over_text[16];
static char zebra_under_text[16];
static char focus_peak_thr_text[16];

static const char *const crop_bitmap_names[] =
    { "Academy", "Cinemascope", "Square", "Vertical", "Widescreen" };
static const char *const crop_bitmap_files[] =
    { "Academy.bmp", "Cinemascope.bmp", "Square.bmp", "Vertical.bmp", "Widescreen.bmp" };
static const char *const crop_bitmap_ratios[] = { "1.37:1", "2.39:1", "1:1", "9:16", "16:9" };

static int crop_bitmap_index(const char *name)
{
    for (int i = 0; i < 5; i++)
        if (strcmp(name, crop_bitmap_names[i]) == 0) return i;
    return -1;
}

static void overlay_set_value(const char *id, const char *text)
{
    int vid = find_value_id(id);
    if (vid >= 0) values[vid] = text;
}

static int overlay_toggle_write(const char *id, int on)
{
    const char *menu = "Overlay";
    const char *entry = NULL;
    int value = on ? 1 : 0;

    if (strcmp(id, "zebras") == 0) entry = "Zebras";
    else if (strcmp(id, "focusPeak") == 0) entry = "Focus Peak";
    else if (strcmp(id, "magicZoom") == 0) entry = "Magic Zoom";
    else if (strcmp(id, "ghostImage") == 0) entry = "Ghost image";
    else if (strcmp(id, "levelIndicator") == 0) entry = "Level Indicator";
    else if (strcmp(id, "falseColor") == 0) entry = "False color";
    else if (strcmp(id, "histogram") == 0) entry = "Histogram";
    else if (strcmp(id, "waveform") == 0) entry = "Waveform";
    else if (strcmp(id, "vectorscope") == 0) entry = "Vectorscope";
    else if (strcmp(id, "spotmeter") == 0) entry = "Spotmeter";
    else if (strcmp(id, "cropMarks") == 0) entry = "Cropmarks";
    else if (strcmp(id, "cropPlay") == 0)
    {
        menu = "Cropmarks";
        entry = "Show in PLAY mode";
    }
    else if (strcmp(id, "cropPhoto") == 0)
    {
        /* Stock choices are {"ON","OFF"}; value 0 shows cropmarks in photo. */
        menu = "Cropmarks";
        entry = "Show in photo mode";
        value = on ? 0 : 1;
    }
    else return -1;

    return menu_set_value_from_script(menu, entry, value) == 1 ? 1 : 0;
}

/* Returns 1 when written, 0 when the row is ours but the write failed,
 * and -1 when the row is not one of the Screen choices below. */
static int overlay_choice_write(const char *id, const char *label, int option_index)
{
    const char *menu = "Overlay";
    const char *entry = NULL;
    int value = option_index;

    if (strcmp(id, "cropBitmap") == 0)
    {
        /* Bitmap is a select/cycle entry. Set it by its displayed BMP name. */
        if (option_index < 0 || option_index >= 5) return 0;
        return menu_set_str_value_from_script("Cropmarks", "Bitmap",
                                              (char *)crop_bitmap_files[option_index], -1) == 1 ? 1 : 0;
    }
    if (strcmp(id, "recNotify") == 0)
    {
        /* Suppress ML's large red standby crossout with OFF; REC/STBY gives
         * only the small stock movie-mode text indicator. */
        if (strcmp(label, "OFF") == 0) value = 0;
        else if (strcmp(label, "Red Crossout") == 0) value = 1;
        else if (strcmp(label, "REC/STBY") == 0) value = 2;
        else return 0;
        return menu_set_value_from_script("Movie", "REC/STBY notify", value) == 1 ? 1 : 0;
    }

    if (strcmp(id, "globalDraw") == 0)
    {
        entry = "Global Draw";
        if (strcmp(label, "OFF") == 0) value = 0;
        else if (strcmp(label, "LiveView") == 0) value = 1;
        else if (strcmp(label, "QuickReview") == 0) value = 2;
        else if (strcmp(label, "ON, all modes") == 0) value = 3;
        else return 0;
    }
    else if (strcmp(id, "zebraOver") == 0)
    {
        menu = "Zebras";
        entry = "Overexposure";
        value = parse_int_prefix(label);
        if (value < 70 || value > 100) return 0;
    }
    else if (strcmp(id, "zebraUnder") == 0)
    {
        menu = "Zebras";
        entry = "Underexposure";
        value = strcmp(label, "OFF") == 0 ? 0 : parse_int_prefix(label);
        if (value < 0 || value > 20) return 0;
    }
    else if (strcmp(id, "zebraColorSpace") == 0)
    {
        menu = "Zebras";
        entry = "Color Space";
        if (strcmp(label, "Luma") == 0) value = 0;
        else if (strcmp(label, "RGB") == 0) value = 1;
        else if (strcmp(label, "Luma Fast") == 0) value = 2;
        else return 0;
    }
    else if (strcmp(id, "zebraWhenRecording") == 0)
    {
        menu = "Zebras";
        entry = "When recording";
        if (strcmp(label, "Hide") == 0) value = 0;
        else if (strcmp(label, "Show") == 0) value = 1;
        else return 0;
    }
    else if (strcmp(id, "focusPeakThreshold") == 0)
    {
        menu = "Focus Peak";
        entry = "Threshold";
        if (strcmp(label, "0.5%") == 0) value = 5;
        else if (strcmp(label, "1.0%") == 0) value = 10;
        else if (strcmp(label, "2.0%") == 0) value = 20;
        else if (strcmp(label, "3.0%") == 0) value = 30;
        else if (strcmp(label, "5.0%") == 0) value = 50;
        else return 0;
    }
    else if (strcmp(id, "histogramType") == 0)
    {
        menu = "Histogram";
        entry = "Histogram type";
        if (option_index < 0 || option_index > 3) return 0;
    }
    else if (strcmp(id, "waveformSize") == 0)
    {
        menu = "Waveform";
        entry = "Waveform Size";
        if (option_index < 0 || option_index > 2) return 0;
    }
    else if (strcmp(id, "preRecord") == 0)
    {
        /* mlv_lite's Pre-record value is seconds: OFF=0, 1..10 seconds. */
        if (option_index < 0 || option_index > 10) return 0;
        menu = "RAW video";
        entry = "Pre-record";
        value = option_index;
    }
    else
    {
        return -1;
    }

    return menu_set_value_from_script(menu, entry, value) == 1 ? 1 : 0;
}

/* Seed our rows from the live ML values so the menu reports the saved
 * configuration rather than the prototype defaults. */
static void sync_overlay_values_from_camera(void)
{
    static const char *const global_draw_text[] =
        { "OFF", "LiveView", "QuickReview", "ON, all modes" };
    static const char *const zebra_colorspace_text[] = { "Luma", "RGB", "Luma Fast" };
    static const char *const histogram_type_text[] =
        { "YUV-based, Luma", "YUV-based, RGB", "RAW-based (RGB)", "RAW HistoBar (MAX)" };
    static const char *const waveform_size_text[] = { "Small", "Large", "FullScreen" };
    int n;

    n = menu_get_value_from_script("Overlay", "Global Draw");
    if (n >= 0 && n <= 3) overlay_set_value("globalDraw", global_draw_text[n]);

    n = menu_get_value_from_script("Overlay", "Zebras");
    if (n == 0 || n == 1) overlay_set_value("zebras", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Zebras", "Overexposure");
    if (n >= 0)
    {
        if (n == 0 || n > 100)
            snprintf(zebra_over_text, sizeof(zebra_over_text), "%s", "Disabled");
        else
            snprintf(zebra_over_text, sizeof(zebra_over_text), "%d%%", n);
        overlay_set_value("zebraOver", zebra_over_text);
    }
    n = menu_get_value_from_script("Zebras", "Underexposure");
    if (n >= 0)
    {
        if (n == 0)
            snprintf(zebra_under_text, sizeof(zebra_under_text), "%s", "OFF");
        else
            snprintf(zebra_under_text, sizeof(zebra_under_text), "%d%%", n);
        overlay_set_value("zebraUnder", zebra_under_text);
    }
    n = menu_get_value_from_script("Zebras", "Color Space");
    if (n >= 0 && n <= 2) overlay_set_value("zebraColorSpace", zebra_colorspace_text[n]);
    n = menu_get_value_from_script("Zebras", "When recording");
    if (n == 0 || n == 1) overlay_set_value("zebraWhenRecording", n ? "Show" : "Hide");

    n = menu_get_value_from_script("Overlay", "Focus Peak");
    if (n == 0 || n == 1) overlay_set_value("focusPeak", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Focus Peak", "Threshold");
    if (n >= 0 && n <= 50)
    {
        snprintf(focus_peak_thr_text, sizeof(focus_peak_thr_text), "%d.%d%%", n / 10, n % 10);
        overlay_set_value("focusPeakThreshold", focus_peak_thr_text);
    }
    n = menu_get_value_from_script("Overlay", "Magic Zoom");
    if (n == 0 || n == 1) overlay_set_value("magicZoom", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Overlay", "Ghost image");
    if (n == 0 || n == 1) overlay_set_value("ghostImage", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Overlay", "Level Indicator");
    if (n == 0 || n == 1) overlay_set_value("levelIndicator", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Overlay", "False color");
    if (n == 0 || n == 1) overlay_set_value("falseColor", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Overlay", "Histogram");
    if (n == 0 || n == 1) overlay_set_value("histogram", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Histogram", "Histogram type");
    if (n >= 0 && n <= 3) overlay_set_value("histogramType", histogram_type_text[n]);
    n = menu_get_value_from_script("Overlay", "Waveform");
    if (n == 0 || n == 1) overlay_set_value("waveform", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Waveform", "Waveform Size");
    if (n >= 0 && n <= 2) overlay_set_value("waveformSize", waveform_size_text[n]);
    n = menu_get_value_from_script("Overlay", "Vectorscope");
    if (n == 0 || n == 1) overlay_set_value("vectorscope", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Overlay", "Spotmeter");
    if (n == 0 || n == 1) overlay_set_value("spotmeter", n ? "ON" : "OFF");

    n = menu_get_value_from_script("Overlay", "Cropmarks");
    if (n == 0 || n == 1) overlay_set_value("cropMarks", n ? "ON" : "OFF");
    n = menu_get_value_from_script("Cropmarks", "Bitmap");
    if (n >= 0 && n < 5) overlay_set_value("cropBitmap", crop_bitmap_names[n]);
    n = menu_get_value_from_script("Cropmarks", "Show in photo mode");
    if (n == 0 || n == 1) overlay_set_value("cropPhoto", n == 0 ? "ON" : "OFF");
    n = menu_get_value_from_script("Cropmarks", "Show in PLAY mode");
    if (n == 0 || n == 1) overlay_set_value("cropPlay", n ? "ON" : "OFF");

    static const char *const rec_notify_text[] = { "OFF", "Red Crossout", "REC/STBY" };
    n = menu_get_value_from_script("Movie", "REC/STBY notify");
    if (n >= 0 && n <= 2) overlay_set_value("recNotify", rec_notify_text[n]);

    n = menu_get_value_from_script("Image Fine-tuning", "Shutter fine-tuning");
    if (n >= -500 && n <= 500) shutter_fine_offset = n;

    static const char *const sd_frequency_text[] = { "OFF", "160MHz", "192MHz", "240MHz" };
    n = get_config_var("sd.sd_overclock");
    if (n >= 0 && n <= 3) overlay_set_value("sdFrequency", sd_frequency_text[n]);
    n = get_config_var("sd.sd_access_mode");
    if (n == 0 || n == 1) overlay_set_value("accessMode", n ? "SDR104" : "SDR50");
    n = get_config_var("videoos.tally.enabled");
    if (n == 0 || n == 1) overlay_set_value("tally", n ? "ON" : "OFF");
    overlay_set_value("theme", video_themes[video_theme_index()].label);
    /* The saved language also drives canon_i18n at module init.  Reflect that
     * actual boot state in the picker instead of leaving the initial English. */
    overlay_set_value("language", videoos_menu_language ? "日本語" : "English");
    {
        static const char *const pre_record_text[] =
            { "OFF", "1 second", "2 seconds", "3 seconds", "4 seconds", "5 seconds",
              "6 seconds", "7 seconds", "8 seconds", "9 seconds", "10 seconds" };
        n = menu_get_value_from_script("RAW video", "Pre-record");
        if (n >= 0 && n <= 10) overlay_set_value("preRecord", pre_record_text[n]);
    }
    sync_auto_iso_limits_from_camera();
}

static int row_visible(int row_index)
{
    const canon_row_t *row = &canon_rows[row_index];
    if (row->show_if == 0xffff) return 1;
    return strcmp(values[row->show_if], "ON") == 0;
}

static int visible_row_count(const canon_page_t *page)
{
    int n = 0;
    for (int i = 0; i < page->row_count; i++)
        n += row_visible(page->row_start + i);
    return n;
}

static int nth_visible_row(const canon_page_t *page, int nth)
{
    for (int i = 0; i < page->row_count; i++)
    {
        int ri = page->row_start + i;
        if (!row_visible(ri)) continue;
        if (nth-- == 0) return ri;
    }
    return page->row_start;
}

static int next_visible_row(const canon_page_t *page, int from, int delta)
{
    int idx[CANON_ROW_COUNT];
    int n = 0;
    for (int i = 0; i < page->row_count; i++)
    {
        int ri = page->row_start + i;
        if (row_visible(ri)) idx[n++] = ri;
    }
    if (n == 0) return page->row_start;
    int at = 0;
    for (int i = 0; i < n; i++)
        if (idx[i] == from) { at = i; break; }
    at = (at + delta + n) % n;
    return idx[at];
}

static void ensure_focus_visible(const canon_page_t *page)
{
    int n = 0, index = 0;
    for (int i = 0; i < page->row_count; i++)
    {
        int ri = page->row_start + i;
        if (!row_visible(ri)) continue;
        if (ri == v.focus) index = n;
        n++;
    }
    if (n <= CANON_ROW_SLOTS) { v.row_scroll = 0; return; }
    if (index < v.row_scroll) v.row_scroll = index;
    if (index >= v.row_scroll + CANON_ROW_SLOTS) v.row_scroll = index - CANON_ROW_SLOTS + 1;
    int max_scroll = n - CANON_ROW_SLOTS;
    if (v.row_scroll < 0) v.row_scroll = 0;
    if (v.row_scroll > max_scroll) v.row_scroll = max_scroll;
}

static int option_applied(const canon_row_t *row, const canon_option_t *option)
{
    if (strcmp(row->id, "resolution") == 0)
        return parse_int_prefix(option->label) == parse_int_prefix(values[row->value_id]);
    return strcmp(option->label, values[row->value_id]) == 0;
}

static void set_option_cursor(int cursor)
{
    const canon_row_t *row = &canon_rows[v.open];
    int count = row->option_count;
    if (strcmp(row->id, "aperture") == 0) count = aperture_option_count;
    else if (strcmp(row->id, "iso") == 0) count = iso_option_count;
    if (count <= 0) return;
    if (cursor < 0) cursor = 0;
    if (cursor >= count) cursor = count - 1;
    v.option_cursor = cursor;

    int n = CANON_OPTION_SLOTS;
    if (count < n) n = count;
    if (cursor < v.option_scroll) v.option_scroll = cursor;
    if (cursor >= v.option_scroll + n) v.option_scroll = cursor - n + 1;
    if (v.option_scroll < 0) v.option_scroll = 0;
    if (v.option_scroll > count - n) v.option_scroll = count - n;
    if (v.option_scroll < 0) v.option_scroll = 0;
}

static void open_selected_row(void)
{
    const canon_row_t *row = &canon_rows[v.focus];
    if (row->kind != CANON_KIND_CHOICE) return;
    int is_aperture = strcmp(row->id, "aperture") == 0;
    int is_iso = strcmp(row->id, "iso") == 0;
    if (is_aperture)
        build_aperture_options();
    else if (is_iso)
        build_iso_options();
    const canon_option_t *choices = is_aperture ? aperture_options
        : is_iso ? iso_options : &canon_options[row->option_start];
    int count = is_aperture ? aperture_option_count
        : is_iso ? iso_option_count : row->option_count;
    if (count <= 0)
    {
        snprintf(v.note, sizeof(v.note), "%s",
                 is_iso ? "No ISO values reported by the camera."
                        : "No aperture values reported by this lens.");
        v.note_warning = 1;
        return;
    }
    int applied = 0;
    for (int i = 0; i < count; i++)
        if (option_applied(row, &choices[i]))
        {
            applied = i;
            break;
        }
    v.open = v.focus;
    v.option_cursor = applied;
    v.option_scroll = 0;
    v.note[0] = 0;
    v.note_warning = 0;
    set_option_cursor(applied);
}

static void close_options(void)
{
    v.open = -1;
    v.note[0] = 0;
    v.note_warning = 0;
}

static int option_locked_for_camera(const canon_row_t *row, const canon_option_t *option)
{
    if (option->locked) return 1;
    if (strcmp(row->id, "fps") == 0 && strcmp(option->label, "60p") == 0 &&
        !is_camera("70D", "1.1.2"))
        return 1;
    return 0;
}

static void apply_option(const canon_option_t *option)
{
    const canon_row_t *row = &canon_rows[v.open];
    if (option_locked_for_camera(row, option))
    {
        if (strcmp(row->id, "fps") == 0 && strcmp(option->label, "60p") == 0)
            snprintf(v.note, sizeof(v.note), "%s",
                     canon_i18n("60p is only available on the 70D in this build."));
        else
            snprintf(v.note, sizeof(v.note), canon_i18n("Not verified in this build - %s"),
                     canon_i18n(option->detail[0] ? option->detail : "requires crop_new"));
        v.note_warning = 1;
        return;
    }
    const char *previous_value = values[row->value_id];
    values[row->value_id] = option->label;
    int is_aperture = strcmp(row->id, "aperture") == 0;
    int is_iso = strcmp(row->id, "iso") == 0;
    int option_index = is_aperture ? (int)(option - &aperture_options[0])
        : is_iso ? (int)(option - &iso_options[0])
        : (int)(option - &canon_options[0]) - row->option_start;
    const char *apply_warning = NULL;
    char overlay_warning[128];
    if (is_aperture)
    {
        if (option_index < 0 || option_index >= aperture_option_count ||
            !lens_set_rawaperture(aperture_option_raw[option_index]))
        {
            values[row->value_id] = previous_value;
            sync_aperture_value_from_camera();
            apply_warning = "Lens rejected that aperture. Still using its actual value.";
        }
        else
        {
            sync_aperture_value_from_camera();
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note), "Aperture set to %s.", values[row->value_id]);
            v.note_warning = 0;
            return;
        }
    }
    else if (is_iso)
    {
        int raw = (option_index >= 0 && option_index < iso_option_count)
            ? iso_option_raw[option_index] : -1;
        if (raw < 0 || !lens_set_rawiso(raw))
        {
            values[row->value_id] = previous_value;
            sync_iso_value_from_camera();
            apply_warning = "Camera rejected that ISO. Still using its actual value.";
        }
        else
        {
            sync_iso_value_from_camera();
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note), "ISO set to %s.", values[row->value_id]);
            v.note_warning = 0;
            return;
        }
    }
    else if (strcmp(row->id, "shutter") == 0)
    {
        if (!apply_shutter_angle(parse_hundredths(option->label)))
        {
            values[row->value_id] = previous_value;
            apply_warning = "Could not set shutter angle. Stop recording and try again.";
        }
        else
        {
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note), "Shutter %s set; fine-tuning %s%d calculated automatically.",
                     option->label, shutter_fine_offset >= 0 ? "+" : "", shutter_fine_offset);
            v.note_warning = 0;
            return;
        }
    }
    else if (strcmp(row->id, "aspect") == 0)
    {
        if (real_raw_set("Aspect ratio", option_index) != 1)
            apply_warning = "Could not apply Aspect ratio to the camera.";
    }
    else if (strcmp(row->id, "dataFormat") == 0)
    {
        if (real_raw_set("Data format", option_index) != 1)
            apply_warning = "Could not apply Data format to the camera.";
    }
    else if (strcmp(row->id, "preview") == 0)
    {
        int actual = strcmp(option->label, "Auto") == 0 ? 0 :
                     strcmp(option->label, "Real-time") == 0 ? 1 :
                     strcmp(option->label, "Framing") == 0 ? 2 : 3;
        if (real_raw_set("Preview", actual) != 1)
            apply_warning = "Could not apply Preview mode to the camera.";
    }
    else if (strcmp(row->id, "fps") == 0)
    {
        if (!set_movie_fps(parse_int_prefix(option->label)))
        {
            values[row->value_id] = previous_value;
            apply_warning = "Could not change Canon movie frame rate. Stop recording and try again.";
        }
    }
    else if (strcmp(row->id, "minMovieAutoIso") == 0 ||
             strcmp(row->id, "maxMovieAutoIso") == 0)
    {
        int is_min = strcmp(row->id, "minMovieAutoIso") == 0;
        if (!set_auto_iso_limit(is_min, option->label))
        {
            values[row->value_id] = previous_value;
            sync_auto_iso_limits_from_camera();
            apply_warning = is_min
                ? "Camera rejected that Auto ISO minimum. Still using its actual range."
                : "Camera rejected that Auto ISO maximum. Still using its actual range.";
        }
        else
        {
            sync_auto_iso_limits_from_camera();
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note), "Auto ISO %s set to %s using Canon's native range.",
                     is_min ? "minimum" : "maximum", option->label);
            v.note_warning = 0;
            return;
        }
    }
    else if (strcmp(row->id, "sdFrequency") == 0 || strcmp(row->id, "accessMode") == 0)
    {
        const char *key = strcmp(row->id, "sdFrequency") == 0
                        ? "sd.sd_overclock" : "sd.sd_access_mode";
        int value = option_index;
        if (get_config_var(key) == value)
        {
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note),
                     "Already selected. A restart is required for an applied change.");
            return;
        }
        if (!set_config_var(key, value))
        {
            values[row->value_id] = previous_value;
            apply_warning = "Could not save the SD setting. Is sd_clock.mo enabled?";
        }
        else
        {
            config_save();
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note),
                     "Saved %s. Restart the camera to apply it.", option->label);
            v.note_warning = 0;
            return;
        }
    }
    else if (strcmp(row->id, "theme") == 0)
    {
        if (option_index < 0 || option_index >= VIDEO_THEME_COUNT)
        {
            values[row->value_id] = previous_value;
            apply_warning = "Could not apply Video OS theme.";
        }
        else
        {
            videoos_menu_theme = option_index;
            config_save();
            close_options();
            v.focus = (int)(row - canon_rows);
            snprintf(v.note, sizeof(v.note),
                     "Saved. Video OS accent set to %s.", option->label);
            v.note_warning = 0;
            return;
        }
    }
    else
    {
        int overlay_result = overlay_choice_write(row->id, option->label, option_index);
        if (overlay_result == 0)
        {
            values[row->value_id] = previous_value;
            snprintf(overlay_warning, sizeof(overlay_warning),
                     "Could not apply %s to the camera.", row->label);
            apply_warning = overlay_warning;
        }
    }
    if (strcmp(row->id, "resolution") == 0 ||
        strcmp(row->id, "aspect") == 0 ||
        strcmp(row->id, "fps") == 0)
        refresh_resolution_text();
    if (strcmp(row->id, "language") == 0)
    {
        videoos_menu_language = option_index;
        canon_i18n_set_language(option->label);
        config_save();
        close_options();
        v.focus = (int)(row - canon_rows);
        if (!canon_i18n_supported(option->label))
        {
            snprintf(v.note, sizeof(v.note), "%s",
                     "Translation not loaded for this language - showing English.");
            v.note_warning = 1;
        }
        return;
    }
    close_options();
    v.focus = (int)(row - canon_rows);
    if (apply_warning)
    {
        snprintf(v.note, sizeof(v.note), "%s", apply_warning);
        v.note_warning = 1;
    }
}

static int is_aspect_guide(const canon_row_t *row)
{
    return strcmp(row->id, "guide43") == 0 ||
           strcmp(row->id, "guide169") == 0 ||
           strcmp(row->id, "guide239") == 0;
}

static uint32_t guide_colour(const char *value)
{
    if (strcmp(value, "Red") == 0) return 0xff5147;
    if (strcmp(value, "Yellow") == 0) return 0xffd60a;
    if (strcmp(value, "Green") == 0) return 0x35d65a;
    if (strcmp(value, "Blue") == 0) return 0x42a5ff;
    return 0;
}

/*
 * The 70D has no exact 1/48 shutter at 24p (1/50 is the nearest Canon step).
 * Stock ML fine-tuning offsets FRAME_SHUTTER_TIMER in timer ticks.  Follow
 * stock's timer-based readout: shutter_finetune_get_adjusted_timer() returns
 * the timer actually applied to the sensor; get_shutter_speed_us_from_timer()
 * converts it.  Do NOT use get_current_shutter_reciprocal_x1000() here on
 * 70D: its fallback path ignores the fine-tune timer (and rounds the APEX
 * estimate).
 */
static const char *shutter_finetune_display(void)
{
    int us = get_shutter_speed_us_from_timer(shutter_finetune_get_adjusted_timer());
    int reciprocal_x1000 = us > 0
        ? (int)((1000000000LL + us / 2) / us)
        : get_current_shutter_reciprocal_x1000();
    if (reciprocal_x1000 <= 0)
    {
        snprintf(shutterbuf, sizeof(shutterbuf), "N/A");
    }
    else if (reciprocal_x1000 > 24000)
    {
        int tenths = (reciprocal_x1000 + 50) / 100;
        snprintf(shutterbuf, sizeof(shutterbuf), "1/%d.%d", tenths / 10, tenths % 10);
    }
    else
    {
        int rounded = (reciprocal_x1000 + 500) / 1000;
        snprintf(shutterbuf, sizeof(shutterbuf), "1/%d", rounded);
    }
    return shutterbuf;
}

/* Fill one widget row slot.  */
static void fill_row(int slot, int row_index, int y, int focused)
{
    const canon_row_t *row = &canon_rows[row_index];
    const char *value = values[row->value_id];
    lv_obj_t *box = v.row_box[slot];

    set_hidden(box, 0);
    lv_obj_set_pos(box, ROW_X, y);
    set_bg(box, focused ? C_ROW_ACTIVE : C_ROW);
    lv_obj_set_style_border_width(box, focused ? 2 : 0, LV_PART_MAIN);
    lv_obj_set_style_border_color(box, canon_colour(video_theme_accent()), LV_PART_MAIN);
    set_hidden(v.row_line[slot], focused ? 1 : 0);

    /* 28px is the camera-test scale.  Only the three long ML card-benchmark
     * labels fall to 22px so the settings keep their real names. */
    lv_obj_set_style_text_font(v.row_label[slot],
                               strlen(row->label) > 24 ? &ml_font_sans_22 : &ml_font_sans_28,
                               LV_PART_MAIN);
    int child = row->show_if != 0xffff;
    /* Condition rows (Marker, Zebra tuning, etc.) keep the same left edge as
     * top-level rows; only their visibility depends on the parent. */
    lv_obj_set_pos(v.row_label[slot], ROW_LABEL_X, 7);
    lv_obj_set_width(v.row_label[slot], ROW_LABEL_W);
    set_text(v.row_label[slot], canon_i18n(row->label));
    set_text_colour(v.row_label[slot], focused ? C_TEXT_ACTIVE : (child ? 0xb9b9b9 : C_TEXT));

    int on = row->kind == CANON_KIND_TOGGLE && strcmp(value, "ON") == 0;
    const char *shown_value = value ? value : "";
    char shutter_display[32];
    if (strcmp(row->id, "aspect") == 0)
        shown_value = fps_value_is_60p() ? "16:9 60p raw" : "3:2 Open Gate";
    if (row->kind == CANON_KIND_STEPPER)
    {
        if (strcmp(row->id, "shutterFineTune") == 0)
        {
            shown_value = shutter_finetune_display();
        }
        else
        {
            int n = parse_signed_int(value);
            if (n == 0)
            {
                shown_value = "OFF";
            }
            else
            {
                snprintf(shutter_display, sizeof(shutter_display), "%s%d units", n > 0 ? "+" : "-", n < 0 ? -n : n);
                shown_value = shutter_display;
            }
        }
    }
    set_text(v.row_value[slot], canon_i18n(shown_value));
    uint32_t value_colour = on ? C_GREEN : C_TEXT;
    if (focused && strcmp(row->id, "theme") == 0)
        value_colour = video_theme_light();
    if (is_aspect_guide(row) && !focused)
    {
        uint32_t gc = guide_colour(value);
        if (gc) value_colour = gc;
    }
    set_text_colour(v.row_value[slot], value_colour);

    lv_obj_set_pos(v.row_meta[slot], 510, 14);
    lv_obj_set_width(v.row_meta[slot], 170);
    if (strcmp(row->id, "aspect") == 0)
    {
        /* Locked Open Gate 3:2: readout mode is part of the white value;
         * only the resulting raster remains in the gray hint. */
        int rid = find_value_id("resolution");
        if (rid >= 0)
        {
            char meta[80];
            snprintf(meta, sizeof(meta), "%s", values[rid]);
            set_text(v.row_meta[slot], meta);
            set_text_colour(v.row_meta[slot], C_DIM);
            set_hidden(v.row_meta[slot], 0);
        }
    }
    else if (strcmp(row->id, "cropBitmap") == 0)
    {
        int bitmap = crop_bitmap_index(value);
        if (bitmap >= 0)
        {
            set_text(v.row_meta[slot], crop_bitmap_ratios[bitmap]);
            set_text_colour(v.row_meta[slot], C_DIM);
            set_hidden(v.row_meta[slot], 0);
        }
        else
        {
            set_hidden(v.row_meta[slot], 1);
        }
    }
    else if (strcmp(row->id, "sensor") == 0)
    {
        /* FULL WIDTH reads the sensor in 3x3 binning mode.  Keep the
         * mode name as the white value and show its readout in gray. */
        set_text(v.row_meta[slot], "3\xC3\x97" "3");
        set_text_colour(v.row_meta[slot], C_DIM);
        set_hidden(v.row_meta[slot], 0);
    }
    else if (strcmp(row->id, "iso") == 0)
    {
        char meta[32] = "";
        if (get_htp()) snprintf(meta, sizeof(meta), "D+");
        int gain = get_digic_iso_gain_movie();
        if (gain != 1024 && is_movie_mode())
        {
            int ev = (gain_to_ev_scaled(gain, 8) - 80) * 10 / 8;
            int aev = ev < 0 ? -ev : ev;
            snprintf(meta + strlen(meta), sizeof(meta) - strlen(meta),
                     "%sML ISO %s%d.%d EV", meta[0] ? " · " : "", ev < 0 ? "-" : "+", aev / 10, aev % 10);
        }
        set_text(v.row_meta[slot], meta);
        set_text_colour(v.row_meta[slot], C_DIM);
        set_hidden(v.row_meta[slot], !meta[0]);
    }
    else
    {
        set_hidden(v.row_meta[slot], 1);
    }

    set_hidden(v.row_chevron[slot], row->kind != CANON_KIND_CHOICE && row->kind != CANON_KIND_ACTION);
    set_text(v.row_chevron[slot], CHEVRON_RIGHT);
    set_text_colour(v.row_chevron[slot], C_FAINT);

    set_hidden(v.row_track[slot], row->kind != CANON_KIND_TOGGLE);
    set_hidden(v.row_knob[slot], row->kind != CANON_KIND_TOGGLE);
    if (row->kind == CANON_KIND_TOGGLE)
    {
        /* Hand-rolled shadcn-style switch: a filled rounded track with a
         * large round thumb that slides across.  Off = muted track + light
         * thumb; on = green track + dark thumb and the green ON value. */
        lv_obj_set_style_bg_opa(v.row_track[slot], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_width(v.row_track[slot], 0, LV_PART_MAIN);
        set_bg(v.row_track[slot], on ? C_GREEN : C_SWITCH_OFF);
        lv_obj_set_pos(v.row_knob[slot], on ? 20 : 2, 2);
        set_bg(v.row_knob[slot], on ? C_SCREEN : C_TEXT);
    }
}

static void update_standard_page(void)
{
    const canon_tab_t *tab = &canon_tabs[v.tab];
    const canon_page_t *page = &canon_pages[tab->page_start + v.page];
    sync_aperture_value_from_camera();
    sync_iso_value_from_camera();

    /* tabs */
    for (int i = 0; i < CANON_TAB_SLOTS; i++)
    {
        int active = i == v.tab;
        int top_row = v.tab_row == 0 && !v.close_focus;
        set_bg(v.tab_box[i], active ? (top_row ? video_theme_accent() : C_SWITCH_OFF) : C_TOPBAR);
        set_text_colour(v.tab_text[i], active ? (top_row ? 0xf0f0f0 : C_TEXT) : 0xa6a6a6);
    }

    /* Page numbers + title.  Blue belongs only to the active tab row:
     * top icon active -> current page keeps a quiet grey underline;
     * numbered row active -> current page text/underline is blue. */
    for (int i = 0; i < CANON_PAGE_SLOTS; i++)
    {
        int exists = i < tab->page_count;
        int current = exists && i == v.page;
        set_hidden(v.page_text[i], !exists);
        set_hidden(v.page_line[i], !current);
        if (current)
            set_bg(v.page_line[i], v.tab_row == 1 ? video_theme_accent() : C_DIM);
        if (exists)
        {
            set_text_colour(v.page_text[i],
                            v.tab_row == 1 ? (i == v.page ? video_theme_light() : C_DIM)
                                           : C_DIM);
        }
    }
    set_text(v.title, canon_i18n(tab->title));

    set_hidden(v.panel, 1);
    set_hidden(v.marker, 1);
    for (int i = 0; i < CANON_OPTION_SLOTS; i++)
    {
        set_hidden(v.option_box[i], 1);
        set_hidden(v.option_label[i], 1);
        set_hidden(v.option_detail[i], 1);
        set_hidden(v.option_line[i], 1);
    }

    ensure_focus_visible(page);
    int n = visible_row_count(page);
    int shown = n < CANON_ROW_SLOTS ? n : CANON_ROW_SLOTS;
    for (int i = 0; i < CANON_ROW_SLOTS; i++)
    {
        if (i >= shown || v.row_scroll + i >= n)
        {
            set_hidden(v.row_box[i], 1);
            continue;
        }
        int ri = nth_visible_row(page, v.row_scroll + i);
        fill_row(i, ri, ROW_Y + i * ROW_H,
                 v.content_active && !v.close_focus && ri == v.focus);
    }
}

static void update_close_focus(void)
{
    set_bg(v.close_box, v.close_focus ? video_theme_accent() : C_TOPBAR);
    set_text_colour(v.close_glyph, v.close_focus ? 0xf0f0f0 : 0xd0d0d0);
}

static void update_open_choice(void)
{
    const canon_row_t *row = &canon_rows[v.open];
    const canon_tab_t *tab = &canon_tabs[v.tab];
    const canon_page_t *page = &canon_pages[tab->page_start + v.page];
    int is_iso = strcmp(row->id, "iso") == 0;
    int is_aperture = strcmp(row->id, "aperture") == 0;
    const canon_option_t *options = is_aperture ? aperture_options
        : is_iso ? iso_options : &canon_options[row->option_start];

    set_text(v.title, canon_i18n(tab->title));

    fill_row(0, v.open, ROW_Y, 1);
    for (int i = 1; i < CANON_ROW_SLOTS; i++)
        set_hidden(v.row_box[i], 1);

    int count = is_aperture ? aperture_option_count
        : is_iso ? iso_option_count : row->option_count;
    int shown = count < CANON_OPTION_SLOTS ? count : CANON_OPTION_SLOTS;
    lv_obj_set_size(v.panel, ACCORDION_W, 4 + shown * OPTION_H);
    lv_obj_set_style_border_width(v.panel, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(v.panel, canon_colour(video_theme_accent()), LV_PART_MAIN);
    set_hidden(v.panel, 0);

    for (int i = 0; i < CANON_OPTION_SLOTS; i++)
    {
        int visible = i < shown;
        set_hidden(v.option_box[i], !visible);
        set_hidden(v.option_label[i], !visible);
        set_hidden(v.option_detail[i], 1);
        set_hidden(v.option_line[i], !visible);
        if (!visible) continue;

        int oi = v.option_scroll + i;
        if (oi >= count)
        {
            set_hidden(v.option_box[i], 1);
            set_hidden(v.option_label[i], 1);
            set_hidden(v.option_line[i], 1);
            continue;
        }
        const canon_option_t *option = &options[oi];
        int cursor = oi == v.option_cursor;
        int option_locked = option_locked_for_camera(row, option);
        int oy = OPTION_Y + i * OPTION_H;
        lv_obj_set_pos(v.option_box[i], OPTION_X, oy);
        set_bg(v.option_box[i], cursor ? C_OPTION_ON : C_OPTION);
        set_text(v.option_label[i], canon_i18n(option->label));
        lv_obj_set_pos(v.option_label[i], 24, 6);
        set_text_colour(v.option_label[i], option_locked ? C_FAINT : (cursor ? 0xffffff : C_TEXT));
        if (!option_locked && is_aspect_guide(row))
        {
            uint32_t gc = guide_colour(option->label);
            if (gc) set_text_colour(v.option_label[i], gc);
        }

        if (option->detail[0])
        {
            lv_obj_update_layout(v.option_label[i]);
            int label_w = lv_obj_get_width(v.option_label[i]);
            set_text(v.option_detail[i], canon_i18n(option->detail));
            set_text_colour(v.option_detail[i], option_locked ? C_FAINT : C_DIM);
            int detail_x = 24 + label_w + 10;
            int detail_w = OPTION_W - detail_x - 8;
            lv_obj_set_width(v.option_detail[i], detail_w > 20 ? detail_w : 20);
            lv_obj_set_pos(v.option_detail[i], detail_x, 13);
            set_hidden(v.option_detail[i], 0);
        }
        else
        {
            set_text(v.option_detail[i], "");
            set_hidden(v.option_detail[i], 1);
        }
    }

    set_hidden(v.marker, 1);
    if (v.option_cursor >= v.option_scroll)
    {
        int slot = v.option_cursor - v.option_scroll;
        lv_obj_set_pos(v.marker, ACCORDION_X - 11, OPTION_Y + slot * OPTION_H + 11);
        set_hidden(v.marker, 0);
    }

    (void)page;
}

static void update_text_and_help(void)
{
    const canon_tab_t *tab = &canon_tabs[v.tab];
    const canon_page_t *page = &canon_pages[tab->page_start + v.page];
    const char *help = "";
    if (v.close_focus) help = "Close the Magic Lantern menu.";
    else if (v.note[0]) help = v.note;
    else if (v.open >= 0) help = canon_rows[v.open].help;
    else if (v.focus >= page->row_start && v.focus < page->row_start + page->row_count)
        help = canon_rows[v.focus].help;
    else help = tab->title;
    set_text(v.hint, canon_i18n(help));
    set_text_colour(v.hint, v.note_warning ? C_WARN : 0xa3a3a3);

    int rid = find_value_id("resolution");
    int fid = find_value_id("fps");
    if (rid >= 0 && fid >= 0)
    {
        char buf[80];
        snprintf(buf, sizeof(buf), "%s \xC2\xB7 %s", values[rid], values[fid]);
        set_text(v.output, buf);
    }
}

static void update_guide_preview(void)
{
    int id43 = find_value_id("guide43");
    int id169 = find_value_id("guide169");
    int id239 = find_value_id("guide239");
    const char *v43 = id43 >= 0 ? values[id43] : "OFF";
    const char *v169 = id169 >= 0 ? values[id169] : "OFF";
    const char *v239 = id239 >= 0 ? values[id239] : "OFF";
    uint32_t c43 = guide_colour(v43);
    uint32_t c169 = guide_colour(v169);
    uint32_t c239 = guide_colour(v239);

    set_hidden(v.g43, !c43);
    set_hidden(v.g169, !c169);
    set_hidden(v.g239, !c239);
    set_hidden(v.g43_label, !c43);
    set_hidden(v.g169_label, !c169);
    set_hidden(v.g239_label, !c239);
    if (c43)
    {
        lv_obj_set_style_border_color(v.g43, canon_colour(c43), LV_PART_MAIN);
        set_text_colour(v.g43_label, c43);
    }
    if (c169)
    {
        lv_obj_set_style_border_color(v.g169, canon_colour(c169), LV_PART_MAIN);
        set_text_colour(v.g169_label, c169);
    }
    if (c239)
    {
        lv_obj_set_style_border_color(v.g239, canon_colour(c239), LV_PART_MAIN);
        set_text_colour(v.g239_label, c239);
    }
    set_hidden(v.preview, 0);
}

/* Transparent guide-overlay mode.  Index0 is the BMP overlay's transparent
 * colour, so LiveView shows through everywhere except the guide lines and
 * footer.  This uses LVGL's existing transparent-overlay path, not the slow
 * raw_rec_update_preview() replacement renderer.  Menu chrome is hidden
 * while active; SET/BACK restores the normal opaque Canon menu. */
static void set_guide_preview_mode(int on)
{
    v.guide_preview = on ? 1 : 0;
    if (!v.built || v.preview == NULL) return;

    uint32_t n = lv_obj_get_child_count(v.root);
    if (on)
    {
        for (uint32_t i = 0; i < n; i++)
        {
            lv_obj_t *ch = lv_obj_get_child(v.root, (int32_t)i);
            if (ch != v.preview) set_hidden(ch, 1);
        }
        /* gray(0) => palette index0 = transparent in the BMP overlay. */
        lv_obj_set_style_bg_color(v.root, lv_color_black(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(v.root, LV_OPA_COVER, LV_PART_MAIN);
        update_guide_preview();
    }
    else
    {
        for (uint32_t i = 0; i < n; i++)
            set_hidden(lv_obj_get_child(v.root, (int32_t)i), 0);
        set_hidden(v.preview, 1);
        set_bg(v.root, C_SCREEN);
    }
}

static void quick_center_glyph(lv_obj_t *label, const lv_font_t *font,
                               uint32_t codepoint)
{
    lv_font_glyph_dsc_t g;
    if (!lv_font_get_glyph_dsc(font, &g, codepoint, 0))
    {
        lv_obj_center(label);
        return;
    }
    int adv_px = g.adv_w;     /* lv_font_get_glyph_dsc already returns px */
    int dx = adv_px / 2 - g.ofs_x - g.box_w / 2;
    int dy = font->base_line - (font->line_height + 1) / 2
             + (g.box_h + 1) / 2 + g.ofs_y;
    lv_obj_align(label, LV_ALIGN_CENTER, dx, dy);
}

static int quick_modal_value(int i)
{
    return menu_get_value_from_script("Overlay", quick_items[i].entry) > 0;
}

static void quick_modal_update(void)
{
    if (!v.built || v.quick == NULL) return;

    for (int i = 0; i < QUICK_MODAL_COUNT; i++)
    {
        int on = quick_modal_value(i);
        int focused = v.quick_focus == i;
        set_bg(v.quick_button[i], on ? C_TEXT : C_SCREEN);
        set_text_colour(v.quick_glyph[i], on ? C_SCREEN : C_TEXT);
        set_text_colour(v.quick_name[i], on ? C_TEXT : 0xa3a3a3);
        uint32_t border = focused ? video_theme_accent() : (on ? C_TEXT : C_BORDER);
        lv_obj_set_style_border_color(v.quick_button[i], canon_colour(border), LV_PART_MAIN);
        lv_obj_set_style_border_width(v.quick_button[i], focused ? 3 : 2, LV_PART_MAIN);
    }
    for (int j = 0; j < QUICK_ACTION_COUNT; j++)
    {
        int primary = j == 0; /* Video OS: fill theme when selected */
        int focused = v.quick_focus == QUICK_MODAL_COUNT + j;
        set_bg(v.quick_action[j],
               primary && focused ? video_theme_accent() : C_ROW);
        uint32_t border = focused ? video_theme_accent() : C_BORDER;
        lv_obj_set_style_border_color(v.quick_action[j], canon_colour(border), LV_PART_MAIN);
        lv_obj_set_style_border_width(v.quick_action[j], focused ? 3 : 2, LV_PART_MAIN);
        set_text_colour(v.quick_action_label[j],
                        focused ? C_TEXT_ACTIVE : C_TEXT);
        if (primary)
            set_text_colour(v.quick_action_icon, C_TEXT_ACTIVE);
    }
}

static void quick_modal_toggle(int i)
{
    if (i < 0 || i >= QUICK_MODAL_COUNT) return;
    int on = !quick_modal_value(i);
    int written = overlay_toggle_write(quick_items[i].id, on);
    if (written == 1 && on && strcmp(quick_items[i].id, "magicZoom") == 0)
    {
        /* Make the quick Magic Zoom tile immediately visible regardless of
         * the camera's saved trigger mode.  The Overlay page still offers
         * Zoom.REC, Focus+ZREC, ZoomIn (+) and Always On. */
        menu_set_value_from_script("Magic Zoom", "Trigger mode", 4);
    }
    quick_modal_update();
}

static void set_quick_modal_mode(int on)
{
    if (!v.built || v.quick == NULL) return;

    if (on && v.guide_preview)
        set_guide_preview_mode(0);

    v.quick_modal = on ? 1 : 0;
    v.quick_touch_latched = 0;
    uint32_t n = lv_obj_get_child_count(v.root);
    if (on)
    {
        for (uint32_t i = 0; i < n; i++)
        {
            lv_obj_t *ch = lv_obj_get_child(v.root, (int32_t)i);
            if (ch != v.quick) set_hidden(ch, 1);
        }
        set_bg(v.root, C_SCREEN);
        lv_obj_set_style_bg_opa(v.root, LV_OPA_COVER, LV_PART_MAIN);
        set_hidden(v.quick, 0);
        quick_modal_update();
    }
    else
    {
        for (uint32_t i = 0; i < n; i++)
            set_hidden(lv_obj_get_child(v.root, (int32_t)i), 0);
        set_hidden(v.preview, 1);
        set_hidden(v.quick, 1);
        set_bg(v.root, C_SCREEN);
    }
}

static void quick_modal_open_videoos(void)
{
    set_quick_modal_mode(0);
    close_options();
    v.open = -1;
    v.tab = 2;
    v.page = 0;
    v.tab_row = 0;
    v.content_active = 0;
    v.row_scroll = 0;
    v.note[0] = 0;
    v.note_warning = 0;
    v.focus = canon_pages[canon_tabs[v.tab].page_start].row_start;
    canon_menu_enter_home();
}

static void quick_modal_activate(int i)
{
    if (i < 0) return;
    videoos_feedback_beep();
    if (i < QUICK_MODAL_COUNT)
        quick_modal_toggle(i);
    else if (i == QUICK_MODAL_COUNT)
        quick_modal_open_videoos();
    else if (i == QUICK_MODAL_COUNT + 1)
    {
        set_quick_modal_mode(0);
        canon_menu_show_ml_settings();
    }
    else if (i == QUICK_MODAL_COUNT + 2)
    {
        set_quick_modal_mode(0);
        gui_stop_menu();
    }
}

void canon_menu_show_quick_modal(void)
{
    if (!v.built) return;
    v.quick_focus = 0;
    set_quick_modal_mode(1);
}

int canon_menu_quick_modal_active(void)
{
    return v.quick_modal;
}

void canon_menu_quick_modal_touch_up(void)
{
    v.quick_touch_latched = 0;
}

int canon_menu_quick_modal_touch(int x, int y)
{
    if (!v.built || !v.quick_modal) return 0;
    if (v.quick_touch_latched) return 1;
    v.quick_touch_latched = 1;

    for (int i = 0; i < QUICK_MODAL_COUNT; i++)
    {
        int col = i % QUICK_MODAL_COLUMNS;
        int row = i / QUICK_MODAL_COLUMNS;
        int bx = QUICK_MODAL_X + col * (QUICK_MODAL_TILE + QUICK_MODAL_GAP);
        int by = QUICK_MODAL_Y + row * (QUICK_MODAL_TILE + QUICK_MODAL_GAP);
        int px = x - (bx + QUICK_MODAL_TILE / 2);
        int py = y - (by + QUICK_MODAL_TILE / 2);
        int hit = QUICK_MODAL_TILE / 2 + 6;
        int on_label = x >= bx && x < bx + QUICK_MODAL_TILE &&
                       y >= by + QUICK_MODAL_TILE && y < by + QUICK_MODAL_TILE + 28;
        if (px * px + py * py <= hit * hit || on_label)
        {
            v.quick_focus = i;
            quick_modal_activate(i);
            return 1;
        }
    }
    for (int j = 0; j < QUICK_ACTION_COUNT; j++)
    {
        int bx = quick_action_x(j);
        int bw = quick_action_w(j);
        if (x >= bx - 6 && x < bx + bw + 6 &&
            y >= QUICK_ACTION_Y - 6 && y < QUICK_ACTION_Y + QUICK_ACTION_H + 6)
        {
            v.quick_focus = QUICK_MODAL_COUNT + j;
            quick_modal_activate(QUICK_MODAL_COUNT + j);
            return 1;
        }
    }
    return 1;
}

void canon_menu_build(lv_obj_t *screen)
{
    if (v.built) return;
    memset(&v, 0, sizeof(v));
    v.open = -1;
    v.tab = 2;  /* Recording / Media Setup */
    v.page = 0;
    v.tab_row = 0;
    for (int i = 0; i < CANON_VALUE_COUNT; i++) values[i] = canon_value_initial[i];
    /* The prototype's raster readout is 70D-specific.  The 6D's max 3x3
     * movie readout is 1824 x 1216; the aspect row recomputes below. */
    if (is_camera("6D", "1.1.6"))
    {
        int rid = find_value_id("resolution");
        if (rid >= 0) values[rid] = "1824 \xC3\x97 1216";
    }
    sync_fps_value_from_camera();
    sync_aspect_value_from_camera();
    refresh_resolution_text();
    apply_real_open_gate_defaults();
    sync_overlay_values_from_camera();
    {
        int beep_value = find_value_id("menuBeep");
        if (beep_value >= 0)
            values[beep_value] = videoos_menu_beep ? "ON" : "OFF";
    }
    int sid = find_value_id("shutterFineTune");
    if (sid >= 0)
    {
        snprintf(shutterbuf, sizeof(shutterbuf), "%d", shutter_fine_offset);
        values[sid] = shutterbuf;
    }

    const lv_font_t *f20 = &ml_font_sans_20;
    const lv_font_t *f18 = &ml_font_sans_18;

    v.root = make_box(screen, C_SCREEN, 0, 0, 720, 480);
    make_box(v.root, C_TOPBAR, 0, 0, 720, TOPBAR_H);
    make_box(v.root, C_PAGEBAR, 0, PAGEBAR_Y, 720, PAGEBAR_H);
    make_box(v.root, C_TOPBAR, 0, ROW_Y - 1, 720, 1);

    for (int i = 0; i < CANON_TAB_SLOTS; i++)
    {
        v.tab_box[i] = make_box(v.root, C_TOPBAR, 8 + i * 54, 5, 50, 40);
        v.tab_text[i] = make_label(v.tab_box[i], &ml_font_sans_28, 0xa6a6a6, tab_icon[i], 0, 4, 50);
        lv_obj_set_style_text_align(v.tab_text[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    }

    for (int i = 0; i < CANON_PAGE_SLOTS; i++)
    {
        char num[3] = { (char)('1' + i), 0, 0 };
        v.page_text[i] = make_label(v.root, &ml_font_sans_28, 0xa4a4a4, num, 12 + i * 44, 58, 36);
        lv_obj_set_style_text_align(v.page_text[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        v.page_line[i] = make_box(v.root, C_DIM, 12 + i * 44, 91, 36, 4);
    }

    v.title = make_label(v.root, &ml_font_sans_28, 0xb6b6b6, "", 300, 58, 400);
    lv_obj_set_style_text_align(v.title, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);

    /* The X is a real D-pad target: focus turns the tile blue, SET closes. */
    v.close_box = make_box(v.root, C_TOPBAR, 660, 2, 52, 48);
    v.close_glyph = make_label(v.close_box, &ml_font_sans_32, 0xd0d0d0, LV_SYMBOL_SETTINGS, 0, 0, 0);
    lv_obj_center(v.close_glyph);
    lv_obj_set_style_text_align(v.close_glyph, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    for (int i = 0; i < CANON_ROW_SLOTS; i++)
    {
        lv_obj_t *row = v.row_box[i] = make_box(v.root, C_ROW, 0, ROW_Y + i * ROW_H, ROW_W, ROW_H);
        v.row_line[i] = make_box(row, C_LINE, 0, ROW_H - 2, ROW_W, 1);
        v.row_label[i] = make_label(row, &ml_font_sans_28, C_TEXT, "", ROW_LABEL_X, 7, ROW_LABEL_W);
        v.row_value[i] = make_label(row, &ml_font_sans_28, C_TEXT, "", ROW_VALUE_X, 7, ROW_VALUE_W);
        v.row_meta[i] = make_label(row, f18, C_DIM, "", 510, 14, 170);
        v.row_chevron[i] = make_label(row, f20, C_FAINT, CHEVRON_RIGHT, ROW_ICON_X, 13, 24);
        lv_obj_set_style_text_align(v.row_chevron[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        /* shadcn switch geometry scaled for the 70D's larger Canon rows:
         * 44x26 track, 22px thumb, 2px inset.  The checked thumb is
         * translated to the far right (20px), unchecked stays at 2px. */
        v.row_track[i] = make_box(row, C_TRACK_OFF, 660, 11, 44, 26);
        lv_obj_set_style_bg_opa(v.row_track[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_radius(v.row_track[i], 13, LV_PART_MAIN);
        lv_obj_set_style_border_width(v.row_track[i], 0, LV_PART_MAIN);
        v.row_knob[i] = make_box(v.row_track[i], C_TEXT, 2, 2, 22, 22);
        lv_obj_set_style_radius(v.row_knob[i], 11, LV_PART_MAIN);
        set_hidden(v.row_track[i], 1);
        set_hidden(v.row_knob[i], 1);
    }

    make_box(v.root, C_TOPBAR, 0, BOTTOM_Y, 720, 1);
    v.hint = make_label(v.root, f18, 0xa3a3a3, "", 19, 437, 482);
    lv_label_set_long_mode(v.hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_max_height(v.hint, 42, LV_PART_MAIN);
    v.output = make_label(v.root, f20, 0xd2d2d2, "", 510, 443, 190);
    lv_obj_set_style_text_align(v.output, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);

    v.panel = make_box(v.root, C_PANEL, ACCORDION_X, ROW_Y + ROW_H, ACCORDION_W, 4 + OPTION_H);
    lv_obj_set_style_border_width(v.panel, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(v.panel, canon_colour(video_theme_accent()), LV_PART_MAIN);
    for (int i = 0; i < CANON_OPTION_SLOTS; i++)
    {
        lv_obj_t *option = v.option_box[i] = make_box(v.root, C_OPTION, OPTION_X, OPTION_Y + i * OPTION_H, OPTION_W, OPTION_H);
        v.option_line[i] = make_box(option, C_LINE, 0, OPTION_H - 1, OPTION_W, 1);
        v.option_label[i] = make_label(option, &ml_font_sans_28, C_TEXT, "", 24, 6, 0);
        v.option_detail[i] = make_label(option, f18, C_DIM, "", 0, 12, 0);
        set_hidden(option, 1);
        set_hidden(v.option_label[i], 1);
        set_hidden(v.option_detail[i], 1);
    }
    v.marker = make_box(v.root, C_GREEN, ACCORDION_X - 11, OPTION_Y + 11, 5, 24);
    lv_obj_set_style_radius(v.marker, 2, LV_PART_MAIN);
    set_hidden(v.marker, 1);
    set_hidden(v.panel, 1);

    /* Guide preview. It is a static view-only layout check (dark backing,
     * not a camera image), with the same boxes shown in the React study. */
    v.preview = make_box(v.root, C_SCREEN, 0, 0, 720, 480);
    lv_obj_set_style_bg_opa(v.preview, LV_OPA_TRANSP, LV_PART_MAIN);
    v.g43 = make_guide_box(v.preview, 0xff5147, 41, 1, 638, 478);
    v.g169 = make_guide_box(v.preview, 0xffd60a, 1, 38, 718, 404);
    v.g239 = make_guide_box(v.preview, 0x35d65a, 1, 90, 718, 300);
    v.g43_label = make_label(v.preview, f18, C_TEXT, "4:3", 49, 2, 80);
    v.g169_label = make_label(v.preview, f18, C_TEXT, "16:9", 9, 39, 80);
    v.g239_label = make_label(v.preview, f18, C_TEXT, "2.39:1", 9, 92, 90);
    make_box(v.preview, C_TOPBAR, 0, 438, 720, 1);
    make_label(v.preview, f18, 0xc8c8c8, "Cropmarks preview", 16, 450, 145);
    make_label(v.preview, f18, 0xa3a3a3, "Screen only - never recorded", 170, 450, 300);
    make_label(v.preview, f18, 0xd2d2d2, "SET / BACK to return", 530, 450, 180);
    set_hidden(v.g43, 1);
    set_hidden(v.g169, 1);
    set_hidden(v.g239, 1);
    set_hidden(v.g43_label, 1);
    set_hidden(v.g169_label, 1);
    set_hidden(v.g239_label, 1);
    set_hidden(v.preview, 1);

    /* Quick landing: eight overlay toggles in a 4x2 grid + actions. */
    v.quick = make_box(v.root, C_SCREEN, 0, 0, 720, 480);
    lv_obj_set_style_bg_opa(v.quick, LV_OPA_TRANSP, LV_PART_MAIN);

    for (int i = 0; i < QUICK_MODAL_COUNT; i++)
    {
        int col = i % QUICK_MODAL_COLUMNS;
        int row = i / QUICK_MODAL_COLUMNS;
        int bx = QUICK_MODAL_X + col * (QUICK_MODAL_TILE + QUICK_MODAL_GAP);
        int by = QUICK_MODAL_Y + row * (QUICK_MODAL_TILE + QUICK_MODAL_GAP);

        v.quick_button[i] = make_box(v.quick, C_SCREEN, bx, by,
                                     QUICK_MODAL_TILE, QUICK_MODAL_TILE);
        lv_obj_set_style_radius(v.quick_button[i], QUICK_MODAL_TILE / 2, LV_PART_MAIN);
        lv_obj_set_style_border_width(v.quick_button[i], 2, LV_PART_MAIN);
        lv_obj_set_style_border_color(v.quick_button[i], canon_colour(C_BORDER), LV_PART_MAIN);

        v.quick_glyph[i] = make_label(v.quick_button[i], &ml_font_sans_32, C_TEXT,
                                      quick_items[i].glyph, 0, 0, 0);
        quick_center_glyph(v.quick_glyph[i], &ml_font_sans_32, quick_items[i].codepoint);

        v.quick_name[i] = make_label(v.quick, f18, 0xa3a3a3,
                                     quick_items[i].label, bx - 10, by + 82, QUICK_MODAL_TILE + 20);
        lv_obj_set_style_text_align(v.quick_name[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    }

    static const char *const action_labels[QUICK_ACTION_COUNT] =
    {
        "Video OS",              /* icon is a separate theme-coloured label */
        LV_SYMBOL_SETTINGS " Settings", /* gear icon + text */
        LV_SYMBOL_CLOSE,         /* centered X close icon */
    };
    for (int j = 0; j < QUICK_ACTION_COUNT; j++)
    {
        int bx = quick_action_x(j);
        int bw = quick_action_w(j);
        v.quick_action[j] = make_box(v.quick, C_ROW, bx, QUICK_ACTION_Y,
                                     bw, QUICK_ACTION_H);
        lv_obj_set_style_radius(v.quick_action[j], 8, LV_PART_MAIN);
        lv_obj_set_style_border_width(v.quick_action[j], 2, LV_PART_MAIN);
        lv_obj_set_style_border_color(v.quick_action[j], canon_colour(C_BORDER), LV_PART_MAIN);
        if (j == 0)
        {
            lv_point_t icon_size, text_size;
            const lv_font_t *font = &ml_font_sans_20;
            lv_text_get_size(&icon_size, "\xEF\x80\xBD", font, 0, 0,
                             LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            lv_text_get_size(&text_size, action_labels[0], font, 0, 0,
                             LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            int gap = 5;
            int start_x = (bw - (icon_size.x + gap + text_size.x)) / 2;
            v.quick_action_icon = make_label(v.quick_action[0], font,
                                             C_TEXT_ACTIVE, "\xEF\x80\xBD",
                                             0, 0, 0);
            lv_obj_align(v.quick_action_icon, LV_ALIGN_LEFT_MID, start_x, 0);
            v.quick_action_label[j] = make_label(v.quick_action[0], font, C_TEXT,
                                                 action_labels[0], 0, 0, 0);
            lv_obj_align(v.quick_action_label[j], LV_ALIGN_LEFT_MID,
                         start_x + icon_size.x + gap, 0);
            continue;
        }
        v.quick_action_label[j] = make_label(v.quick_action[j], &ml_font_sans_20, C_TEXT,
                                             action_labels[j], 0, 0, 0);
        if (j == QUICK_ACTION_COUNT - 1)
            quick_center_glyph(v.quick_action_label[j], &ml_font_sans_20, 0xF00D);
        else
            lv_obj_center(v.quick_action_label[j]);
    }

    lv_obj_t *hint = make_label(v.quick, f18, 0xc8c8c8,
                                "D-pad: choose   SET: toggle / open   Q: close", 90, 450, 540);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    set_hidden(v.quick, 1);

    v.focus = canon_pages[canon_tabs[v.tab].page_start].row_start;
    v.built = 1;
    set_hidden(v.root, 1);
}

int canon_menu_is_active(const struct menu_view_state *state)
{
    if (!home_active)
        return 0;
    if (state == NULL || state->selected_menu == NULL || state->submenu != NULL)
        return 0;
    if (state->edit_mode || state->help_active || state->page != NULL)
        return 0;
    return strcmp(state->selected_menu->name, "Movie") == 0;
}

void canon_menu_enter_home(void)
{
    home_active = 1;
}

void canon_menu_set_visible(int visible)
{
    if (!v.built) return;
    set_hidden(v.root, !visible);
}

void canon_menu_close(void)
{
    home_active = 0;
    v.open = -1;
    v.close_focus = 0;
    if (v.quick_modal) set_quick_modal_mode(0);
    if (v.guide_preview) set_guide_preview_mode(0);
    v.guide_preview = 0;
    v.note[0] = 0;
    v.note_warning = 0;
    /* Each camera-side menu open starts on Recording / Format, like the
     * prototype's default.  Values are kept for the module lifetime. */
    v.tab = 2;
    v.page = 0;
    v.tab_row = 0;
    v.content_active = 0;
    v.row_scroll = 0;
    v.focus = canon_pages[canon_tabs[2].page_start].row_start;
}

void canon_menu_redraw(const struct menu_view_state *state)
{
    (void)state;
    if (!v.built) return;

    if (v.quick_modal)
    {
        quick_modal_update();
        return;
    }

    if (v.guide_preview)
    {
        update_guide_preview();
        return;
    }

    /* Tabs are only the left bar; page bar text and title vary by page. */
    for (int i = 0; i < CANON_PAGE_SLOTS; i++)
    {
        int exists = i < canon_tabs[v.tab].page_count;
        set_hidden(v.page_text[i], !exists);
        set_hidden(v.page_line[i], !exists || i != v.page);
        if (exists) set_text_colour(v.page_text[i], i == v.page ? 0xffffff : 0xa4a4a4);
    }

    if (v.open >= 0) update_open_choice();
    else update_standard_page();
    update_text_and_help();
    update_close_focus();
}

const char *canon_menu_resolution_readout(void)
{
    return resbuf;
}

/* Display value of the saved language row (also used by the host boot test). */
const char *canon_menu_language_readout(void)
{
    int id = find_value_id("language");
    return id >= 0 ? values[id] : "";
}

void canon_menu_show_ml_settings(void)
{
    if (!v.built) return;
    close_options();
    home_active = 0;
    select_menu_by_name("Expo", NULL);
    v.note[0] = 0;
    v.note_warning = 0;
}

void canon_menu_touch_feedback(void)
{
    videoos_feedback_beep();
}

static int touch_hit(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

/* Touch navigation for the Video OS menu.  A tap selects and activates the
 * item under the finger, mirroring the D-pad's SET action:
 *   - icon tabs and numbered pages switch immediately;
 *   - a setting row toggles / opens its choices / runs its action;
 *   - an open choice list applies the tapped option;
 *   - the top-right gear stays handled by lvgl_ui_touch (opens ML settings).
 * Tapping the row that opened a choice list closes the list again. */
int canon_menu_touch(int x, int y)
{
    if (!v.built) return 0;
    if (v.quick_modal) return canon_menu_quick_modal_touch(x, y);
    if (v.guide_preview)
    {
        if (touch_hit(x, y, 0, 0, 720, 480))
        {
            set_guide_preview_mode(0);
            videoos_feedback_beep();
        }
        return 1;
    }

    /* Top tab bar.  The gear at x=660..712 is handled before this call. */
    if (touch_hit(x, y, 0, 0, 720, TOPBAR_H))
    {
        for (int i = 0; i < CANON_TAB_COUNT; i++)
        {
            if (touch_hit(x, y, 6 + i * 54, 0, 54, TOPBAR_H))
            {
                v.tab = i;
                v.page = 0;
                v.tab_row = 0;
                v.content_active = 0;
                v.close_focus = 0;
                v.row_scroll = 0;
                close_options();
                v.focus = nth_visible_row(&canon_pages[canon_tabs[v.tab].page_start], 0);
                v.note[0] = 0;
                v.note_warning = 0;
                videoos_feedback_beep();
                return 1;
            }
        }
        return 1;
    }

    const canon_tab_t *tab = &canon_tabs[v.tab];
    const canon_page_t *page = &canon_pages[tab->page_start + v.page];

    /* Numbered page row.  Slots are 44 px wide, same as the labels. */
    if (touch_hit(x, y, 0, PAGEBAR_Y, 720, PAGEBAR_H))
    {
        for (int i = 0; i < tab->page_count && i < CANON_PAGE_SLOTS; i++)
        {
            if (touch_hit(x, y, 6 + i * 44, PAGEBAR_Y, 44, PAGEBAR_H))
            {
                v.page = i;
                v.tab_row = 1;
                v.content_active = 0;
                v.close_focus = 0;
                v.row_scroll = 0;
                close_options();
                page = &canon_pages[tab->page_start + v.page];
                v.focus = nth_visible_row(page, 0);
                v.note[0] = 0;
                v.note_warning = 0;
                videoos_feedback_beep();
                return 1;
            }
        }
        return 1;
    }

    /* Open choice list. */
    if (v.open >= 0)
    {
        const canon_row_t *row = &canon_rows[v.open];
        int count = row->option_count;
        if (strcmp(row->id, "aperture") == 0) count = aperture_option_count;
        else if (strcmp(row->id, "iso") == 0) count = iso_option_count;

        int slots = count < CANON_OPTION_SLOTS ? count : CANON_OPTION_SLOTS;
        if (touch_hit(x, y, OPTION_X, OPTION_Y, OPTION_W, slots * OPTION_H))
        {
            int slot = (y - OPTION_Y) / OPTION_H;
            int oi = v.option_scroll + slot;
            if (oi >= 0 && oi < count)
            {
                set_option_cursor(oi);
                canon_menu_key(MENU_RENDERER_KEY_SET);
            }
            return 1;
        }
        /* Tap the opened row to close the list. */
        if (touch_hit(x, y, ROW_X, ROW_Y, ROW_W, ROW_H))
        {
            close_options();
            videoos_feedback_beep();
        }
        return 1;
    }

    /* Setting rows. */
    if (touch_hit(x, y, ROW_X, ROW_Y, ROW_W, BOTTOM_Y - ROW_Y))
    {
        int slot = (y - ROW_Y) / ROW_H;
        int visible = visible_row_count(page);
        if (slot >= 0 && slot < CANON_ROW_SLOTS && v.row_scroll + slot < visible)
        {
            int row_index = nth_visible_row(page, v.row_scroll + slot);
            v.focus = row_index;
            v.content_active = 1;
            v.tab_row = 1;
            v.close_focus = 0;
            v.note[0] = 0;
            v.note_warning = 0;
            if (canon_rows[row_index].kind == CANON_KIND_STEPPER)
            {
                /* Left half steps down, right half steps up. */
                canon_menu_key(x < ROW_W / 2 ? MENU_RENDERER_KEY_LEFT
                                             : MENU_RENDERER_KEY_RIGHT);
            }
            else
            {
                canon_menu_key(MENU_RENDERER_KEY_SET);
            }
        }
        return 1;
    }

    return 1;
}

int canon_menu_key(enum menu_renderer_key key)
{
    if (!v.built) return 0;
    if (key == MENU_RENDERER_KEY_NONE) return 0;

    if (v.quick_modal)
    {
        if (key == MENU_RENDERER_KEY_LEFT || key == MENU_RENDERER_KEY_RIGHT)
        {
            int left = key == MENU_RENDERER_KEY_LEFT;
            if (v.quick_focus < QUICK_MODAL_COUNT)
            {
                int row = v.quick_focus / QUICK_MODAL_COLUMNS;
                int col = v.quick_focus % QUICK_MODAL_COLUMNS;
                col = (col + (left ? QUICK_MODAL_COLUMNS - 1 : 1)) % QUICK_MODAL_COLUMNS;
                v.quick_focus = row * QUICK_MODAL_COLUMNS + col;
            }
            else
            {
                int pos = v.quick_focus - QUICK_MODAL_COUNT;
                pos = (pos + (left ? QUICK_ACTION_COUNT - 1 : 1)) % QUICK_ACTION_COUNT;
                v.quick_focus = QUICK_MODAL_COUNT + pos;
            }
        }
        else if (key == MENU_RENDERER_KEY_UP)
        {
            if (v.quick_focus < QUICK_MODAL_COLUMNS)
                ; /* top row: stay */
            else if (v.quick_focus < QUICK_MODAL_COUNT)
                v.quick_focus -= QUICK_MODAL_COLUMNS;
            else
            {
                /* Video OS lands under bottom column 1; Settings and X align
                 * with bottom columns 2 and 3. */
                int pos = v.quick_focus - QUICK_MODAL_COUNT;
                v.quick_focus = QUICK_MODAL_COLUMNS + (pos == 0 ? 1 : pos + 1);
            }
        }
        else if (key == MENU_RENDERER_KEY_DOWN)
        {
            if (v.quick_focus < QUICK_MODAL_COLUMNS)
                v.quick_focus += QUICK_MODAL_COLUMNS;
            else if (v.quick_focus < QUICK_MODAL_COUNT)
            {
                int col = v.quick_focus % QUICK_MODAL_COLUMNS;
                v.quick_focus = QUICK_MODAL_COUNT + (col >= 2 ? col - 1 : 0);
            }
            /* bottom action buttons: stay */
        }
        else if (key == MENU_RENDERER_KEY_SET)
            quick_modal_activate(v.quick_focus);
        else if (key == MENU_RENDERER_KEY_BACK)
        {
            set_quick_modal_mode(0);
            gui_stop_menu();
            return 1;
        }
        else
            return 1;
        quick_modal_update();
        return 1;
    }

    if (v.guide_preview)
    {
        if (key == MENU_RENDERER_KEY_SET || key == MENU_RENDERER_KEY_BACK)
        {
            set_guide_preview_mode(0);
            videoos_feedback_beep();
        }
        return 1;
    }

    if (v.close_focus)
    {
        if (key == MENU_RENDERER_KEY_SET)
        {
            v.close_focus = 0;
            canon_menu_show_ml_settings();
            videoos_feedback_beep();
        }
        else if (key == MENU_RENDERER_KEY_DOWN || key == MENU_RENDERER_KEY_LEFT ||
                 key == MENU_RENDERER_KEY_BACK)
        {
            v.close_focus = 0;
            v.tab_row = 0;
            v.content_active = 0;
        }
        v.note[0] = 0;
        v.note_warning = 0;
        return 1;
    }

    /* D-pad route to the close button: Up from the top icon row, or Right
     * past the last tab.  SET closes; Down/Left returns to the icon row. */
    if (v.open < 0 && !v.content_active && v.tab_row == 0 &&
        key == MENU_RENDERER_KEY_UP)
    {
        v.close_focus = 1;
        v.note[0] = 0;
        v.note_warning = 0;
        return 1;
    }

    const canon_tab_t *tab = &canon_tabs[v.tab];
    const canon_page_t *page = &canon_pages[tab->page_start + v.page];

    if (v.open >= 0)
    {
        const canon_row_t *row = &canon_rows[v.open];
        if (key == MENU_RENDERER_KEY_UP || key == MENU_RENDERER_KEY_LEFT)
        {
            set_option_cursor(v.option_cursor - 1);
            v.note[0] = 0;
            v.note_warning = 0;
        }
        else if (key == MENU_RENDERER_KEY_DOWN || key == MENU_RENDERER_KEY_RIGHT)
        {
            set_option_cursor(v.option_cursor + 1);
            v.note[0] = 0;
            v.note_warning = 0;
        }
        else if (key == MENU_RENDERER_KEY_SET)
        {
            const canon_option_t *choice = strcmp(row->id, "aperture") == 0
                ? &aperture_options[v.option_cursor]
                : strcmp(row->id, "iso") == 0
                    ? &iso_options[v.option_cursor]
                    : &canon_options[row->option_start + v.option_cursor];
            apply_option(choice);
            videoos_feedback_beep();
        }
        else if (key == MENU_RENDERER_KEY_BACK)
        {
            close_options();
            videoos_feedback_beep();
        }
        return 1;
    }

    switch (key)
    {
        case MENU_RENDERER_KEY_UP:
        case MENU_RENDERER_KEY_DOWN:
            if (!v.content_active)
            {
                if (key == MENU_RENDERER_KEY_DOWN)
                {
                    if (v.tab_row == 0)
                    {
                        v.tab_row = 1;       /* icon row -> numbered pages */
                    }
                    else
                    {
                        v.content_active = 1;
                        v.focus = nth_visible_row(page, 0);
                        v.row_scroll = 0;
                    }
                }
                else if (v.tab_row == 1)
                {
                    v.tab_row = 0;           /* numbered pages -> icon row */
                }
                v.note[0] = 0;
                v.note_warning = 0;
                return 1;
            }
            /* The first setting's Up leaves the list and activates the page
             * row, just like the selection frame returning to tabs. */
            if (key == MENU_RENDERER_KEY_UP && v.focus == nth_visible_row(page, 0))
            {
                v.content_active = 0;
                v.tab_row = 1;
                v.note[0] = 0;
                v.note_warning = 0;
                return 1;
            }
            v.focus = next_visible_row(page, v.focus,
                                       key == MENU_RENDERER_KEY_DOWN ? 1 : -1);
            v.note[0] = 0;
            v.note_warning = 0;
            return 1;

        case MENU_RENDERER_KEY_LEFT:
        case MENU_RENDERER_KEY_RIGHT:
        {
            const canon_row_t *focused_row = &canon_rows[v.focus];
            if (v.content_active && focused_row->kind == CANON_KIND_STEPPER)
            {
                int old_value = shutter_fine_offset;
                int value = old_value + (key == MENU_RENDERER_KEY_RIGHT ? 1 : -1);
                if (value < -500) value = -500;
                if (value > 500) value = 500;
                if (value != old_value &&
                    menu_set_value_from_script("Image Fine-tuning", "Shutter fine-tuning", value) != 1)
                {
                    snprintf(v.note, sizeof(v.note), "%s", "Could not apply Shutter fine-tuning to the camera.");
                    v.note_warning = 1;
                    return 1;
                }
                shutter_fine_offset = value;
                snprintf(shutterbuf, sizeof(shutterbuf), "%d", value);
                values[focused_row->value_id] = shutterbuf;
                v.note[0] = 0;
                v.note_warning = 0;
                videoos_feedback_beep();
                return 1;
            }
            int step = key == MENU_RENDERER_KEY_RIGHT ? 1 : -1;
            /* At the icon row Left/Right changes the top-level tab. */
            if (!v.content_active && v.tab_row == 0)
            {
                if (step > 0 && v.tab == CANON_TAB_COUNT - 1)
                {
                    v.close_focus = 1;
                    v.note[0] = 0;
                    v.note_warning = 0;
                    return 1;
                }
                v.tab = (v.tab + step + CANON_TAB_COUNT) % CANON_TAB_COUNT;
                tab = &canon_tabs[v.tab];
                v.page = 0;
            }
            else
            {
                /* Page row (or a non-stepper setting row) changes pages
                 * inside the current tab; Up returns to the icon row to
                 * switch tabs. */
                v.page = (v.page + step + tab->page_count) % tab->page_count;
                v.tab_row = 1;
            }
            v.content_active = 0;
            page = &canon_pages[tab->page_start + v.page];
            v.focus = nth_visible_row(page, 0);
            v.row_scroll = 0;
            v.note[0] = 0;
            v.note_warning = 0;
            return 1;
        }

        case MENU_RENDERER_KEY_SET:
        {
            v.content_active = 1;
            videoos_feedback_beep();
            const canon_row_t *row = &canon_rows[v.focus];
            if (row->kind == CANON_KIND_TOGGLE)
            {
                int was_on = strcmp(values[row->value_id], "ON") == 0;
                values[row->value_id] = strcmp(values[row->value_id], "ON") == 0 ? "OFF" : "ON";
                v.note[0] = 0;
                v.note_warning = 0;
                if (strcmp(row->id, "rawVideo") == 0)
                {
                    int on = strcmp(values[row->value_id], "ON") == 0;
                    if (menu_set_value_from_script("Movie", "RAW video", on ? 1 : 0) != 1)
                    {
                        snprintf(v.note, sizeof(v.note), "%s", "Could not change RAW video on the camera.");
                        v.note_warning = 1;
                    }
                }
                else if (strcmp(row->id, "tally") == 0)
                {
                    int on = !was_on;
                    if (!set_config_var("videoos.tally.enabled", on ? 1 : 0))
                    {
                        values[row->value_id] = was_on ? "ON" : "OFF";
                        snprintf(v.note, sizeof(v.note), "%s",
                                 "Could not save Tally.");
                        v.note_warning = 1;
                    }
                    else
                    {
                        config_save();
                        snprintf(v.note, sizeof(v.note), "%s",
                                 "Saved. Tally appears only while recording.");
                        v.note_warning = 0;
                    }
                }
                else if (strcmp(row->id, "menuBeep") == 0)
                {
                    int on = !was_on;
                    videoos_menu_beep = on ? 1 : 0;
                    values[row->value_id] = on ? "ON" : "OFF";
                    config_save();
                    v.note[0] = 0;
                    v.note_warning = 0;
                    if (on)
                        videoos_feedback_beep();
                }
                else
                {
                    int overlay_result = overlay_toggle_write(row->id, !was_on);
                    if (overlay_result == 0)
                    {
                        values[row->value_id] = was_on ? "ON" : "OFF";
                        snprintf(v.note, sizeof(v.note), "%s%s%s",
                                 "Could not apply ", row->label, " to the camera.");
                        v.note_warning = 1;
                    }
                }
            }
            else if (row->kind == CANON_KIND_CHOICE)
            {
                open_selected_row();
            }
            else if (row->kind == CANON_KIND_ACTION)
            {
                if (strcmp(row->id, "previewGuides") == 0)
                {
                    v.note[0] = 0;
                    v.note_warning = 0;
                    set_guide_preview_mode(1);
                    return 1;
                }
                snprintf(v.note, sizeof(v.note), "%s",
                         canon_i18n("LVGL preview - action is not wired to the camera yet."));
                v.note_warning = 1;
            }
            return 1;
        }

        case MENU_RENDERER_KEY_BACK:
            /* Hand the screen back to ML's own menu.  Selecting Expo makes
             * canon_menu_is_active() false, so the stock LVGL/ML settings are
             * drawn; the real RAW Video rows there carry ML's crop-factor
             * readout (e.g. 1.60x).  Drop the home latch too: selecting the
             * stock Movie or Modules tab must stay in the simplified menu,
             * not snap back to Video OS. */
            close_options();
            home_active = 0;
            select_menu_by_name("Expo", NULL);
            return 1;

        default:
            return 1;
    }
}

#ifdef MODULE
MODULE_PROPHANDLERS_START()
    MODULE_PROPHANDLER(PROP_VIDEO_MODE)
MODULE_PROPHANDLERS_END()

/* Persist the Video OS theme and shared menu language (Video OS + simplified ML). */
MODULE_CONFIGS_START()
    MODULE_CONFIG(videoos_menu_theme)
    MODULE_CONFIG(videoos_menu_language)
    MODULE_CONFIG(videoos_menu_beep)
MODULE_CONFIGS_END()
#endif
