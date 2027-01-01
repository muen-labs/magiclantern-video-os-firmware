#include "dryos.h"
#include "menu.h"
#include "bmp.h"
#include "math.h"
#include "config.h"
#include "raw.h"
#define _beep_c_
#include "property.h"
#include "cache_hacks.h"

extern int gui_state;
extern int file_number;

int beep_playing = 0;
#define BEEP_PLAYING_LOAD()     (*(volatile int *)&beep_playing)
#define BEEP_PLAYING_STORE(val) (*(volatile int *)&beep_playing = (val))

#ifdef CONFIG_BEEP
static volatile int beep_shutdown_flag = 0;
extern void ml_shutdown_log(const char *msg);
extern int is_camera(const char *model, const char *version);

/* ASIF interface (private) */
extern void StartASIFDMADAC(void* buf1, int N1, int buf2, int N2, void (*continue_cbr)(void*), void* cbr_arg_maybe);
extern void StopASIFDMADAC(void (*stop_cbr)(void*), int cbr_arg_maybe);
extern void SetSamplingRate(int sample_rate, int unknown);
extern void PowerAudioOutput();
extern void SetAudioVolumeOut(int volume);

#define BEEP_LONG -1
#define BEEP_SHORT 0
#define BEEP_WAV -2
#define BEEP_CUSTOM_LEN_FREQ -3

// positive values: X beeps
static int beep_type = 0;
static int record_flag = 0;
static char* record_filename = 0;

static int beep_custom_duration;
static int beep_custom_frequency;

static int audio_recording = 0;
static int audio_recording_start_time = 0;

CONFIG_INT("beep.enabled", beep_enabled, 1);
/* ML normally refuses to beep in movie-mode LiveView while sound recording is
 * on, because pushing a tone through the audio path disturbs Canon's audio
 * and only cameras with ML audio controls can restore it afterwards.  The
 * EOS M has no audio controls, so movie-mode beeps stay an explicit opt-in. */
static CONFIG_INT("beep.movie", beep_in_movie_mode, 0);
static CONFIG_INT("beep.volume", beep_volume, 3);
static CONFIG_INT("beep.freq.idx", beep_freq_idx, 11); // 1 KHz
static CONFIG_INT("beep.wavetype", beep_wavetype, 0); // square, sine, white noise

static int beep_freq_values[] = {55, 110, 220, 262, 294, 330, 349, 392, 440, 494, 880, 1000, 1760, 2000, 3520, 5000, 12000};

static void generate_beep_tone(int16_t* buf, int N, int freq, int wavetype);

static int is_safe_to_beep()
{
    if (beep_shutdown_flag)
        return 0;
    /* Never drive ASIF from the UI while a recording is in progress.  The
     * stop callback can time out and assert in ASIF.c (the 70D saw ERR 70),
     * and sound_recording_enabled() is not a reliable guard for RAW movie
     * mode (it reports "no sound option" for raw video). */
    if (RECORDING)
        return 0;

    if (audio_recording)
    {
        /* do not beep while recording WAV */
        return 0;
    }
    
    if (RECORDING && sound_recording_enabled())
    {
        /* do not beep while recording any kind of video with sound */
        return 0;
    }
    
    #ifndef CONFIG_AUDIO_CONTROLS
    if (lv && is_movie_mode() &&
        (sound_recording_enabled() || raw_lv_is_enabled()) &&
        !beep_in_movie_mode)
    {
        /* do not beep in movie mode LiveView => breaks Canon audio */
        /* cameras with ML audio controls should be able to restore audio functionality */
        return 0;
    }
    #endif
    
    /* no restrictions */
    return 1;
}

/*
 * Native Canon touchscreen sound-effect engine (./SoundDevice/TouchSound.c,
 * AudioSEPlay / AudioSEStop).  Plays Canon's pre-baked ROM RIFF WAV UI tap
 * click asynchronously through Canon's dedicated TouchSound state machine,
 * which owns SoundDev locking, checks ACTRL/ASIF busy state before touching
 * the codec, and uses zero ML heap or DMA buffers.
 *
 * Verified ROM entry points & prologues:
 *   - EOS M 2.0.2: AudioSEPlay 0xFF339DF4, AudioSEStop 0xFF339DC4.
 *                  Stock PlayClickSound (0xFF133CF8) calls AudioSEPlay(0),
 *                  selecting the SE[0] UI click WAV (vol 7).
 *   - EOS 70D 1.1.2: AudioSEPlay 0xFF33E7C0 (SE[0] 48 kHz tap vol 7),
 *                    AudioSEStop 0xFF33E790
 */
static int (*canon_audio_se_play)(int, void *, void *) = NULL;
static int canon_se_mode = 0; /* 0 unchecked, -1 unavailable, 1 EOSM, 2 70D */

static int canon_touch_se_available(void)
{
    if (canon_se_mode != 0)
        return canon_se_mode > 0;

    uint32_t play_addr = 0;
    uint32_t stop_addr = 0;
    int mode = -1;
    if (is_camera("EOSM", "2.0.2"))
    {
        play_addr = 0xFF339DF4;
        stop_addr = 0xFF339DC4;
        mode = 1;
    }
    else if (is_camera("70D", "1.1.2"))
    {
        play_addr = 0xFF33E7C0;
        stop_addr = 0xFF33E790;
        mode = 2;
    }

    if (mode > 0 &&
        MEM(play_addr) == 0xE92D47FF && MEM(play_addr + 4) == 0xE1A05000 &&
        MEM(stop_addr) == 0xE92D4070 && MEM(stop_addr + 4) == 0xE1A04000)
    {
        canon_audio_se_play = (int (*)(int, void *, void *))play_addr;
        canon_se_mode = mode;
        return 1;
    }

    canon_se_mode = -1;
    return 0;
}

static int canon_play_touch_se(void)
{
    if (beep_shutdown_flag || RECORDING || audio_recording)
        return 0;
    if (!canon_touch_se_available())
        return 0;
    /* Canon's stock PlayClickSound (0xFF133CF8 on EOS M 2.0.2) calls
     * AudioSEPlay(0, 0, 0): SE[0] is the normal UI click WAV (1,018 B,
     * 22.05 kHz mono, volume 7).  Use exactly that sound. */
    int se_id = 0;
    /* AudioSEPlay returns 0 when the event was queued; non-zero means the
     * TouchSound state machine declined it (busy / not ready). */
    return canon_audio_se_play(se_id, 0, 0) == 0;
}

