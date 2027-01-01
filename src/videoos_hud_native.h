#ifndef _videoos_hud_native_h_
#define _videoos_hud_native_h_

/* Native top LiveView header (70D, 6D).  Returns true when it replaced the bar. */
int videoos_hud_native_redraw(int top, int bottom);

/* Published by mlv_lite: speed in hundredths of a MB/s and the ML colour
 * code to draw it with (green/amber/red/yellow/blue status colours). */
void videoos_hud_native_write_speed_update(int speed_x100, int color);

/* Called from audio_common_task at the stock 50 ms meter cadence. */
void videoos_hud_native_audio_tick(void);

#endif
