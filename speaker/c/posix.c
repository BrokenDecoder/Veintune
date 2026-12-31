/* Sound output for Linux (ALSA) and macOS (AudioQueue), with the same names as windows.c and files.c.
 * Opus is decoded in Blood here, and there is no decoder for other kinds of files.
 * Not yet compiled against the real system headers, nor run. */
#ifndef _WIN32
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RATE 48000
#define CHANNELS 2
#define FAILED_CALL (-1)

/* No system decoder: the caller then uses the one written in Blood. */
void *bl_decoder_open(void) { return NULL; }
void bl_decoder_close(void *d) { (void)d; }
void bl_decoder_flush(void *d) { (void)d; }
int64_t bl_decode(void *d, const uint8_t *packet, size_t len, float *out, size_t room) {
    (void)d; (void)packet; (void)len; (void)out; (void)room;
    return FAILED_CALL;
}

/* MP3, FLAC and the like cannot be played here yet. */
void *bl_file_open(const uint8_t *path, size_t len) { (void)path; (void)len; return NULL; }
void *bl_file_open_growing(const uint8_t *path, size_t len, int64_t total, int32_t kind) {
    (void)path; (void)len; (void)total; (void)kind;
    return NULL;
}
int32_t bl_file_ready(void *f, int64_t margin) { (void)f; (void)margin; return 1; }
int64_t bl_file_arrived(void *f) { (void)f; return 0; }
void bl_file_over(void *f) { (void)f; }
int64_t bl_file_length(void *f) { (void)f; return 0; }
int32_t bl_file_seek(void *f, int64_t ms) { (void)f; (void)ms; return FAILED_CALL; }
int64_t bl_file_read(void *f, float *out, size_t room) { (void)f; (void)out; (void)room; return FAILED_CALL; }
void bl_file_close(void *f) { (void)f; }

/* Keys are not read from the console here. */
int32_t bl_key(void) { return 0; }

#ifdef __linux__
#include <alsa/asoundlib.h>
#include <errno.h>

/* Longer than the player writes ahead. */
#define BUFFER_US 800000

typedef struct { snd_pcm_t *pcm; int held; } Output;

/* Starts with the first samples, not when the buffer is full. */
static void start_at_once(snd_pcm_t *pcm) {
    snd_pcm_sw_params_t *sw = NULL;
    if (snd_pcm_sw_params_malloc(&sw) < 0) return;
    if (snd_pcm_sw_params_current(pcm, sw) >= 0 && snd_pcm_sw_params_set_start_threshold(pcm, sw, 1) >= 0)
        snd_pcm_sw_params(pcm, sw);
    snd_pcm_sw_params_free(sw);
}

