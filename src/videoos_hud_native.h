#ifndef _videoos_hud_native_h_
#define _videoos_hud_native_h_

/* Native top LiveView header (70D, 6D).  Returns true when it replaced the bar. */
int videoos_hud_native_redraw(int top, int bottom);

/* True while the native header owns LiveView.  The stock lvinfo audio meter
 * task must not draw its coloured layer at the same time. */
int videoos_hud_native_is_active(void);

/* Published by mlv_lite from its real write-speed estimate.  Units are
 * hundredths of a MB/s, matching raw.write.speed. */
void videoos_hud_native_write_speed_update(int speed_x100, int fits);

/* Called from audio_common_task at the stock 50 ms meter cadence. */
void videoos_hud_native_audio_tick(void);

/* 700D-only feed point: rail redraw after the stock bottom bar and touch
 * interception before ML's normal touch-to-Q fallback. */
void videoos_hud_native_redraw_rail(void);
int videoos_hud_native_handle_event(struct event *event);

#endif
