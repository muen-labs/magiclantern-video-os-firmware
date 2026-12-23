/*
 * Temporary app-style touch HUD for the clean official + lvgl_ui EOS M test.
 *
 * Three rounded-square buttons on the right side:
 *   Q           - borderless dark button, opens Canon Q
 *   settings-2  - opens the ML menu (VideoOS lvgl_ui pages when loaded)
 *   layout-grid - opens the six-icon overlay quick controls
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
#include "consts.h"
#include "config.h"
#include "stock_tune.h"

#ifdef CONFIG_EOSM

#define ST_W 58
#define ST_H 58
#define ST_R 12
#define ST_Q_R 8  /* shadcn default --radius: 0.5rem, outer radius = 8+2px outline */
#define ST_X 646
#define ST_HIT_PAD 8

#define ST_Q_Y 116
#define ST_VIDEO_Y 202
#define ST_TOUCH_Y 288

/* Touch settings popup: a horizontal rail of five large icon targets. */
#define ST_TILE 64
#define ST_TILE_GAP 12
#define ST_TILE_PAD 4
#define ST_ITEM_COUNT 6
#define ST_POPUP_W (ST_ITEM_COUNT * ST_TILE + (ST_ITEM_COUNT - 1) * ST_TILE_GAP)
#define ST_POPUP_X ((720 - ST_POPUP_W) / 2)
#define ST_POPUP_Y 196
#define ST_POPUP_H ST_TILE

CONFIG_INT("videoos.tally.enabled", videoos_tally_enabled, 0);

static int st_button_drawn;
static int st_popup_open;
static int st_touch_consumed;
static int st_touch_active;
static int st_pending_item = -1;
static uint32_t st_touch_at_ms;
static int st_tally_drawn;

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

/* Rounded square fill with true circular quarter-round corners. */
static void st_round_fill(int color, int x, int y, int w, int h, int r)
{
    /* True quarter-circle corners.  The previous row-inset version drew a
     * 45-degree chamfer, which looked octagonal rather than rounded. */
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r < 1) { bmp_fill(color, x, y, w, h); return; }

    bmp_fill(color, x + r, y, w - 2 * r, h);
    bmp_fill(color, x, y + r, w, h - 2 * r);
    fill_circle(x + r,         y + r,         r, color);
    fill_circle(x + w - r - 1, y + r,         r, color);
    fill_circle(x + r,         y + h - r - 1, r, color);
    fill_circle(x + w - r - 1, y + h - r - 1, r, color);
}