#ifndef CONFIG_BEEP_SOUNDDEV
static void asif_stopped_cbr()
{
    beep_playing = 0;
    audio_configure(1);
}
#endif
#ifdef CONFIG_BEEP_SOUNDDEV
/*
 * EOS M: ML's direct ASIF DAC calls hang this camera (which is why upstream
 * leaves CONFIG_BEEP off): stopping from the DMA callback deadlocks, and even
 * a deferred stop leaves the audio/ASIF state in a mess Canon cannot shut
 * down (camera hangs on "Sensor cleaning..." at power off).
 *
 * Route beeps through Canon's SoundDev driver instead.  The driver owns the
 * audio IC, its power and the ASIF state machine, so the camera is left in a
 * state it can power off cleanly.  Sequence taken from the EOS M 2.0.2 ROM
 * (stock sound-effect player and Canon's movie player use the same calls):
 *   SoundDevLock(500) -> SetSpeaker -> SamplingParamOut -> SetVolumeOut ->
 *   ActiveOut -> AddBufferOut(buf, len) -> StartOut(cbr, arg) ->
 *   (buffer-complete callback) -> StopOut(cbr, arg) -> StandbyOut -> UnLock
 */
#define BEEP_SND_LOCK         0xFF10D108
#define BEEP_SND_UNLOCK       0xFF10D12C
#define BEEP_SND_SET_SPEAKER  0xFF10D6F0
#define BEEP_SND_SAMPLING_OUT 0xFF10D4A8
#define BEEP_SND_SET_VOLUME   0xFF10D51C
#define BEEP_SND_ACTIVE_OUT   0xFF10D174
#define BEEP_SND_ADD_BUFFER   0xFF10D434
#define BEEP_SND_START_OUT    0xFF10D204
#define BEEP_SND_STOP_OUT     0xFF10D264
#define BEEP_SND_STANDBY_OUT  0xFF10D3E0

static int (*beep_snd_lock)(int) = (int (*)(int)) BEEP_SND_LOCK;
static void (*beep_snd_unlock)(void) = (void (*)(void)) BEEP_SND_UNLOCK;
static void (*beep_snd_set_speaker)(void) = (void (*)(void)) BEEP_SND_SET_SPEAKER;
static void (*beep_snd_sampling_out)(int, int, int) = (void (*)(int, int, int)) BEEP_SND_SAMPLING_OUT;
static void (*beep_snd_set_volume_out)(int) = (void (*)(int)) BEEP_SND_SET_VOLUME;
static void (*beep_snd_active_out)(void) = (void (*)(void)) BEEP_SND_ACTIVE_OUT;
static void (*beep_snd_add_buffer)(void *, int) = (void (*)(void *, int)) BEEP_SND_ADD_BUFFER;
static void (*beep_snd_start_out)(void (*)(int, int, int), int) = (void (*)(void (*)(int, int, int), int)) BEEP_SND_START_OUT;
static void (*beep_snd_stop_out)(void (*)(int, int, int), int) = (void (*)(void (*)(int, int, int), int)) BEEP_SND_STOP_OUT;
static void (*beep_snd_standby_out)(void) = (void (*)(void)) BEEP_SND_STANDBY_OUT;

static volatile int beep_snd_done = 0;
static volatile int beep_snd_stop_req = 0;
static int beep_snd_checked = 0;
static struct semaphore *beep_snd_stop_sem = NULL;

static int beep_snd_check(void)
{
    if (beep_snd_checked)
        return beep_snd_checked > 0;
    if (!is_camera("EOSM", "2.0.2") || !beep_snd_stop_sem)
    {
        beep_snd_checked = -1;
        return 0;
    }
    static const struct { uint32_t addr, instr; } fp[] = {
        { BEEP_SND_LOCK,         0xE92D4010 },
        { BEEP_SND_UNLOCK,       0xE92D4010 },
        { BEEP_SND_SET_SPEAKER,  0xE92D4008 },
        { BEEP_SND_SAMPLING_OUT, 0xE52DE004 },
        { BEEP_SND_SET_VOLUME,   0xE92D401C },
        { BEEP_SND_ACTIVE_OUT,   0xE92D4010 },
        { BEEP_SND_ADD_BUFFER,   0xE92D4070 },
        { BEEP_SND_START_OUT,    0xE92D4070 },
        { BEEP_SND_STOP_OUT,     0xE92D4070 },
        { BEEP_SND_STANDBY_OUT,  0xE92D4010 },
    };
    for (int i = 0; i < COUNT(fp); i++)
    {
        if (MEM(fp[i].addr) != fp[i].instr)
        {
            beep_snd_checked = -1;
            return 0;
        }
    }
    beep_snd_checked = 1;
    return 1;
}

static void beep_snd_buffer_cbr(int arg1, int arg2, int arg3)
{
    beep_snd_done = 1;
}

static void beep_snd_stop_cbr(int arg1, int arg2, int arg3)
{
    if (beep_snd_stop_sem)
        give_semaphore(beep_snd_stop_sem);
}

/* Legacy name used by audio_stop_playback(): request an early stop. */
static void asif_stop_cbr()
{
    beep_snd_stop_req = 1;
}

