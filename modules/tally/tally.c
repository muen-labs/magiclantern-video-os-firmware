/*
 * Video OS optional on-screen recording tally — GPL-2.0.
 *
 * Lightweight VSYNC overlay: only left/right/bottom edges.  The native HUD
 * paints the top edge in its own redraw so the two owners never race over
 * the top bar.  No allocation, no LVGL and no recording-format changes.
 */

#include <module.h>
#include <dryos.h>
#include <bmp.h>
#include <menu.h>
#include <config.h>
#include <zebra.h>
#include <shoot.h>
#include <lvinfo.h>
#include <propvalues.h>

#include "videoos_tally.h"

static CONFIG_INT(VIDEOOS_TALLY_ENABLED_KEY, tally_enabled, 0);

/* Remember what was last painted so a stop/menu/unload transition can erase
 * only our three edges.  All accesses happen from the module CBR/context. */
static int tally_was_drawn;
static int tally_last_top;

static int tally_should_show(void)
{
    return tally_enabled && is_movie_mode() && lv && RECORDING &&
           !gui_menu_shown() && zebra_should_run();
}

static void tally_draw_edges(int top)
{
    const int e = VIDEOOS_TALLY_EDGE;
    const int w = VIDEOOS_TALLY_WIDTH;
    const int h = VIDEOOS_TALLY_HEIGHT;
    const int side_y = top + e;     /* top edge belongs to the native HUD */
    const int side_h = h - side_y;

    if (side_h <= 0) return;
    bmp_fill(COLOR_RED, 0, side_y, e, side_h);
    bmp_fill(COLOR_RED, w - e, side_y, e, side_h);
    bmp_fill(COLOR_RED, 0, h - e, w, e);
}

static void tally_clear_edges(void)
{
    if (!tally_was_drawn) return;

    const int e = VIDEOOS_TALLY_EDGE;
    const int w = VIDEOOS_TALLY_WIDTH;
    const int h = VIDEOOS_TALLY_HEIGHT;
    const int side_y = tally_last_top + e;
    const int side_h = h - side_y;

    BMP_LOCK(
        if (side_h > 0)
        {
            bmp_fill(COLOR_EMPTY, 0, side_y, e, side_h);
            bmp_fill(COLOR_EMPTY, w - e, side_y, e, side_h);
        }
        bmp_fill(COLOR_EMPTY, 0, h - e, w, e);
    )
    tally_was_drawn = 0;
}

static unsigned int tally_vsync_cbr(unsigned int unused)
{
    (void)unused;
    if (!tally_should_show())
    {
        tally_clear_edges();
        return 0;
    }

    int top = get_ml_topbar_pos();
    if (tally_was_drawn && top != tally_last_top)
        tally_clear_edges();

    BMP_LOCK(
        tally_draw_edges(top);
    )
    tally_was_drawn = 1;
    tally_last_top = top;
    return 0;
}

static unsigned int tally_deinit(void)
{
    tally_clear_edges();
    return 0;
}

MODULE_INFO_START()
    MODULE_DEINIT(tally_deinit)
MODULE_INFO_END()

MODULE_CBRS_START()
    MODULE_CBR(CBR_VSYNC, tally_vsync_cbr, 0)
MODULE_CBRS_END()

MODULE_CONFIGS_START()
    MODULE_CONFIG(tally_enabled)
MODULE_CONFIGS_END()
