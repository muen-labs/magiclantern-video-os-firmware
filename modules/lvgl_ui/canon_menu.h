/*
 * Canon-style video-only settings menu (LVGL first camera preview).
 *
 * The layout and mock values come from the VIDEO MENU React prototype.
 * This is a presentation/interaction test surface; it does not yet read
 * or write the camera's real ML settings.
 */
#ifndef _canon_menu_h_
#define _canon_menu_h_

#include "lvgl.h"
#include <menu.h>

/* Video OS-only Theme choice (0 Orange, 1 Dark Red, 2 Dark Blue,
 * 3 Dark Green).  Persisted in lvgl_ui.cfg; ML menus ignore it. */
extern int videoos_menu_theme;
extern int videoos_menu_language;

void canon_menu_build(lv_obj_t *screen);
int canon_menu_is_active(const struct menu_view_state *state);
void canon_menu_enter_home(void);
void canon_menu_set_visible(int visible);
void canon_menu_close(void);
void canon_menu_show_ml_settings(void);
void canon_menu_show_quick_modal(void);
int  canon_menu_quick_modal_active(void);
int  canon_menu_quick_modal_touch(int x, int y);
void canon_menu_quick_modal_touch_up(void);
void canon_menu_touch_feedback(void);
/* Touch navigation for the Canon-style Video OS menu: tabs, page numbers,
 * setting rows, pills/options and actions.  Returns 1 when consumed. */
int canon_menu_touch(int x, int y);
void canon_menu_redraw(const struct menu_view_state *state);
int canon_menu_key(enum menu_renderer_key key);

/* The gray raster readout shown next to Aspect ratio (e.g. "1824 × 1216"). */
const char *canon_menu_resolution_readout(void);
const char *canon_menu_language_readout(void);

#endif