static int play_sounddev_tone(const int16_t *samples, int N, int sample_rate)
{
    if (!samples || N <= 0 || sample_rate <= 0 || beep_shutdown_flag)
        return 0;
    if (!beep_snd_check())
        return 0;

    /* Keep DMA transfer lengths a 32-byte multiple on ARMv5/Digic 5. */
    uint32_t bytes = ((uint32_t)N * 2) & ~31u;
    if (bytes == 0)
        return 0;

    void *raw = fio_malloc(bytes + 64);
    if (!raw) return 0;
    uint8_t *buf = UNCACHEABLE((uint8_t *)(((uintptr_t)raw + 31) & ~31));
    memcpy(buf, samples, bytes);

    /* Short lock timeout (50 ms): if Canon movie audio or mlv_play holds
     * SoundDev, skip the beep cleanly rather than stalling beep_task. */
    if (beep_snd_lock(50) != 0)
    {
        DryosDebugMsg(0, 15, "beep: sounddev lock busy");
        if (raw) fio_free(raw);
        return 0;
    }

    beep_snd_done = 0;
    beep_snd_stop_req = 0;

    beep_snd_set_speaker();
    beep_snd_sampling_out(sample_rate, 16, 1);
    beep_snd_set_volume_out(COERCE(beep_volume, 0, 10));
    beep_snd_active_out();
    beep_snd_add_buffer(buf, (int)bytes);
    beep_snd_start_out(beep_snd_buffer_cbr, 0);

    /* Wait for the tone to finish, an early stop request, shutdown, or timeout. */
    uint32_t t0 = get_ms_clock();
    uint32_t wait_ms = (bytes / 2) * 1000 / (uint32_t)sample_rate + 300;
    while (!beep_snd_done && !beep_snd_stop_req && !beep_shutdown_flag &&
           (uint32_t)(get_ms_clock() - t0) < wait_ms)
        msleep(5);
    if (!beep_snd_done && !beep_snd_stop_req && !beep_shutdown_flag)
        DryosDebugMsg(0, 15, "beep: sounddev completion timeout");

    /* Wait for StopOut completion before StandbyOut / UnLock / freeing raw
     * (matches mlpa_stop() in mlv_play) so rapid menu taps never re-enter
     * SoundDev or free a buffer while DMA is still stopping. */
    while (!take_semaphore(beep_snd_stop_sem, 1)) {}
    beep_snd_stop_out(beep_snd_stop_cbr, 0);
    int stop_err = take_semaphore(beep_snd_stop_sem, 500);
    beep_snd_standby_out();
    beep_snd_unlock();

    beep_snd_stop_req = 0;
    if (raw && stop_err == 0)
        fio_free(raw);
    return 1;
}
#else
static void asif_stop_cbr()
{
    StopASIFDMADAC(asif_stopped_cbr, 0);
    audio_configure(1);
}
#endif

static void beep_wait_done(int sleep_ms)
{
    if (sleep_ms <= 0) sleep_ms = 10;
    int waited = 0;
    while (BEEP_PLAYING_LOAD() && waited < 1500)
    {
        msleep(sleep_ms);
        waited += sleep_ms;
    }
}

static void play_beep(int16_t* buf, int N)
{
    BEEP_PLAYING_STORE(1);
#ifdef CONFIG_BEEP_SOUNDDEV
    play_sounddev_tone(buf, N, 48000);
    BEEP_PLAYING_STORE(0);
#else
    SetSamplingRate(48000, 1);
    MEM(0xC0920210) = 4; // SetASIFDACModeSingleINT16
    PowerAudioOutput();
    audio_configure(1);
    SetAudioVolumeOut(COERCE(beep_volume, 1, ASIF_MAX_VOL));
    StartASIFDMADAC(buf, N, 0, 0, asif_stop_cbr, 0);
#endif
}

static void play_beep_ex(int16_t* buf, int N, int sample_rate)
{
    BEEP_PLAYING_STORE(1);
#ifdef CONFIG_BEEP_SOUNDDEV
    play_sounddev_tone(buf, N, sample_rate);
    BEEP_PLAYING_STORE(0);
#else
    SetSamplingRate(sample_rate, 1);
    MEM(0xC0920210) = 4; // SetASIFDACModeSingleINT16
    PowerAudioOutput();
    audio_configure(1);
    SetAudioVolumeOut(COERCE(beep_volume, 1, ASIF_MAX_VOL));
    StartASIFDMADAC(buf, N, 0, 0, asif_stop_cbr, 0);
#endif
}

static void normalize_audio(int16_t* buf, int N)
{
    int m = 0;
    for (int i = 0; i < N/2; i++)
        m = MAX(m, ABS(buf[i]));
    
    for (int i = 0; i < N/2; i++)
        buf[i] = (int)buf[i] * 32767 / m;
}

#ifdef FEATURE_WAV_RECORDING
    #ifndef FEATURE_BEEP
    #error This requires FEATURE_BEEP.
    #endif

// https://ccrma.stanford.edu/courses/422/projects/WaveFormat/
// http://www.sonicspot.com/guide/wavefiles.html
static uint8_t wav_header[44] = {
    0x52, 0x49, 0x46, 0x46, // RIFF
    0xff, 0xff, 0xff, 0xff, // chunk size: (file size) - 8
    0x57, 0x41, 0x56, 0x45, // WAVE
    0x66, 0x6d, 0x74, 0x20, // fmt 
    0x10, 0x00, 0x00, 0x00, // subchunk size = 16
    0x01, 0x00,             // PCM uncompressed
    0x01, 0x00,             // mono
    0x80, 0xbb, 0x00, 0x00, // 48000 Hz
    0x00, 0x77, 0x01, 0x00, // 96000 bytes / second
    0x02, 0x00,             // 2 bytes / sample
    0x10, 0x00,             // 16 bits / sample
    0x64, 0x61, 0x74, 0x61, // data
    0xff, 0xff, 0xff, 0xff, // data size (bytes)
};


static void wav_set_size(uint8_t* header, int size)
{
    uint32_t* data_size = (uint32_t*)&header[40];
    uint32_t* main_chunk_size = (uint32_t*)&header[4];
    *data_size = size;
    *main_chunk_size = size + 36;
}

static int wav_find_chunk(uint8_t* buf, int size, uint32_t chunk_code)
{
    int offset = 12; // start after RIFFnnnnWAVE
    while (offset < size && *(uint32_t*)(buf + offset) != chunk_code)
        offset += *(uint32_t*)(buf + offset + 4) + 8;
    if (*(uint32_t*)(buf + offset) != chunk_code) 
    { 
        NotifyBox(5000, "WAV: subchunk not found");
        return 0;
    }
    return offset;
}

