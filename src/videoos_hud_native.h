#ifndef _videoos_hud_native_h_
#define _videoos_hud_native_h_

/* Native top LiveView header (70D, 6D).  Returns true when it replaced the bar. */
int videoos_hud_native_redraw(int top, int bottom);

/* True while the native header owns LiveView.  The stock lvinfo audio meter
 * task must not draw its coloured layer at the same time. */
int videoos_hud_native_is_active(void);

/* Published by mlv_lite: speed in hundredths of a MB/s and the ML colour
 * code to draw it with (green/amber/red/yellow/blue status colours). */
void videoos_hud_native_write_speed_update(int speed_x100, int color);

/* Called from audio_common_task at the stock 50 ms meter cadence. */
void videoos_hud_native_audio_tick(void);

/* 700D-only event feed: SET opens the quick landing in Movie LiveView. */
int videoos_hud_native_handle_event(struct event *event);

#endif
