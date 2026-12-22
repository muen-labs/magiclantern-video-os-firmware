#ifndef _host_stub_lens_h_
#define _host_stub_lens_h_

#include <stdint.h>

struct lens_info
{
    unsigned iso_equiv_raw;
    unsigned raw_aperture;
    unsigned raw_shutter;
    unsigned raw_iso;
    unsigned raw_aperture_min;
    unsigned raw_aperture_max;
    unsigned lens_exists;
};

extern struct lens_info lens_info;
extern const uint16_t values_iso[9];
extern const uint8_t codes_iso[9];
extern const uint16_t values_shutter[128];

int get_htp(void);
int raw2iso(int raw_iso);
int raw2index_iso(int raw_iso);
int is_native_iso(int iso);
int is_round_iso(int iso);
int lens_set_rawaperture(int aperture);
int lens_set_rawiso(int iso);
int lens_set_rawshutter(int shutter);
const char *lens_format_aperture(int raw);

#define MIN_ISO (get_htp() ? 80 : 72)
#define MAX_ISO 128
#define MAX_ANALOG_ISO 112

#endif