static void wav_playsmall(char* filename)
{
    int size = 0;
    uint8_t* buf = (uint8_t*)read_entire_file(filename, &size);
    if (!size) return;
    if (!buf) return;
    extern int beep_playing;

    // find the "fmt " subchunk
    int fmt_offset = wav_find_chunk(buf, size, 0x20746d66);
    if (!fmt_offset) goto end;
    int sample_rate = *(uint32_t*)(buf + fmt_offset + 12);
    
    // find the "data" subchunk
    int data_offset = wav_find_chunk(buf, size, 0x61746164);
    if (!data_offset) goto end;
    
    int data_size = *(int*)(buf + data_offset + 4);
    int16_t* data = (int16_t*)(buf + data_offset + 8);
    if (data_size > size - data_offset - 8) { NotifyBox(5000, "WAV: data size wrong"); goto end; }
    
    info_led_on();
    normalize_audio(data, data_size);
    play_beep_ex(data, data_size, sample_rate);
    beep_wait_done(100);
    info_led_off();
    
end:
    fio_free(buf);
}


static FILE* file = NULL;
#define WAV_BUF_SIZE 8192
static int16_t* wav_buf[2] = {0,0};
static int wav_ibuf = 0;

static void asif_continue_cbr()
{
    if (!file) return;

    void* buf = wav_buf[wav_ibuf];
    int s = 0;
    if (beep_playing != 2) s = FIO_ReadFile( file, buf, WAV_BUF_SIZE );
    if (!s) 
    { 
        FIO_CloseFile(file);
        file = NULL;
        asif_stop_cbr(); 
        info_led_off();
        return; 
    }
    SetNextASIFDACBuffer(buf, s);
    wav_ibuf = !wav_ibuf;
}

static void wav_play(char* filename)
{
    uint8_t* buf1 = (uint8_t*)(wav_buf[0]);
    uint8_t* buf2 = (uint8_t*)(wav_buf[1]);
    if (!buf1) return;
    if (!buf2) return;

    uint32_t size;
    if( FIO_GetFileSize( filename, &size ) != 0 ) return;

    if(file) return;
    file = FIO_OpenFile( filename, O_RDONLY | O_SYNC );
    if(!file) return;

    int s1 = FIO_ReadFile( file, buf1, WAV_BUF_SIZE );
    int s2 = FIO_ReadFile( file, buf2, WAV_BUF_SIZE );

    // find the "fmt " subchunk
    int fmt_offset = wav_find_chunk(buf1, s1, 0x20746d66);
    if (MEM(buf1+fmt_offset) != 0x20746d66) goto wav_cleanup;
    int sample_rate = *(uint32_t*)(buf1 + fmt_offset + 12);
    int channels = *(uint16_t*)(buf1 + fmt_offset + 10);
    int bitspersample = *(uint16_t*)(buf1 + fmt_offset + 22);
    
    // find the "data" subchunk
    int data_offset = wav_find_chunk(buf1, s1, 0x61746164);
    if (MEM(buf1+data_offset) != 0x61746164) goto wav_cleanup;
    
    uint8_t* data = buf1 + data_offset + 8;
    int N1 = s1 - data_offset - 8;
    int N2 = s2;

    beep_playing = 1;
    SetSamplingRate(sample_rate, 1);
    // 1 = mono uint8
    // 3 = stereo uint8
    // 4 = mono int16
    // 6 = stereo int16
    // => bit 2 = 16bit, bit 1 = stereo, bit 0 = 8bit
    MEM(0xC0920210) = (channels == 2 ? 2 : 0) | (bitspersample == 16 ? 4 : 1); // SetASIFDACMode*
    wav_ibuf = 0;
#ifdef CONFIG_600D
    PowerAudioOutput();
    StartASIFDMADAC(data, N1, buf2, N2, asif_continue_cbr, 0);
    audio_configure(1);
#else
    PowerAudioOutput();
    audio_configure(1);
    SetAudioVolumeOut(COERCE(beep_volume, 1, ASIF_MAX_VOL));
    
    StartASIFDMADAC(data, N1, buf2, N2, asif_continue_cbr, 0);
#endif
    return;
    
wav_cleanup:
    FIO_CloseFile(file);
    file = NULL;
}

static void asif_rec_stop_cbr()
{
    audio_recording = 0;
}

static void record_show_progress()
{
    int s = get_seconds_clock() - audio_recording_start_time;
    bmp_printf(
        FONT_LARGE,
        50, 50,
        "Recording... %02d:%02d", s/60, s%60
    );
}

static void wav_recordsmall(char* filename, int duration, int show_progress)
{
    int N = 48000 * 2 * duration;
    uint8_t* wav_buf = fio_malloc(sizeof(wav_header) + N);
    if (!wav_buf) 
    {
        NotifyBox(2000, "WAV: not enough memory");
        return;
    }

    int16_t* buf = (int16_t*)(wav_buf + sizeof(wav_header));
    
    memcpy(wav_buf, wav_header, sizeof(wav_header));
    wav_set_size(wav_buf, N);

    info_led_on();
    audio_recording = 1;
    audio_recording_start_time = get_seconds_clock();

    SetSamplingRate(48000, 1);
    MEM(0xC092011C) = 4; // SetASIFADCModeSingleINT16

    StartASIFDMAADC(buf, N, 0, 0, asif_rec_stop_cbr, N);
    while (audio_recording) 
    {
        msleep(100);
        if (show_progress) record_show_progress();
    }
    info_led_off();
    msleep(1000);
       
    FILE* f = FIO_CreateFile(filename);
    if (f)
    {
        FIO_WriteFile(f, UNCACHEABLE(wav_buf), sizeof(wav_header) + N);
        FIO_CloseFile(f);
        fio_free(wav_buf);
    }
}

#endif

static void audio_stop_playback()
{
#ifdef FEATURE_WAV_RECORDING
    if (beep_playing && file != NULL) 
    {
        info_led_on();
        beep_playing = 2; // the CBR will stop the playback and close the file properly
        beep_wait_done(100);
        ASSERT(file == NULL);
    }
    else // simple beep, just stop it 
#endif
        asif_stop_cbr();
}

#ifdef FEATURE_WAV_RECORDING

static void audio_stop_recording()
{
    info_led_on();
    audio_recording = 2; // the CBR will stop recording and close the file properly
    while (audio_recording) msleep(100);
    ASSERT(file == NULL);
}
#endif

static int audio_stop_rec_or_play() // true if it stopped anything
{
    int ans = 0;
    if (beep_playing)
    {
        audio_stop_playback();
        ans = 1;
    }
    #ifdef FEATURE_WAV_RECORDING
    if (audio_recording)
    {
        audio_stop_recording();
        ans = 1;
    }
    #endif
    return ans;
}

