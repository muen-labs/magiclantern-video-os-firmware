/*
 * Temporary app-style touch HUD for the clean official + lvgl_ui EOS M test.
 *
 * Four circular buttons on the right side:
 *   Q           - borderless dark button, opens Canon Q
 *   layout-grid - opens the seven-icon overlay quick controls
 *   settings-2  - opens the ML menu (VideoOS lvgl_ui pages when loaded)
 *   5x          - toggles Canon 5x LiveView magnification for focus
 *
 * This is an overlay only: no capture code, no replacement LiveView HUD yet.
 */

#include "dryos.h"
#include "bmp.h"
#include "lens.h"
#include "lvinfo.h"
#include "menu.h"
#include "gui-common.h"
#include "zebra.h"
#include "shoot.h"
#include "consts.h"
#include "config.h"
#include "stock_tune.h"

#ifdef CONFIG_EOSM

#define ST_W 58
#define ST_H 58
#define ST_X 646
#define ST_HIT_PAD 8

/* One evenly spaced rail between the 66 px top strip and Canon's bottom bar
 * at 429 px: 26 px above, 26 px between controls, 27 px below. */
#define ST_RAIL_Y 92
#define ST_RAIL_STEP 84
#define ST_Q_Y ST_RAIL_Y
#define ST_VIDEO_Y (ST_Q_Y + ST_RAIL_STEP)
#define ST_TOUCH_Y (ST_VIDEO_Y + ST_RAIL_STEP)
#define ST_ZOOM_Y (ST_TOUCH_Y + ST_RAIL_STEP)

/* Touch settings popup: a horizontal rail of five large icon targets. */
#define ST_TILE 64
#define ST_TILE_GAP 24
#define ST_TILE_PAD 4
#define ST_ITEM_COUNT 6
#define ST_GRID_COLS 3
#define ST_GRID_ROWS 2
#define ST_POPUP_W (ST_GRID_COLS * ST_TILE + (ST_GRID_COLS - 1) * ST_TILE_GAP)
#define ST_POPUP_H (ST_GRID_ROWS * ST_TILE + (ST_GRID_ROWS - 1) * ST_TILE_GAP)
#define ST_POPUP_X ((720 - ST_POPUP_W) / 2)
#define ST_POPUP_Y ((480 - ST_POPUP_H) / 2)

CONFIG_INT("videoos.tally.enabled", videoos_tally_enabled, 0);
/* Video OS -> My Menu -> Menu beep: sound feedback for accepted touch and
 * menu actions.  The ML beep backend still applies its own recording safety
 * gate, so this only enables feedback while it is safe to beep. */
CONFIG_INT("videoos.menu_beep", videoos_menu_beep, 1);
/* Set by the layout-grid HUD button; lvgl_ui_open() consumes it and shows
 * the LVGL quick-overlay modal instead of opening the normal VideoOS home. */
CONFIG_INT("videoos.quick_modal.request", videoos_quick_modal_request, 0);

static int st_button_drawn;
static int st_popup_open;
static int st_touch_consumed;
static int st_touch_active;
static int st_pending_item = -1;
static int st_hud_q_pending;
static uint32_t st_touch_at_ms;
static int st_tally_drawn;
static int st_popup_drawn;
static unsigned st_popup_mask;
static int st_canon_frozen;

#ifndef UNAVI
#define UNAVI 0
#endif

typedef struct
{
    const char *label;
    const char *menu;
    const char *entry;
} st_overlay_t;

static const st_overlay_t st_items[] =
{
    { "ZEBRA",         "Overlay", "Zebras"       },
    { "FALSE COLOR",   "Overlay", "False color"  },
    { "FOCUS PEAKING", "Overlay", "Focus Peak"   },
    { "VECTORSCOPE",   "Overlay", "Vectorscope"  },
    { "HISTOGRAM",     "Overlay", "Histogram"    },
    { "WAVEFORM",      "Overlay", "Waveform"     },
};

/* Screen is in Movie LiveView with ML graphics enabled (may be recording). */
static int st_screen_live(void)
{
    return lv && is_movie_mode() && !gui_menu_shown() && !UNAVI && get_global_draw();
}

