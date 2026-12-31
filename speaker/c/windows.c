/* Windows' own Opus decoder (Media Foundation) and sound output (waveOut), behind plain functions.
 * Every handle belongs to the thread that made it. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <mmreg.h>
#include <mmsystem.h>
#include <conio.h>
#include <io.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RATE 48000
#define CHANNELS 2
#define BLOCKS 64
#define FAILED_CALL (-1)
#define TOO_SMALL (-2)

static const GUID OPUS_DECODER = {0x63e17c10, 0x2d43, 0x4c42, {0x8f, 0xe3, 0x8d, 0x8b, 0x63, 0xe4, 0x6a, 0x6a}};
/* WAVE_FORMAT_OPUS (0x704F) and WAVE_FORMAT_IEEE_FLOAT (3) as media subtypes. */
static const GUID OPUS = {0x704F, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
static const GUID FLOATS = {0x0003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

typedef struct { IMFTransform *mft; int64_t time; } Decoder;

/* Opus in, at 48 kHz and in stereo; the decoder mixes or doubles channels as needed. */
static HRESULT set_input(IMFTransform *mft) {
    IMFMediaType *t = NULL;
    HRESULT hr = MFCreateMediaType(&t);
    if (FAILED(hr)) return hr;
    IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &OPUS);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_SAMPLES_PER_SECOND, RATE);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, CHANNELS);
    hr = IMFTransform_SetInputType(mft, 0, t, 0);
    IMFMediaType_Release(t);
    return hr;
}

/* Takes the first output the decoder offers that is the sound we play. */
static HRESULT set_output(IMFTransform *mft) {
    for (DWORD i = 0;; i++) {
        IMFMediaType *t = NULL;
        HRESULT hr = IMFTransform_GetOutputAvailableType(mft, 0, i, &t);
        if (FAILED(hr)) return hr;
        GUID kind = {0};
        UINT32 rate = 0, channels = 0;
        IMFMediaType_GetGUID(t, &MF_MT_SUBTYPE, &kind);
        IMFMediaType_GetUINT32(t, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);
        IMFMediaType_GetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, &channels);
        int fits = IsEqualGUID(&kind, &FLOATS) && rate == RATE && channels == CHANNELS;
        if (fits) hr = IMFTransform_SetOutputType(mft, 0, t, 0);
        IMFMediaType_Release(t);
        if (fits) return hr;
    }
}

void bl_decoder_close(Decoder *d) {
    if (d->mft) IMFTransform_Release(d->mft);
    free(d);
    MFShutdown();
    CoUninitialize();
}

/* NULL when Windows has no Opus decoder. */
Decoder *bl_decoder_open(void) {
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return NULL;
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) { CoUninitialize(); return NULL; }
    Decoder *d = calloc(1, sizeof *d);
    if (!d) { MFShutdown(); CoUninitialize(); return NULL; }
    HRESULT hr = CoCreateInstance(&OPUS_DECODER, NULL, CLSCTX_INPROC_SERVER, &IID_IMFTransform, (void **)&d->mft);
    if (SUCCEEDED(hr)) hr = set_input(d->mft);
    if (SUCCEEDED(hr)) hr = set_output(d->mft);
    if (SUCCEEDED(hr)) hr = IMFTransform_ProcessMessage(d->mft, MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
    if (FAILED(hr)) { bl_decoder_close(d); return NULL; }
    return d;
}

/* Forgets what came before, for a jump to another place. */
void bl_decoder_flush(Decoder *d) { IMFTransform_ProcessMessage(d->mft, MFT_MESSAGE_COMMAND_FLUSH, 0); }

static HRESULT give(Decoder *d, const uint8_t *packet, size_t len) {
    IMFMediaBuffer *buf = NULL;
    IMFSample *s = NULL;
    BYTE *to = NULL;
    HRESULT hr = MFCreateMemoryBuffer((DWORD)len, &buf);
    if (SUCCEEDED(hr)) hr = IMFMediaBuffer_Lock(buf, &to, NULL, NULL);
    if (SUCCEEDED(hr)) {
        memcpy(to, packet, len);
        IMFMediaBuffer_Unlock(buf);
        IMFMediaBuffer_SetCurrentLength(buf, (DWORD)len);
        hr = MFCreateSample(&s);
    }
    if (SUCCEEDED(hr)) hr = IMFSample_AddBuffer(s, buf);
    if (SUCCEEDED(hr)) {
        IMFSample_SetSampleTime(s, d->time);
        hr = IMFTransform_ProcessInput(d->mft, 0, s, 0);
    }
    if (s) IMFSample_Release(s);
    if (buf) IMFMediaBuffer_Release(buf);
    return hr;
}