#ifdef FEATURE_WAV_RECORDING
typedef struct _write_q {
    int multiplex;
    void *buf;
    struct _write_q *next;
}WRITE_Q;

#define QBUF_SIZE 4
#define QBUF_MAX 20
static WRITE_Q *rootq;

static void add_write_q(void *buf){
    WRITE_Q *tmpq = rootq;
    WRITE_Q *newq;

    int i=0;
    while(tmpq->next){
        tmpq = tmpq->next;
        i++;
    }
    if(i > QBUF_MAX){
        NotifyBox(2000,"Lost WAV data\nUse more faster card");
        return;
    }

    if(tmpq->multiplex < QBUF_SIZE){
        if(!tmpq->buf){
            tmpq->buf = fio_malloc(WAV_BUF_SIZE*QBUF_SIZE);
        }
        int offset = WAV_BUF_SIZE * tmpq->multiplex;
        memcpy(tmpq->buf + offset,buf,WAV_BUF_SIZE);
        tmpq->multiplex++;
    }else{
        newq = malloc(sizeof(WRITE_Q));
        memset(newq,0,sizeof(WRITE_Q));
        newq->buf = fio_malloc(WAV_BUF_SIZE*QBUF_SIZE);
        memcpy(newq->buf ,buf,WAV_BUF_SIZE);
        newq->multiplex++;
        tmpq->next = newq;
    }
}

static void write_q_dump(){
    WRITE_Q *tmpq = rootq;
    WRITE_Q *prevq;

    while(tmpq->next){
        prevq = tmpq;
        tmpq = tmpq->next;
        FIO_WriteFile(file, UNCACHEABLE(tmpq->buf), WAV_BUF_SIZE * tmpq->multiplex);
        fio_free(tmpq->buf);
        prevq->next = tmpq->next;
        free(tmpq);
        tmpq = prevq;
    }
}



static void asif_rec_continue_cbr()
{
    if (file == NULL) return;

    void* buf = wav_buf[wav_ibuf];
    add_write_q(buf);

    if (audio_recording == 2)
    {
        FIO_CloseFile(file);
        file = NULL;
        audio_recording = 0;
        info_led_off();
#ifdef CONFIG_6D
		void StopASIFDMAADC();
		StopASIFDMAADC(asif_rec_stop_cbr, 0);
#endif
        return;
    }
    SetNextASIFADCBuffer(buf, WAV_BUF_SIZE);
    wav_ibuf = !wav_ibuf;
}

static void wav_record(char* filename, int show_progress)
{
    uint8_t* buf1 = (uint8_t*)wav_buf[0];
    uint8_t* buf2 = (uint8_t*)wav_buf[1];
    if (!buf1) return;
    if (!buf2) return;

    if(file) return;
    file = FIO_CreateFile(filename);
    if (!file) return;
    FIO_WriteFile(file, UNCACHEABLE(wav_header), sizeof(wav_header));
    
    audio_recording = 1;
    audio_recording_start_time = get_seconds_clock();
    
#if defined(CONFIG_7D) || defined(CONFIG_6D) || defined(CONFIG_EOSM) || defined(CONFIG_70D)
    /* experimental for 7D now, has to be made generic */
    /* Enable audio Device */
    void SoundDevActiveIn (uint32_t);
    SoundDevActiveIn(0);
#endif
    
    SetSamplingRate(48000, 1);
    MEM(0xC092011C) = 4; // SetASIFADCModeSingleINT16
    
    wav_ibuf = 0;

    StartASIFDMAADC(buf1, WAV_BUF_SIZE, buf2, WAV_BUF_SIZE, asif_rec_continue_cbr, 0);
    while (audio_recording) 
    {
        msleep(100);
        if (show_progress) record_show_progress();
    }
#if defined(CONFIG_7D) || defined(CONFIG_6D) || defined(CONFIG_EOSM) || defined(CONFIG_70D)
    /* experimental for 7D now, has to be made generic */
    /* Disable Audio */
    void SoundDevShutDownIn();
    SoundDevShutDownIn();
#endif
    
    info_led_off();
}

static MENU_UPDATE_FUNC(record_display)
{
    if (audio_recording)
    {
        int s = get_seconds_clock() - audio_recording_start_time;
        MENU_SET_NAME("Recording...");
        MENU_SET_VALUE("%02d:%02d", s/60, s%60);
        MENU_SET_ICON(MNI_RECORD, 0);
    }
    else
    {
        MENU_SET_NAME("Record new audio clip");
        MENU_SET_ICON(MNI_ACTION, 0);
    }
}

#endif

static void generate_beep_tone(int16_t* buf, int N, int freq, int wavetype)
{
    // for sine wave: 1 hz => t = i * 2*pi*MUL / 48000
    int twopi = 102944;
    float factor = (int)roundf((float)twopi / 48000.0f * freq);
    
    for (int i = 0; i < N; i++)
    {
        switch(wavetype)
        {
            case 0: // square
            {
                int factor = 48000 / freq / 2;
                buf[i] = ((i/factor) % 2) ? 32767 : -32767;
                break;
            }
            case 1: // sine
            {
                int t = (int)(factor * i);
                int ang = t % twopi;
                #define MUL 16384
                int s = sinf((float)ang / MUL) * MUL;

                buf[i] = COERCE(s*2, -32767, 32767);
                break;
            }
            case 2: // white noise
            {
                buf[i] = rand();
                break;
            }
        }
    }
}

static struct semaphore * beep_sem;

static void play_test_tone()
{
    if (!is_safe_to_beep()) return;
    if (audio_stop_rec_or_play()) return;

#ifdef CONFIG_600D
    if (AUDIO_MONITORING_HEADPHONES_CONNECTED){
        NotifyBox(2000,"600D does not support\nPlay and monitoring together");
        return;
    }
#endif

    beep_type = BEEP_LONG;
    give_semaphore(beep_sem);
}