/* Touch HUD controls are shown only while not recording. */
static int st_active(void)
{
    return st_screen_live() && !RECORDING;
}

static int st_in(int px, int py, int x, int y, int w, int h)
{
    return px >= x && px < x + w && py >= y && py < y + h;
}

/* Larger invisible hit area than the 58px visual button. */
static int st_in_button(int px, int py, int y)
{
    return st_in(px, py, ST_X - ST_HIT_PAD, y - ST_HIT_PAD,
                 ST_W + 2 * ST_HIT_PAD, ST_H + 2 * ST_HIT_PAD);
}

/* Integer square root (radius is at most half a small HUD tile). */
static int st_isqrt(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

/* Filled circle via scanlines, symmetric about the half-pixel centre for
 * both even and odd diameters.  The HUD now uses circles for every button. */
static void st_circle_fill(int color, int x, int y, int d)
{
    int d2 = d * d;
    for (int row = 0; row < d; row++)
    {
        int dy = 2 * row + 1 - d;
        int dx = st_isqrt(d2 - dy * dy);
        int left = (d - dx) / 2;
        int right = (d + dx - 1) / 2;
        if (right >= left)
            bmp_fill(color, x + left, y + row, right - left + 1, 1);
    }
}

static void st_draw_q_button(int x, int y)
{
    /* Borderless dark fill with white glyph, same family as the other two. */
    st_circle_fill(COLOR_TRANSPARENT_BLACK, x, y, ST_W);

    uint32_t font = FONT(FONT_LARGE, COLOR_WHITE, COLOR_BLACK);
    int tw = bmp_string_width(font, "Q");
    int th = fontspec_font(font)->height;
    bmp_printf(font, x + (ST_W - tw) / 2, y + (ST_H - th) / 2, "Q");
}

/* Lucide settings-2, scaled to the 58px button. */
static void st_draw_settings2_icon(int x, int y)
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

/* Lucide layout-grid: four rounded outlined cells. */
static void st_draw_layout_grid_icon(int x, int y)
{
    int ox = x + 15;
    int oy = y + 15;
    for (int row = 0; row < 2; row++)
    {
        for (int col = 0; col < 2; col++)
        {
            int bx = ox + col * 15;
            int by = oy + row * 15;
            bmp_draw_rect_chamfer(COLOR_WHITE, bx, by, 12, 12, 3, 1);
        }
    }
}

/* 5x focus zoom: dark button normally, white while 5x magnification is active. */
static void st_draw_zoom_button(int x, int y)
{
    int active = lv && lv_dispsize == 5;
    st_circle_fill(active ? COLOR_WHITE : COLOR_TRANSPARENT_BLACK, x, y, ST_W);

    uint32_t font = active
        ? FONT(FONT_LARGE, COLOR_BLACK, COLOR_WHITE)
        : FONT(FONT_LARGE, COLOR_WHITE, COLOR_BLACK);
    int tw = bmp_string_width(font, "5x");
    int th = fontspec_font(font)->height;
    bmp_printf(font, x + (ST_W - tw) / 2, y + (ST_H - th) / 2, "5x");
}

static void st_draw_buttons(void)
{
    st_draw_q_button(ST_X, ST_Q_Y);

    /* Rail order: Q, layout-grid, VideoOS/settings-2, 5x. */
    st_circle_fill(COLOR_TRANSPARENT_BLACK, ST_X, ST_VIDEO_Y, ST_W);
    st_draw_layout_grid_icon(ST_X, ST_VIDEO_Y);

    st_circle_fill(COLOR_TRANSPARENT_BLACK, ST_X, ST_TOUCH_Y, ST_W);
    st_draw_settings2_icon(ST_X, ST_TOUCH_Y);

    st_draw_zoom_button(ST_X, ST_ZOOM_Y);

    st_button_drawn = 1;
}

static void st_clear_buttons(void)
{
    /* Include the 2px Q outline margin. */
    bmp_fill(COLOR_EMPTY, ST_X - 2, ST_Q_Y - 2, ST_W + 4,
             ST_ZOOM_Y + ST_H - ST_Q_Y + 4);
    st_button_drawn = 0;
}

/* Horizontal quick-settings icons (Lucide geometry, drawn natively). */
static void st_lucide_stroke(int ox, int oy, int x0, int y0, int x1, int y1, int color);
static void st_lucide_poly(int ox, int oy, const int *pts, int n, int closed, int color);

/* Zebra: custom columns-4 frame; its three dividers become 45-degree stripes. */
static void st_icon_zebra(int x, int y, int color)
{
    int ox = x + 16, oy = y + 16;
    static const int frame[] = {
        6, 4, 25, 4, 27, 6, 27, 25, 25, 27, 6, 27, 4, 25, 4, 6
    };
    static const int stripes[] = {
        5, 18, 18, 5,
        5, 27, 27, 5,
        14, 27, 27, 14
    };
    st_lucide_poly(ox, oy, frame, 8, 1, color);
    for (int i = 0; i < 3; i++)
        st_lucide_stroke(ox, oy,
                         stripes[4 * i + 0], stripes[4 * i + 1],
                         stripes[4 * i + 2], stripes[4 * i + 3], color);
}

/* Two-pixel Lucide-style stroke in a 32x32 icon box.  Point coordinates are
 * Lucide's 24x24 viewBox scaled by 31/24 and rounded to pixels. */
static void st_lucide_stroke(int ox, int oy, int x0, int y0, int x1, int y1, int color)
{
    draw_line(ox + x0, oy + y0, ox + x1, oy + y1, color);
    draw_line(ox + x0 + 1, oy + y0 + 1, ox + x1 + 1, oy + y1 + 1, color);
}

static void st_lucide_poly(int ox, int oy, const int *pts, int n, int closed, int color)
{
    int links = closed ? n : n - 1;
    for (int i = 0; i < links; i++)
    {
        int j = (i + 1) % n;
        st_lucide_stroke(ox, oy, pts[2 * i], pts[2 * i + 1],
                         pts[2 * j], pts[2 * j + 1], color);
    }
}

/* False color: custom half-filled person, built on Lucide user-round. */
static void st_icon_falsecolor(int x, int y, int color)
{
    int cx = x + 32;
    int hcy = y + 26, hr = 6;
    int scy = y + 43, sr = 10;

    /* Fill the left half of the head and shoulder dome. */
    for (int dy = -hr; dy <= hr; dy++)
    {
        int dx = st_isqrt(hr * hr - dy * dy);
        if (dx > 0) bmp_fill(color, cx - dx, hcy + dy, dx, 1);
    }
    for (int dy = sr; dy >= 0; dy--)
    {
        int dx = st_isqrt(sr * sr - dy * dy);
        if (dx > 0) bmp_fill(color, cx - dx, scy - dy, dx, 1);
    }

    /* Head outline (the two circles make the 2px stroke). */
    draw_circle(cx, hcy, hr, color);
    draw_circle(cx, hcy, hr - 1, color);

    /* Lucide user-round shoulder arc: a semicircle above the baseline. */
    int prev_l = cx, prev_r = cx - 1, prev_y = scy - sr;
    for (int dy = sr - 1; dy >= 0; dy--)
    {
        int dx = st_isqrt(sr * sr - dy * dy);
        int yy = scy - dy;
        st_lucide_stroke(0, 0, prev_l, prev_y, cx - dx, yy, color);
        st_lucide_stroke(0, 0, prev_r, prev_y, cx + dx - 1, yy, color);
        prev_l = cx - dx;
        prev_r = cx + dx - 1;
        prev_y = yy;
    }
}

/* Focus peaking: Lucide focus (four corner brackets + centre circle). */
static void st_icon_focus(int x, int y, int color)
{
    int ox = x + 16, oy = y + 16;
    static const int tl[] = {4, 9, 4, 4, 9, 4};
    static const int tr[] = {22, 4, 27, 4, 27, 9};
    static const int br[] = {27, 22, 27, 27, 22, 27};
    static const int bl[] = {9, 27, 4, 27, 4, 22};
    st_lucide_poly(ox, oy, tl, 3, 0, color);
    st_lucide_poly(ox, oy, tr, 3, 0, color);
    st_lucide_poly(ox, oy, br, 3, 0, color);
    st_lucide_poly(ox, oy, bl, 3, 0, color);
    draw_circle(ox + 16, oy + 16, 4, color);
    draw_circle(ox + 16, oy + 16, 3, color);
}

/* Vectorscope: Lucide chart-radar. */
static void st_icon_vectorscope(int x, int y, int color)
{
    int ox = x + 16, oy = y + 16;
    static const int poly[] = {21, 23, 25, 13, 16, 5, 4, 12, 9, 26};
    static const int a[] = {3, 12, 16, 16, 23, 27};
    static const int b[] = {8, 27, 16, 16, 28, 12};
    st_lucide_poly(ox, oy, poly, 5, 1, color);
    st_lucide_poly(ox, oy, a, 3, 0, color);
    st_lucide_poly(ox, oy, b, 3, 0, color);
    st_lucide_stroke(ox, oy, 16, 3, 16, 16, color);
}

/* Histogram: Lucide chart-column. */
static void st_icon_histogram(int x, int y, int color)
{
    int ox = x + 16, oy = y + 16;
    static const int axis[] = {4, 4, 4, 26, 6, 27, 27, 27};
    st_lucide_poly(ox, oy, axis, 4, 0, color);
    st_lucide_stroke(ox, oy, 23, 22, 23, 12, color);
    st_lucide_stroke(ox, oy, 17, 22, 17, 6, color);
    st_lucide_stroke(ox, oy, 10, 22, 10, 18, color);
}

/* Waveform: Lucide chart-spline. */
static void st_icon_waveform(int x, int y, int color)
{
    int ox = x + 16, oy = y + 16;
    static const int axis[] = {4, 4, 4, 26, 6, 27, 27, 27};
    static const int curve[] = {
        9, 21, 10, 18, 11, 15, 12, 13, 14, 12, 16, 12, 17, 14,
        18, 15, 19, 16, 22, 14, 24, 12, 25, 9, 26, 6
    };
    st_lucide_poly(ox, oy, axis, 4, 0, color);
    st_lucide_poly(ox, oy, curve, 13, 0, color);
}

/* Six overlay controls: centred 3 columns x 2 rows. */
static int st_popup_y(void)
{
    return ST_POPUP_Y;
}

static unsigned st_popup_current_mask(void)
{
    unsigned mask = 0;
    for (int i = 0; i < ST_ITEM_COUNT && i < (int)COUNT(st_items); i++)
        if (menu_get_value_from_script(st_items[i].menu, st_items[i].entry) > 0)
            mask |= 1u << i;
    return mask;
}

static void st_draw_popup(void)
{
    if (!st_popup_open) return;

    for (int i = 0; i < ST_ITEM_COUNT && i < (int)COUNT(st_items); i++)
    {
        int col = i % ST_GRID_COLS;
        int row = i / ST_GRID_COLS;
        int x = ST_POPUP_X + col * (ST_TILE + ST_TILE_GAP);
        int y = st_popup_y() + row * (ST_TILE + ST_TILE_GAP);
        int on = menu_get_value_from_script(st_items[i].menu, st_items[i].entry) > 0;
        int color;

        if (on)
        {
            /* ON: white filled tile with a black glyph. */
            st_circle_fill(COLOR_WHITE, x, y, ST_TILE);
            color = COLOR_BLACK;
        }
        else
        {
            /* OFF: 50% black tile, white glyph and white 2px border. */
            st_circle_fill(COLOR_WHITE, x, y, ST_TILE);
            st_circle_fill(COLOR_TRANSPARENT_BLACK, x + 2, y + 2, ST_TILE - 4);
            color = COLOR_WHITE;
        }
        switch (i)
        {
            case 0: st_icon_zebra(x, y, color); break;
            case 1: st_icon_falsecolor(x, y, color); break;
            case 2: st_icon_focus(x, y, color); break;
            case 3: st_icon_vectorscope(x, y, color); break;
            case 4: st_icon_histogram(x, y, color); break;
            case 5: st_icon_waveform(x, y, color); break;
        }
    }
}

/* Optional in-core recording tally: 4px red frame on all four sides.  The
 * top line starts below the stock top bar, matching the other cameras. */
#define ST_TALLY_W 720
#define ST_TALLY_H 480
#define ST_TALLY_EDGE 4
#define ST_TALLY_TOP 4
#define ST_TALLY_SIDE 4

static int st_tally_line_y(void)
{
    return get_ml_topbar_pos() + 32;     /* keep the stock top bar visible */
}

static void st_tally_paint(void)
{
    int y = st_tally_line_y();
    int e = ST_TALLY_EDGE;
    int top = ST_TALLY_TOP;
    int side = ST_TALLY_SIDE;
    if (y + top >= ST_TALLY_H - e) return;
    bmp_fill(COLOR_RED, 0, y, ST_TALLY_W, top);
    bmp_fill(COLOR_RED, 0, y + top, side, ST_TALLY_H - y - top - e);
    bmp_fill(COLOR_RED, ST_TALLY_W - side, y + top, side, ST_TALLY_H - y - top - e);
    bmp_fill(COLOR_RED, 0, ST_TALLY_H - e, ST_TALLY_W, e);
    st_tally_drawn = 1;
}

static void st_tally_clear(void)
{
    int y = st_tally_line_y();
    int e = ST_TALLY_EDGE;
    int top = ST_TALLY_TOP;
    int side = ST_TALLY_SIDE;
    if (y + top < ST_TALLY_H - e)
    {
        bmp_fill(COLOR_EMPTY, 0, y, ST_TALLY_W, top);
        bmp_fill(COLOR_EMPTY, 0, y + top, side, ST_TALLY_H - y - top - e);
        bmp_fill(COLOR_EMPTY, ST_TALLY_W - side, y + top, side, ST_TALLY_H - y - top - e);
    }
    bmp_fill(COLOR_EMPTY, 0, ST_TALLY_H - e, ST_TALLY_W, e);
    st_tally_drawn = 0;
}

static void st_clear_ui_state(void)
{
    if (st_button_drawn) st_clear_buttons();
    if (st_popup_open)
    {
        bmp_fill(COLOR_EMPTY, ST_POPUP_X - 6, st_popup_y() - 6,
                 ST_POPUP_W + 12, ST_POPUP_H + 12);
        st_popup_open = 0;
        st_popup_drawn = 0;
        st_popup_mask = 0;
    }
    st_touch_consumed = 0;
    st_touch_active = 0;
    st_pending_item = -1;
}

int stock_tune_redraw(void)
{
    if (!st_screen_live())
    {
        st_clear_ui_state();
        if (st_canon_frozen) { canon_gui_enable_front_buffer(0); st_canon_frozen = 0; }
        if (st_tally_drawn) st_tally_clear();
        st_popup_open = 0;
        return 0;
    }

    /* If an UNTOUCH was consumed by the menu (or otherwise missed), do not
     * leave the HUD touch latch stuck forever.  After half a second with no
     * repeat we re-arm the buttons on the next live-view redraw. */
    if (st_touch_active && (uint32_t)(get_ms_clock() - st_touch_at_ms) > 500)
    {
        st_touch_active = 0;
        st_touch_consumed = 0;
        st_pending_item = -1;
    }

    if (RECORDING)
    {
        /* Tally owns the screen while recording; touch controls hide. */
        st_clear_ui_state();
        if (st_canon_frozen) { canon_gui_enable_front_buffer(0); st_canon_frozen = 0; }
        if (videoos_tally_enabled)
            st_tally_paint();
        else if (st_tally_drawn)
            st_tally_clear();
        return 1;
    }

    if (st_tally_drawn) st_tally_clear();

    /* Do not clear/re-fill the popup every lens tick: that made the five/six
     * icons visibly flicker.  Clear once on open/close, then repaint only
     * when a toggle state changes. */
    if (st_popup_open)
    {
        /* Canon's face tracker lives in the same BMP overlay and would erase
         * our tiles.  EOS M has no separate z layer, so make this modal by
         * freezing Canon's overlay redraw while the grid is open. */
        if (!canon_gui_front_buffer_disabled())
        {
            canon_gui_disable_front_buffer();
            st_canon_frozen = 1;
        }
        unsigned mask = st_popup_current_mask();
        if (!st_popup_drawn)
        {
            bmp_fill(COLOR_EMPTY, ST_POPUP_X - 6, st_popup_y() - 6,
                     ST_POPUP_W + 12, ST_POPUP_H + 12);
            st_popup_drawn = 1;
            st_popup_mask = ~mask;       /* force the first paint */
        }
        if (mask != st_popup_mask)
        {
            /* Clear once before a state-change repaint: an ON tile used to
             * overwrite an OFF tile without clearing and could leave a
             * half-drawn white disc on the first/last column. */
            bmp_fill(COLOR_EMPTY, ST_POPUP_X - 6, st_popup_y() - 6,
                     ST_POPUP_W + 12, ST_POPUP_H + 12);
            st_draw_popup();
            st_popup_mask = mask;
        }
    }
    else if (st_popup_drawn)
    {
        bmp_fill(COLOR_EMPTY, ST_POPUP_X - 6, st_popup_y() - 6,
                 ST_POPUP_W + 12, ST_POPUP_H + 12);
        st_popup_drawn = 0;
        st_popup_mask = 0;
        if (st_canon_frozen)
        {
            canon_gui_enable_front_buffer(0);
            st_canon_frozen = 0;
        }
    }

    st_draw_buttons();
    return 1;
}

/* Return the popup entry under a touch point, or -1.  Anywhere in the row
 * (label or switch) is a hit; the rows are wide touch targets. */
static int st_popup_item_at(int x, int y)
{
    for (int i = 0; i < ST_ITEM_COUNT && i < (int)COUNT(st_items); i++)
    {
        int col = i % ST_GRID_COLS;
        int row = i / ST_GRID_COLS;
        int tx = ST_POPUP_X + col * (ST_TILE + ST_TILE_GAP);
        int ty = st_popup_y() + row * (ST_TILE + ST_TILE_GAP);
        if (st_in(x, y, tx - ST_TILE_PAD, ty - ST_TILE_PAD,
                  ST_TILE + 2 * ST_TILE_PAD, ST_TILE + 2 * ST_TILE_PAD))
            return i;
    }
    return -1;
}

static void st_toggle_popup_item(int i)
{
    if (i < 0 || i >= (int)COUNT(st_items)) return;
    int on = menu_get_value_from_script(st_items[i].menu, st_items[i].entry) > 0;
    menu_set_value_from_script(st_items[i].menu, st_items[i].entry, !on);
    redraw();                 /* clears stale overlay pixels when turning OFF */
    lens_display_set_dirty();
}

/* Toggle Canon's 5x LiveView magnification. set_lv_zoom() refuses while
 * recording and in Canon's movie crop mode; ML crop modes can react to the
 * same zoom change when the user asks for it. */
static void st_toggle_focus_zoom(void)
{
    if (!lv || RECORDING) return;
    int target = (lv_dispsize == 1) ? 5 : 1;
    set_lv_zoom(target);
    lens_display_set_dirty();
}

int stock_tune_handle_event(struct event *event)
{
    /* Half-shutter is the deliberate way back to the HUD: close an open ML
     * menu (the quick landing included), or leave 5x/10x LiveView zoom.
     * In ordinary 1x LiveView it stays untouched so autofocus and Magic
     * Zoom's own half-shutter trigger keep their normal behavior. */
    if (event->param == BGMT_PRESS_HALFSHUTTER)
    {
        if (gui_menu_shown())
        {
            gui_stop_menu();
            return 0;
        }
        if (is_movie_mode() && !RECORDING && lv && lv_dispsize > 1)
        {
            set_lv_zoom(1);
            lens_display_set_dirty();
            return 0;
        }
    }

    if (!st_active())
    {
        st_touch_consumed = 0;
        st_touch_active = 0;
        st_pending_item = -1;
        st_popup_open = 0;
        return 1;
    }

    switch (event->param)
    {
        case BGMT_TOUCH_1_FINGER:
        {
            int x, y;
            if (!gui_touch_get_xy(event, &x, &y))
                return 1;

            /* EOS M repeats touch-one-finger events while the finger is down
             * (touch-to-focus uses the same stream).  Treat all repeats as
             * the same gesture: one press can never toggle a switch twice,
             * and only a fresh touch after release starts a new action. */
            st_touch_at_ms = get_ms_clock();
            if (st_touch_active)
                return st_touch_consumed ? 0 : 1;
            st_touch_active = 1;
            st_touch_consumed = 0;
            st_pending_item = -1;

            if (st_popup_open)
            {
                if (st_in_button(x, y, ST_VIDEO_Y))
                {
                    st_popup_open = 0;
                    st_touch_consumed = 1;
                    lens_display_set_dirty();
                    return 0;
                }
                int item = st_popup_item_at(x, y);
                if (item >= 0)
                {
                    /* Apply on release: a finger still on the glass may be
                     * moving the Canon AF frame; the switch must not flap. */
                    st_pending_item = item;
                    st_touch_consumed = 1;
                    return 0;
                }
                /* Modal: a tap outside the grid dismisses it and is swallowed
                 * before Canon can use it to move the AF point. */
                st_popup_open = 0;
                st_touch_consumed = 1;
                lens_display_set_dirty();
                return 0;
            }

            if (st_in_button(x, y, ST_Q_Y))
            {
                st_popup_open = 0;
                st_touch_consumed = 1;
#ifdef BGMT_Q_SET
                /* Let this fake Q_SET pass through the stock_tune handler so
                 * Canon receives it and opens its own Q screen. */
                st_hud_q_pending = 1;
                fake_simple_button(BGMT_Q_SET);
                fake_simple_button(BGMT_UNPRESS_SET);
#endif
                lens_display_set_dirty();
                return 0;
            }

            /* Row 2 layout-grid opens the real LVGL quick-overlay modal. */
            if (st_in_button(x, y, ST_VIDEO_Y))
            {
                videoos_quick_modal_request = 1;
                st_touch_consumed = 1;
                gui_open_menu();
                lens_display_set_dirty();
                return 0;
            }

            /* Row 3 settings-2 opens the VideoOS/ML settings menu. */
            if (st_in_button(x, y, ST_TOUCH_Y))
            {
                st_popup_open = 0;
                st_touch_consumed = 1;
                gui_open_menu();
                lens_display_set_dirty();
                return 0;
            }

            /* Row 4: 5x toggles focus magnification on/off. */
            if (st_in_button(x, y, ST_ZOOM_Y))
            {
                st_popup_open = 0;
                st_touch_consumed = 1;
                st_toggle_focus_zoom();
                return 0;
            }
            return 1;
        }

        case BGMT_UNTOUCH_1_FINGER:
            if (st_touch_consumed)
            {
                if (st_pending_item >= 0)
                {
                    int item = st_pending_item;
                    st_pending_item = -1;
                    st_toggle_popup_item(item);
                }
                st_touch_consumed = 0;
                st_touch_active = 0;
                return 0;
            }
            st_touch_active = 0;
            return 1;

        /* EOS M combines Q and SET.  A long press is first detected by
         * menu.c's qset_longpress, which emits a fake BGMT_Q_SET event.  It
         * reaches us before Canon's Q menu: redirect that long press to the
         * LVGL quick landing.  A fake Q_SET generated by the HUD Q button is
         * passed through instead, so Canon opens its own Q screen. */
        case BGMT_Q_SET:
            if (IS_FAKE(event))
            {
                if (st_hud_q_pending)
                {
                    st_hud_q_pending = 0;
                    return 1;
                }
                st_clear_ui_state();
                videoos_quick_modal_request = 1;
                gui_open_menu();
                lens_display_set_dirty();
                return 0;
            }
            return 1;

        default:
            return 1;
    }
}

#else

int stock_tune_redraw(void) { return 0; }
int stock_tune_handle_event(struct event *event) { (void)event; return 1; }

#endif
