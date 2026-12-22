#ifndef _host_stub_property_h_
#define _host_stub_property_h_

#include <stddef.h>

#define PROP_VIDEO_MODE 0x80000039
#define PROP_AUTO_ISO_RANGE 0x8000003b
extern int video_mode_fps;

int prop_request_change_wait(unsigned property, const void *addr, size_t len, int timeout);

#endif