void unsafe_beep()
{
    if (beep_shutdown_flag)
        return;
    if (!beep_enabled)
    {
        info_led_blink(1,50,50); // silent warning
        return;
    }

    /* Never block gui_main_task waiting for a previous beep to finish;
     * drop overlapping short feedback beeps immediately instead. */
    if (BEEP_PLAYING_LOAD())
        return;

    #ifdef FEATURE_WAV_RECORDING
    if (audio_recording) return;
    #endif

#ifdef CONFIG_600D
    if (AUDIO_MONITORING_HEADPHONES_CONNECTED){
        NotifyBox(2000,"600D does not support\nPlay and monitoring together");
        return;
    }
#endif
    beep_type = BEEP_SHORT;
    give_semaphore(beep_sem);
}

void beep_times(int times)
{
    if (!beep_enabled || !is_safe_to_beep())
    {
        info_led_blink(times,50,50); // silent warning
        return;
    }

    beep_wait_done(20);

    times = COERCE(times, 1, 100);

    if (audio_stop_rec_or_play()) return;

    beep_type = times;
    give_semaphore(beep_sem);
}

void beep()
{
    if (!beep_enabled)
    {
        info_led_blink(1, 50, 50);
        return;
    }

    /* Try Canon's native TouchSound engine (AudioSEPlay) synchronously in
     * the caller's (GUI) context.  If the SE state machine accepts the
     * click, it owns the sound asynchronously.  If it declines (busy or not
     * ready), fall through to ML's own SoundDev tone path. */
    if (canon_touch_se_available())
    {
        if (canon_play_touch_se())
            return;
    }
    if (!is_safe_to_beep())
        return;
    
    unsafe_beep();
}

void beep_custom(int duration, int frequency, int wait)
{
    if (!beep_enabled || !is_safe_to_beep())
    {
        info_led_blink(1, duration, 10); // silent warning
        return;
    }

    if (wait)
        beep_wait_done(20);
    
    beep_type = BEEP_CUSTOM_LEN_FREQ;
    beep_custom_duration = duration;
    beep_custom_frequency = frequency;
    give_semaphore(beep_sem);

    if (wait)
    {
        msleep(50);
        beep_wait_done(20);
    }
}

#ifdef FEATURE_WAV_RECORDING

static void wav_playback_do();
static void wav_record_do();


static void write_q_task()
{
    TASK_LOOP
    {
        if (audio_recording==1 || rootq->next)
        {
            write_q_dump();
        }
        msleep(500);
    }
}

TASK_CREATE( "write_q_task", write_q_task, 0, 0x16, 0x1000 );
#endif

static void beep_task()
{
    TASK_LOOP
    {
        if (take_semaphore( beep_sem, 20 ))
        {
            continue;
        }

        /* don't interrupt long recording / wav playback tasks */
        /* also beep calls should not block while recording, so they get dropped */
        if (beep_playing)
            continue;
        #ifdef FEATURE_WAV_RECORDING
        if (audio_recording)
            continue;
        #endif

        if (record_flag)
        {
            #ifdef FEATURE_WAV_RECORDING
            wav_record_do();
            #endif
            record_flag = 0;
            record_filename = 0;
            continue;
        }
        
        if (beep_type == BEEP_WAV)
        {
            #ifdef FEATURE_WAV_RECORDING
            wav_playback_do();
            #endif
        }
        else if (beep_type == BEEP_LONG)
        {
            info_led_on();
#ifdef CONFIG_BEEP_SOUNDDEV
            int N = 48000;
#else
            int N = 48000*5;
#endif
            int16_t* beep_buf = malloc(N*2);
            if (!beep_buf) { N = 48000; beep_buf = malloc(N*2); } // not enough RAM, try a shorter tone
            if (!beep_buf) { N = 10000; beep_buf = malloc(N*2); } // even shorter
            if (!beep_buf) continue; // give up
            generate_beep_tone(beep_buf, N, beep_freq_values[beep_freq_idx], beep_wavetype);
            play_beep(beep_buf, N);
            beep_wait_done(100);
            free(beep_buf);
            info_led_off();
        }
        else if (beep_type == BEEP_SHORT)
        {
            int N = 5000;
            int16_t* beep_buf = malloc(N*2);
            if (!beep_buf) continue; // give up
            generate_beep_tone(beep_buf, 5000, beep_freq_values[beep_freq_idx], beep_wavetype);
            play_beep(beep_buf, 5000);
            beep_wait_done(20);
            free(beep_buf);
        }
        else if (beep_type == BEEP_CUSTOM_LEN_FREQ)
        {
            int dur = COERCE(beep_custom_duration, 1, 5000);
            int freq = COERCE(beep_custom_frequency, 20, 20000);
            int N = dur * 48;
            int16_t* beep_buf = malloc(N*2);
            if (!beep_buf) continue; // give up
            generate_beep_tone(beep_buf, N, freq, 0);
            play_beep(beep_buf, N);
            beep_wait_done(20);
            free(beep_buf);
        }
        else if (beep_type > 0) // N beeps
        {
            int times = beep_type;
            int N = 10000;
            int16_t* beep_buf = malloc(N*2);
            if (!beep_buf) continue;
            generate_beep_tone(beep_buf, N, beep_freq_values[beep_freq_idx], beep_wavetype);
            
            for (int i = 0; i < times/10; i++)
            {
                play_beep(beep_buf, 10000);
                beep_wait_done(100);
                msleep(500);
            }
            for (int i = 0; i < times%10; i++)
            {
                play_beep(beep_buf, 3000);
                beep_wait_done(20);
                msleep(120);
            }
            
            free(beep_buf);
        }
        msleep(100);
#ifndef CONFIG_BEEP_SOUNDDEV
        audio_configure(1);
#endif
    }
}

TASK_CREATE( "beep_task", beep_task, 0, 0x18, 0x1000 );

#ifdef FEATURE_WAV_RECORDING