static void st_draw_q_button(int x, int y)
{
    /* Borderless dark fill with white glyph, same family as the other two. */
    st_round_fill(COLOR_BLACK, x, y, ST_W, ST_H, ST_Q_R);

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
    int ox = x + 14;
    int oy = y + 14;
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

static void st_draw_buttons(void)
{
    st_draw_q_button(ST_X, ST_Q_Y);

    /* Requested order: row 2 = layout-grid, row 3 = VideoOS/settings-2. */
    st_round_fill(COLOR_BLACK, ST_X, ST_VIDEO_Y, ST_W, ST_H, ST_R);
    st_draw_layout_grid_icon(ST_X, ST_VIDEO_Y);

    st_round_fill(COLOR_BLACK, ST_X, ST_TOUCH_Y, ST_W, ST_H, ST_R);
    st_draw_settings2_icon(ST_X, ST_TOUCH_Y);

    st_button_drawn = 1;
}

static void st_clear_buttons(void)
{
    /* Include the 2px Q outline margin. */
    bmp_fill(COLOR_EMPTY, ST_X - 2, ST_Q_Y - 2, ST_W + 4,
             ST_TOUCH_Y + ST_H - ST_Q_Y + 4);
    st_button_drawn = 0;
}

/* Horizontal quick-settings rail icons (Lucide-inspired, drawn natively). */
static void st_icon_zebra(int x, int y, int color)
{
    int bx = x + 16, by = y + 16, sz = 32;
    bmp_draw_rect(color, bx, by, sz, sz);
    for (int d = -24; d < 32; d += 8)
    {
        for (int yy = 2; yy < sz - 2; yy++)
        {
            int xx = yy + d;
            if (xx >= 2 && xx < sz - 2)
                bmp_fill(color, bx + xx, by + yy, 2, 1);
        }
    }
}

static void st_icon_falsecolor(int x, int y, int color)
{
    int cx = x + 32, cy = y + 32;
    draw_circle(cx, cy, 15, color);
    draw_circle(cx, cy, 14, color);
    fill_circle(cx - 6, cy - 5, 3, color);
    fill_circle(cx + 4, cy - 8, 3, color);
    fill_circle(cx + 7, cy + 2, 3, color);
    fill_circle(cx - 3, cy + 7, 3, color);
}

static void st_icon_focus(int x, int y, int color)
{
    int l = x + 16, t = y + 16, r = x + 47, b = y + 47;
    int len = 9;
    draw_line(l, t, l + len, t, color); draw_line(l, t, l, t + len, color);
    draw_line(r, t, r - len, t, color); draw_line(r, t, r, t + len, color);
    draw_line(l, b, l + len, b, color); draw_line(l, b, l, b - len, color);
    draw_line(r, b, r - len, b, color); draw_line(r, b, r, b - len, color);
    fill_circle(x + 32, y + 32, 3, color);
}

static void st_icon_vectorscope(int x, int y, int color)
{
    int cx = x + 32, cy = y + 32;
    draw_circle(cx, cy, 15, color);
    draw_circle(cx, cy, 14, color);
    draw_line(cx - 10, cy, cx + 10, cy, color);
    draw_line(cx, cy - 10, cx, cy + 10, color);
    fill_circle(cx + 8, cy - 8, 3, color);
}

static void st_icon_histogram(int x, int y, int color)
{
    static const int heights[5] = {10, 18, 28, 16, 22};
    int base = y + 47;
    draw_line(x + 13, base, x + 51, base, color);
    for (int i = 0; i < 5; i++)
        bmp_fill(color, x + 16 + i * 7, base - heights[i], 5, heights[i]);
}

static void st_icon_waveform(int x, int y, int color)
{
    static const int heights[7] = {8, 16, 26, 34, 22, 14, 8};
    int cy = y + 32;
    for (int i = 0; i < 7; i++)
        bmp_fill(color, x + 16 + i * 5, cy - heights[i] / 2, 3, heights[i]);
}

static void st_draw_popup(void)
{
    if (!st_popup_open) return;

    for (int i = 0; i < ST_ITEM_COUNT && i < (int)COUNT(st_items); i++)
    {
        int x = ST_POPUP_X + i * (ST_TILE + ST_TILE_GAP);
        int y = ST_POPUP_Y;
        int on = menu_get_value_from_script(st_items[i].menu, st_items[i].entry) > 0;
        int color = on ? COLOR_GREEN1 : COLOR_WHITE;

        st_round_fill(COLOR_BLACK, x, y, ST_TILE, ST_TILE, ST_R);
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

/* Optional in-core recording tally: 4px red frame around LiveView. */
#define ST_TALLY_W 720
#define ST_TALLY_H 480
#define ST_TALLY_EDGE 4

static int st_tally_line_y(void)
{
    return get_ml_topbar_pos() + 32;     /* keep the stock top bar visible */
}

static void st_tally_paint(void)
{
    int y = st_tally_line_y();
    int e = ST_TALLY_EDGE;
    if (y + e >= ST_TALLY_H - e) return;
    bmp_fill(COLOR_RED, 0, y, ST_TALLY_W, e);
    bmp_fill(COLOR_RED, 0, y + e, e, ST_TALLY_H - y - e);
    bmp_fill(COLOR_RED, ST_TALLY_W - e, y + e, e, ST_TALLY_H - y - e);
    bmp_fill(COLOR_RED, 0, ST_TALLY_H - e, ST_TALLY_W, e);
    st_tally_drawn = 1;
}

static void st_tally_clear(void)
{
    int y = st_tally_line_y();
    int e = ST_TALLY_EDGE;
    if (y + e < ST_TALLY_H - e)
    {
        bmp_fill(COLOR_EMPTY, 0, y, ST_TALLY_W, e);
        bmp_fill(COLOR_EMPTY, 0, y + e, e, ST_TALLY_H - y - e);
        bmp_fill(COLOR_EMPTY, ST_TALLY_W - e, y + e, e, ST_TALLY_H - y - e);
    }
    bmp_fill(COLOR_EMPTY, 0, ST_TALLY_H - e, ST_TALLY_W, e);
    st_tally_drawn = 0;
}

static void st_clear_ui_state(void)
{
    if (st_button_drawn) st_clear_buttons();
    if (st_popup_open)
    {
        bmp_fill(COLOR_EMPTY, ST_POPUP_X - 6, ST_POPUP_Y - 6,
                 ST_POPUP_W + 12, ST_POPUP_H + 12);
        st_popup_open = 0;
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
        if (videoos_tally_enabled)
            st_tally_paint();
        else if (st_tally_drawn)
            st_tally_clear();
        return 1;
    }

    if (st_tally_drawn) st_tally_clear();

    /* Clear the quick rail every active tick; when closed it leaves no ghosts. */
    bmp_fill(COLOR_EMPTY, ST_POPUP_X - 6, ST_POPUP_Y - 6,
             ST_POPUP_W + 12, ST_POPUP_H + 12);

    st_draw_buttons();
    st_draw_popup();
    return 1;
}

/* Return the popup entry under a touch point, or -1.  Anywhere in the row
 * (label or switch) is a hit; the rows are wide touch targets. */
static int st_popup_item_at(int x, int y)
{
    for (int i = 0; i < ST_ITEM_COUNT && i < (int)COUNT(st_items); i++)
    {
        int tx = ST_POPUP_X + i * (ST_TILE + ST_TILE_GAP);
        if (st_in(x, y, tx - ST_TILE_PAD, ST_POPUP_Y - ST_TILE_PAD,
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

int stock_tune_handle_event(struct event *event)
{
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
            }

            if (st_in_button(x, y, ST_Q_Y))
            {
                st_popup_open = 0;
                st_touch_consumed = 1;
#ifdef BGMT_Q_SET
                fake_simple_button(BGMT_Q_SET);
                fake_simple_button(BGMT_UNPRESS_SET);
#endif
                lens_display_set_dirty();
                return 0;
            }

            /* Row 2 layout-grid brings back the six-icon overlay controls. */
            if (st_in_button(x, y, ST_VIDEO_Y))
            {
                st_popup_open = 1;
                st_touch_consumed = 1;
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

        default:
            return 1;
    }
}

#else

int stock_tune_redraw(void) { return 0; }
int stock_tune_handle_event(struct event *event) { (void)event; return 1; }

#endif