/* Copies one decoded block; answers with its floats, 0 when there is none, or a negative number. */
static int64_t take(Decoder *d, float *out, size_t room) {
    MFT_OUTPUT_STREAM_INFO info;
    if (FAILED(IMFTransform_GetOutputStreamInfo(d->mft, 0, &info))) return FAILED_CALL;
    MFT_OUTPUT_DATA_BUFFER o = {0};
    IMFMediaBuffer *buf = NULL;
    int64_t got = FAILED_CALL;
    if (!(info.dwFlags & MFT_OUTPUT_STREAM_PROVIDES_SAMPLES)) {
        DWORD size = info.cbSize > 65536 ? info.cbSize : 65536;
        if (FAILED(MFCreateSample(&o.pSample)) || FAILED(MFCreateMemoryBuffer(size, &buf))) goto done;
        IMFSample_AddBuffer(o.pSample, buf);
        IMFMediaBuffer_Release(buf);
        buf = NULL;
    }
    DWORD status = 0;
    HRESULT hr = IMFTransform_ProcessOutput(d->mft, 0, 1, &o, &status);
    if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) { got = 0; goto done; }
    if (FAILED(hr) || !o.pSample) goto done;
    BYTE *from = NULL;
    DWORD len = 0;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(o.pSample, &buf)) || FAILED(IMFMediaBuffer_Lock(buf, &from, NULL, &len))) goto done;
    if (len / 4 > room) got = TOO_SMALL;
    else { memcpy(out, from, len); got = len / 4; }
    IMFMediaBuffer_Unlock(buf);
done:
    if (buf) IMFMediaBuffer_Release(buf);
    if (o.pSample) IMFSample_Release(o.pSample);
    if (o.pEvents) IMFCollection_Release(o.pEvents);
    return got;
}

/* Decodes one packet to interleaved stereo floats; answers how many, or a negative number. */
int64_t bl_decode(Decoder *d, const uint8_t *packet, size_t len, float *out, size_t room) {
    if (len == 0 || len > 65536) return FAILED_CALL;
    if (FAILED(give(d, packet, len))) return FAILED_CALL;
    int64_t total = 0;
    for (;;) {
        int64_t n = take(d, out + total, room - (size_t)total);
        if (n < 0) return n;
        if (n == 0) break;
        total += n;
    }
    d->time += total / CHANNELS * 10000000 / RATE;
    return total;
}

typedef struct { HWAVEOUT wave; WAVEHDR blocks[BLOCKS]; } Output;

/* Windows slows down a program whose window is not in use, which would break up the sound. This asks it
 * not to, and puts the thread that feeds the device ahead of ordinary work. Where Windows is too old
 * for this, playing goes on as before. */
static void keep_up(void) {
    PROCESS_POWER_THROTTLING_STATE state = {PROCESS_POWER_THROTTLING_CURRENT_VERSION, 0, 0};
    /* 0x4 is "ignore timer resolution", which older headers do not name. */
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | 0x4;
    if (!SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof state)) {
        state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof state);
    }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
}

/* NULL when there is nothing to play on. */
Output *bl_output_open(void) {
    Output *o = calloc(1, sizeof *o);
    if (!o) return NULL;
    WAVEFORMATEX f = {WAVE_FORMAT_IEEE_FLOAT, CHANNELS, RATE, RATE * 4 * CHANNELS, 4 * CHANNELS, 32, 0};
    if (waveOutOpen(&o->wave, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { free(o); return NULL; }
    keep_up();
    return o;
}

/* Frees what has been played; answers how many samples of each channel still wait. */
int64_t bl_output_waiting(Output *o) {
    int64_t left = 0;
    for (int i = 0; i < BLOCKS; i++) {
        WAVEHDR *h = &o->blocks[i];
        if (!h->lpData) continue;
        if (h->dwFlags & WHDR_DONE) {
            waveOutUnprepareHeader(o->wave, h, sizeof *h);
            free(h->lpData);
            memset(h, 0, sizeof *h);
        } else {
            left += h->dwBufferLength / (4 * CHANNELS);
        }
    }
    return left;
}

/* Queues sound: 1 when taken, 0 when the queue is full, negative when Windows refuses. */
int32_t bl_output_write(Output *o, const float *pcm, size_t count) {
    if (count == 0) return 1;
    for (int i = 0; i < BLOCKS; i++) {
        WAVEHDR *h = &o->blocks[i];
        if (h->lpData) continue;
        size_t size = count * sizeof *pcm;
        h->lpData = malloc(size);
        if (!h->lpData) return FAILED_CALL;
        memcpy(h->lpData, pcm, size);
        h->dwBufferLength = (DWORD)size;
        if (waveOutPrepareHeader(o->wave, h, sizeof *h) == MMSYSERR_NOERROR) {
            if (waveOutWrite(o->wave, h, sizeof *h) == MMSYSERR_NOERROR) return 1;
            waveOutUnprepareHeader(o->wave, h, sizeof *h);
        }
        free(h->lpData);
        memset(h, 0, sizeof *h);
        return FAILED_CALL;
    }
    return 0;
}

void bl_output_pause(Output *o, int32_t on) { if (on) waveOutPause(o->wave); else waveOutRestart(o->wave); }

/* Drops everything that waits. */
void bl_output_clear(Output *o) { waveOutReset(o->wave); bl_output_waiting(o); }

void bl_output_close(Output *o) { bl_output_clear(o); waveOutClose(o->wave); free(o); }

/* The next pressed key, or 0. Arrow keys answer with 256 plus their scan code. */
int32_t bl_key(void) {
    if (!_isatty(0) || !_kbhit()) return 0;
    int c = _getch();
    return (c == 0 || c == 224) ? 256 + _getch() : c;
}