// that's extremely inefficient
static int find_wav(int * index, char* fn)
{
    struct fio_file file;
    struct fio_dirent * dirent = 0;
    int N = 0;
    
    dirent = FIO_FindFirstEx( get_dcim_dir(), &file );
    if( IS_ERROR(dirent) )
    {
        return 0; // can be safely ignored
    }

    do {
        if (file.mode & ATTR_DIRECTORY) continue; // is a directory
        int n = strlen(file.name);
        if ((n > 4) && (streq(file.name + n - 4, ".WAV")))
            N++;
    } while( FIO_FindNextEx( dirent, &file ) == 0);
    FIO_FindClose(dirent);

    static int old_N = 0;
    if (N != old_N) // number of files was changed, select the last one
    {
        old_N = N;
        *index = N-1;
    }
    
    *index = MOD(*index, N);

    dirent = FIO_FindFirstEx( get_dcim_dir(), &file );
    if( IS_ERROR(dirent) )
    {
        bmp_printf( FONT_LARGE, 40, 40, "find_wav: dir err" );
        return 0;
    }

    int k = 0;
    int found = 0;
    do {
        if (file.mode & ATTR_DIRECTORY) continue; // is a directory
        int n = strlen(file.name);
        if ((n > 4) && (streq(file.name + n - 4, ".WAV")))
        {
            if (k == *index)
            {
                snprintf(fn, 100, "%s/%s", get_dcim_dir(), file.name);
                found = 1;
            }
            k++;
        }
    } while( FIO_FindNextEx( dirent, &file ) == 0);
    FIO_FindClose(dirent);
    return found;
}

static char current_wav_filename[100];

static void find_next_wav(void* priv, int dir)
{
    static int index = -1;

    index += dir;
    
    if (find_wav(&index, current_wav_filename))
    {
        // OK, nothing to do
    }
    else
    {
        snprintf(current_wav_filename, sizeof(current_wav_filename), "(no WAV files)");
    }
}

static MENU_UPDATE_FUNC(filename_display)
{
    // display only the filename, without the path
    char* fn = current_wav_filename + strlen(current_wav_filename) - 1;
    while (fn > current_wav_filename && *fn != '/') fn--; if (*fn == '/') fn++;
    
    MENU_SET_VALUE(
        fn
    );
}

static void wav_playback_do()
{
    if (beep_playing) return;
    if (audio_recording) return;
    wav_play(current_wav_filename);
}
#endif

static void playback_start(void* priv, int delta)
{
    if (audio_stop_rec_or_play()) return;
#ifdef CONFIG_600D
    if (AUDIO_MONITORING_HEADPHONES_CONNECTED){
        NotifyBox(2000,"600D does not support\nPlay and monitoring together");
        return;
    }
#endif
    beep_type = BEEP_WAV;
    give_semaphore(beep_sem);
}

static char* wav_get_new_filename()
{
    static char imgname[100];
    int wav_number = 1;
    
    if (record_filename)
        return record_filename;
    
    for ( ; wav_number < 10000; wav_number++)
    {
        snprintf(imgname, sizeof(imgname), "%s/SND_%04d.WAV", get_dcim_dir(), wav_number);
        uint32_t size;
        if( FIO_GetFileSize( imgname, &size ) != 0 ) break;
        if (size == 0) break;
    }
    return imgname;
}

#ifdef FEATURE_WAV_RECORDING

static void wav_notify_filename()
{
    // display only the filename, without the path
    char* fn = current_wav_filename + strlen(current_wav_filename) - 1;
    while (fn > current_wav_filename && *fn != '/') fn--; fn++;
    NotifyBox(1000, "Sound: %s", fn);
}

static void wav_record_do()
{
    if (beep_playing) return;
    if (audio_recording) return;
    int q = QR_MODE;
    char* fn = wav_get_new_filename();
    snprintf(current_wav_filename, sizeof(current_wav_filename), fn);
    if (RECORDING) wav_notify_filename();
    else msleep(100); // to avoid the noise from shortcut key
    wav_record(fn, q);
    if (q)
    {
        redraw();
        wav_playback_do();
    }
}

static void record_start(void* priv, int delta)
{
    if (audio_stop_rec_or_play()) return;

    if (RECORDING_H264 && sound_recording_mode != 1)
    {
        NotifyBox(2000, 
            "Cannot record WAV sound \n"
            "with Canon audio enabled"
        );
        return ;
    }

    if (priv)
    {
        static char record_filename_buf[100];
        snprintf(record_filename_buf, sizeof(record_filename_buf), "%s", priv);
        record_filename = record_filename_buf;
    }
    record_flag = 1;
    give_semaphore(beep_sem);
}

static void delete_file(void* priv, int delta)
{
    if (beep_playing || audio_recording) return;
    
    FIO_RemoveFile(current_wav_filename);
    find_next_wav(0,1);
}
#endif

CONFIG_INT("voice.tags", voice_tags, 0); // also seen in shoot.c

#ifdef FEATURE_VOICE_TAGS
    #ifndef FEATURE_WAV_RECORDING
    #error This requires FEATURE_WAV_RECORDING.
    #endif

int handle_voice_tags(struct event * event)
{
    if (!voice_tags) return 1;
    if (event->param == BGMT_PRESS_SET)
    {
        if (audio_recording)
        {
            audio_stop_recording();
            return 0;
        }
        if (QR_MODE)
        {
            char filename[100];
            snprintf(filename, sizeof(filename), "%s/IMG_%04d.WAV", get_dcim_dir(), file_number);
            record_start(filename,0);
            return 0;
        }
    }
    return 1;
}
#endif

#ifdef FEATURE_WAV_RECORDING
PROP_HANDLER( PROP_MVR_REC_START )
{
    if (!fps_should_record_wav() && !hibr_should_record_wav()) return;
    int rec = buf[0];
    if (rec == 1)
    {
        char filename[100];
        snprintf(filename, sizeof(filename), "%s/MVI_%04d.WAV", get_dcim_dir(), file_number);
        record_start(filename,0);
    }
    else if (rec == 0) audio_stop_recording();
}
#endif

static MENU_UPDATE_FUNC(beep_update)
{
    MENU_SET_ENABLED(beep_enabled);
    
    if (!is_safe_to_beep())
    {
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Beeps disabled to prevent interference with audio recording.");
    }
}