void *bl_output_open(void) {
    Output *o = calloc(1, sizeof *o);
    if (!o) return NULL;
    if (snd_pcm_open(&o->pcm, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0) { free(o); return NULL; }
    if (snd_pcm_set_params(o->pcm, SND_PCM_FORMAT_FLOAT_LE, SND_PCM_ACCESS_RW_INTERLEAVED, CHANNELS, RATE, 1, BUFFER_US) < 0) {
        snd_pcm_close(o->pcm);
        free(o);
        return NULL;
    }
    start_at_once(o->pcm);
    return o;
}

int64_t bl_output_waiting(void *p) {
    Output *o = p;
    snd_pcm_sframes_t frames = 0;
    if (snd_pcm_delay(o->pcm, &frames) < 0 || frames < 0) return 0;
    return frames;
}

/* 1 when taken, 0 when there is no room yet, negative when the device refuses. */
int32_t bl_output_write(void *p, const float *pcm, size_t count) {
    Output *o = p;
    snd_pcm_uframes_t frames = count / CHANNELS;
    if (frames == 0) return 1;
    snd_pcm_sframes_t room = snd_pcm_avail_update(o->pcm);
    if (room < 0) {
        if (snd_pcm_recover(o->pcm, (int)room, 1) < 0) return FAILED_CALL;
        room = snd_pcm_avail_update(o->pcm);
    }
    if (room < (snd_pcm_sframes_t)frames) return 0;
    snd_pcm_sframes_t n = snd_pcm_writei(o->pcm, pcm, frames);
    if (n == -EAGAIN) return 0;
    if (n < 0) return snd_pcm_recover(o->pcm, (int)n, 1) < 0 ? FAILED_CALL : 0;
    return 1;
}

/* A device that cannot pause drops what waits. */
void bl_output_pause(void *p, int32_t on) {
    Output *o = p;
    if (on) {
        o->held = snd_pcm_pause(o->pcm, 1) == 0;
        if (!o->held) snd_pcm_drop(o->pcm);
    } else if (o->held) {
        snd_pcm_pause(o->pcm, 0);
        o->held = 0;
    } else {
        snd_pcm_prepare(o->pcm);
    }
}

void bl_output_clear(void *p) {
    Output *o = p;
    snd_pcm_drop(o->pcm);
    snd_pcm_prepare(o->pcm);
    o->held = 0;
}

void bl_output_close(void *p) {
    Output *o = p;
    snd_pcm_close(o->pcm);
    free(o);
}
#endif

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#include <stdatomic.h>

#define BLOCKS 64
#define FRAME_BYTES (CHANNELS * sizeof(float))

/* `frames` and `blocks` are what waits to be played; the queue's own thread lowers them. */
typedef struct { AudioQueueRef queue; atomic_llong frames; atomic_int blocks; int running, paused; } Output;

static void played(void *user, AudioQueueRef queue, AudioQueueBufferRef buffer) {
    Output *o = user;
    atomic_fetch_sub(&o->frames, (long long)(buffer->mAudioDataByteSize / FRAME_BYTES));
    atomic_fetch_sub(&o->blocks, 1);
    AudioQueueFreeBuffer(queue, buffer);
}

void *bl_output_open(void) {
    Output *o = calloc(1, sizeof *o);
    if (!o) return NULL;
    AudioStreamBasicDescription f = {0};
    f.mSampleRate = RATE;
    f.mFormatID = kAudioFormatLinearPCM;
    f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    f.mChannelsPerFrame = CHANNELS;
    f.mBitsPerChannel = 32;
    f.mFramesPerPacket = 1;
    f.mBytesPerFrame = FRAME_BYTES;
    f.mBytesPerPacket = FRAME_BYTES;
    if (AudioQueueNewOutput(&f, played, o, NULL, NULL, 0, &o->queue) != noErr) { free(o); return NULL; }
    return o;
}

int64_t bl_output_waiting(void *p) {
    long long left = atomic_load(&((Output *)p)->frames);
    return left > 0 ? left : 0;
}

int32_t bl_output_write(void *p, const float *pcm, size_t count) {
    Output *o = p;
    if (count == 0) return 1;
    if (atomic_load(&o->blocks) >= BLOCKS) return 0;
    AudioQueueBufferRef b = NULL;
    UInt32 size = (UInt32)(count * sizeof *pcm);
    if (AudioQueueAllocateBuffer(o->queue, size, &b) != noErr) return FAILED_CALL;
    memcpy(b->mAudioData, pcm, size);
    b->mAudioDataByteSize = size;
    atomic_fetch_add(&o->frames, (long long)(count / CHANNELS));
    atomic_fetch_add(&o->blocks, 1);
    if (AudioQueueEnqueueBuffer(o->queue, b, 0, NULL) != noErr) {
        played(o, o->queue, b);
        return FAILED_CALL;
    }
    if (!o->running && !o->paused) o->running = AudioQueueStart(o->queue, NULL) == noErr;
    return 1;
}

void bl_output_pause(void *p, int32_t on) {
    Output *o = p;
    o->paused = on != 0;
    if (on) AudioQueuePause(o->queue);
    else o->running = AudioQueueStart(o->queue, NULL) == noErr;
}

void bl_output_clear(void *p) {
    Output *o = p;
    AudioQueueStop(o->queue, true);
    o->running = 0;
}

void bl_output_close(void *p) {
    Output *o = p;
    AudioQueueDispose(o->queue, true);
    free(o);
}
#endif
#endif