static struct menu_entry beep_menus[] = {
#ifdef FEATURE_BEEP
#if !defined(CONFIG_7D)
    {
        .name = "Speaker Volume",
        .priv       = &beep_volume,
        .min = 1,
        .max = ASIF_MAX_VOL,
        .icon_type = IT_PERCENT,
        .help = "Volume for ML beeps and WAV playback (1-5).",
    },
#endif
    {
        .name = "Beep, test tones",
        .select = menu_open_submenu,
        .update = beep_update,
        .submenu_width = 680,
        .help = "Configure ML beeps and play test tones (440Hz, 1kHz...)",
        .children =  (struct menu_entry[]) {
            {
                .name = "Beep in movie mode",
                .priv       = &beep_in_movie_mode,
                .max = 1,
                .help  = "Allow beeps in movie LiveView with sound recording on.",
                .help2 = "Off by default: beeping here disturbs Canon's audio.",
            },
            {
                .name = "Enable Beeps",
                .priv       = &beep_enabled,
                .max = 1,
                .help = "Enable beep signal for misc events in ML.",
            },
            {
                .name = "Tone Waveform", 
                .priv = &beep_wavetype,
                .max = 2,
                .choices = (const char *[]) {"Square", "Sine", "White Noise"},
                .help = "Type of waveform to be generated: square, sine, white noise.",
            },
            {
                .name = "Tone Frequency",
                .priv       = &beep_freq_idx,
                .max = 16,
                .icon_type = IT_PERCENT,
                //  {55, 110, 220, 262, 294, 330, 349, 392, 440, 494, 880, 1000, 1760, 2000, 3520, 5000, 12000};
                .choices = (const char *[]) {"55 Hz (A1)", "110 Hz (A2)", "220 Hz (A3)", "262 Hz (Do)", "294 Hz (Re)", "330 Hz (Mi)", "349 Hz (Fa)", "392 Hz (Sol)", "440 Hz (La-A4)", "494 Hz (Si)", "880 Hz (A5)", "1 kHz", "1760 Hz (A6)", "2 kHz", "3520 Hz (A7)", "5 kHz", "12 kHz"},
                .help = "Frequency for ML beep and test tones (Hz).",
            },
            {
                .name = "Play test tone",
                //~ .update = play_test_tone_print,
                .icon_type = IT_ACTION,
                .select = play_test_tone,
                .help = "Play a 5-second test tone with current settings.",
            },
            {
                .name = "Test beep sound",
                //~ .update = play_test_tone_print,
                .icon_type = IT_ACTION,
                .select = beep,
                .help = "Play a short beep which will be used for ML events.",
            },
            MENU_EOL,
        }
    },
    #endif
    #ifdef FEATURE_WAV_RECORDING
    {
        .name = "Sound Recorder",
        .select = menu_open_submenu,
        .help = "Record and playback short audio clips (WAV).",
        .children =  (struct menu_entry[]) {
            {
                .name = "File name",
                .update = filename_display,
                .select = find_next_wav,
                .help = "Select a file name for playback.",
            },
            {
                .name = "Record",
                .update = record_display,
                .select = record_start,
                .help = "Press SET to start or stop recording.",
            },
            {
                .name = "Playback selected file",
                .select = playback_start,
                .help = "Play back a WAV file, in built-in speaker or headphones.",
            },
            {
                .name = "Delete selected file",
                .select = delete_file,
                .help = "Be careful :)",
            },
            MENU_EOL,
        }
    },
    #endif
};


#if 0 // wtf is that?! start recording at startup?!
#ifdef CONFIG_600D
void Load_ASIFDMAADC(){
    uint8_t* buf1 = (uint8_t*)wav_buf[0];
    uint8_t* buf2 = (uint8_t*)wav_buf[1];
    if (!buf1) return;
    if (!buf2) return;

    audio_recording = 0;
    SetSamplingRate(48000, 1);
    MEM(0xC092011C) = 4; // SetASIFADCModeSingleINT16

    wav_ibuf = 0;
    StartASIFDMAADC(buf1, WAV_BUF_SIZE, buf2, WAV_BUF_SIZE, asif_rec_continue_cbr, 0);
}
#endif
#endif

static void beep_init()
{
#ifdef FEATURE_WAV_RECORDING
    wav_buf[0] = fio_malloc(WAV_BUF_SIZE);
    wav_buf[1] = fio_malloc(WAV_BUF_SIZE);
    
    rootq = malloc(sizeof(WRITE_Q));
    memset(rootq,0,sizeof(WRITE_Q));
    rootq->multiplex=100;
#endif

    beep_sem = create_named_semaphore("beep_sem", SEM_CREATE_LOCKED);
#ifdef CONFIG_BEEP_SOUNDDEV
    beep_snd_stop_sem = create_named_semaphore("beep_snd_stop", SEM_CREATE_LOCKED);
#endif
    (void)canon_touch_se_available();
    menu_add("Audio", beep_menus, COUNT(beep_menus));

#ifdef FEATURE_WAV_RECORDING
    find_next_wav(0,1);
#endif

//~ #ifdef CONFIG_600D
    //~ Load_ASIFDMAADC();
//~ #endif

    (void)audio_recording_start_time;
}

INIT_FUNC("beep.init", beep_init);

/* Stop beep audio before Canon shuts the camera down.  Any beep already
 * playing is allowed to finish (brief) so SoundDev is released cleanly. */
void beep_shutdown(void)
{
    char lbuf[96];
    beep_shutdown_flag = 1;
#ifdef CONFIG_BEEP_SOUNDDEV
    beep_snd_stop_req = 1;
#endif
    snprintf(lbuf, sizeof(lbuf), "beep_shutdown enter playing=%d t=%d\n",
             BEEP_PLAYING_LOAD(), get_ms_clock());
    ml_shutdown_log(lbuf);
    int waited = 0;
    for (int i = 0; i < 100 && BEEP_PLAYING_LOAD(); i++)
    {
        msleep(10);
        waited += 10;
    }
    snprintf(lbuf, sizeof(lbuf), "beep_shutdown exit playing=%d waited=%d t=%d\n",
             BEEP_PLAYING_LOAD(), waited, get_ms_clock());
    ml_shutdown_log(lbuf);
}

/* public recording API */
void WAV_StartRecord(char* filename)
{
    #ifdef FEATURE_WAV_RECORDING
    record_start(filename, 0);
    #endif
}

void WAV_StopRecord()
{
    #ifdef FEATURE_WAV_RECORDING
    audio_stop_recording();
    #endif
}

#else // beep not working, keep dummy stubs

void unsafe_beep(){}
void beep(){}
void Beep(){}
void beep_times(int times){};
void beep_shutdown(void){}
int beep_enabled = 0;
void WAV_StartRecord(char* filename){};
void WAV_StopRecord(){};
void beep_custom(int duration, int frequency, int wait) {}

#endif
