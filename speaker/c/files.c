/* Reads any sound file that Windows can decode (MP3, AAC, FLAC, ALAC, WAV, WMA) as 48 kHz stereo
 * floats, with Media Foundation's source reader. A handle belongs to the thread that made it. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "growing.h"

#define RATE 48000
#define CHANNELS 2
#define FRAME (CHANNELS * sizeof(float))
#define TICKS 10000000LL
#define MAX_PATH_BYTES 32000
#define FAILED_CALL (-1)
#define SOUND ((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM)

/* `held` is what was decoded and not yet taken; frames before `from` are dropped after a jump. */
typedef struct { IMFSourceReader *reader; Growing *growing; float *held; size_t frames, at, room; int64_t from; int jumped, over; } File;

static WCHAR *wide(const uint8_t *path, size_t len) {
    if (len == 0 || len > MAX_PATH_BYTES) return NULL;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path, (int)len, NULL, 0);
    WCHAR *w = n > 0 ? calloc((size_t)n + 1, sizeof *w) : NULL;
    if (w) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path, (int)len, w, n);
    return w;
}

static HRESULT open_reader(const WCHAR *path, IMFSourceReader **out) {
    IMFByteStream *bytes = NULL;
    HRESULT hr = MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, path, &bytes);
    if (FAILED(hr)) return hr;
    hr = MFCreateSourceReaderFromByteStream(bytes, NULL, out);
    IMFByteStream_Release(bytes);
    return hr;
}

/* Asks for the sound we play; the reader adds the decoder and any conversion. */
static HRESULT choose(IMFSourceReader *r) {
    IMFMediaType *t = NULL;
    HRESULT hr = IMFSourceReader_SetStreamSelection(r, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
    if (SUCCEEDED(hr)) hr = IMFSourceReader_SetStreamSelection(r, SOUND, TRUE);
    if (SUCCEEDED(hr)) hr = MFCreateMediaType(&t);
    if (FAILED(hr)) return hr;
    IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &MFAudioFormat_Float);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_SAMPLES_PER_SECOND, RATE);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, CHANNELS);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_BITS_PER_SAMPLE, 32);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_BLOCK_ALIGNMENT, FRAME);
    IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, RATE * FRAME);
    hr = IMFSourceReader_SetCurrentMediaType(r, SOUND, NULL, t);
    IMFMediaType_Release(t);
    return hr;
}

void bl_file_close(File *f) {
    if (f->growing) bl_growing_over(f->growing);
    if (f->reader) IMFSourceReader_Release(f->reader);
    if (f->growing) bl_growing_release(f->growing);
    free(f->held);
    free(f);
    MFShutdown();
    CoUninitialize();
}

/* What Windows calls each kind of file that can be played while it arrives. */
static const WCHAR *mime_of(int32_t kind) {
    return kind == 0 ? L"audio/mpeg" : kind == 1 ? L"audio/flac" : NULL;
}

static HRESULT open_growing(File *f, const WCHAR *path, int64_t total, int32_t kind) {
    const WCHAR *mime = mime_of(kind);
    if (!mime || total < 0) return E_INVALIDARG;
    HRESULT hr = bl_growing_open(path, total, mime, &f->growing);
    return FAILED(hr) ? hr : MFCreateSourceReaderFromByteStream(bl_growing_stream(f->growing), NULL, &f->reader);
}

static File *open_any(const uint8_t *path, size_t len, int is_growing, int64_t total, int32_t kind) {
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return NULL;
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) { CoUninitialize(); return NULL; }
    File *f = calloc(1, sizeof *f);
    if (!f) { MFShutdown(); CoUninitialize(); return NULL; }
    WCHAR *w = wide(path, len);
    HRESULT hr = !w ? E_INVALIDARG : is_growing ? open_growing(f, w, total, kind) : open_reader(w, &f->reader);
    free(w);
    if (SUCCEEDED(hr)) hr = choose(f->reader);
    if (FAILED(hr)) { bl_file_close(f); return NULL; }
    return f;
}

/* NULL when the file cannot be opened or Windows cannot decode it. `path` is UTF-8. */
File *bl_file_open(const uint8_t *path, size_t len) { return open_any(path, len, 0, 0, 0); }

/* The same for a file that is still being written. `total` is its size in the end, 0 when it has none, and
 * `kind` is 0 for MP3 and 1 for FLAC. Windows wants AAC by the quarter megabyte, too much to wait for. */
File *bl_file_open_growing(const uint8_t *path, size_t len, int64_t total, int32_t kind) { return open_any(path, len, 1, total, kind); }

/* Whether the next read finds `margin` bytes there, or all there will be. */
int32_t bl_file_ready(File *f, int64_t margin) { return !f->growing || bl_growing_ready(f->growing, margin); }

int64_t bl_file_arrived(File *f) { return f->growing ? bl_growing_size(f->growing) : 0; }

/* Nothing more will be written to a growing file. */
void bl_file_over(File *f) { if (f->growing) bl_growing_over(f->growing); }

/* How long the file plays in milliseconds, 0 when it does not say. */
int64_t bl_file_length(File *f) {
    PROPVARIANT v;
    PropVariantInit(&v);
    int64_t ms = 0;
    if (SUCCEEDED(IMFSourceReader_GetPresentationAttribute(f->reader, (DWORD)MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &v)) && v.vt == VT_UI8)
        ms = (int64_t)(v.uhVal.QuadPart / (TICKS / 1000));
    PropVariantClear(&v);
    return ms;
}

/* Goes to a place in the file; 0 when that worked. */
int32_t bl_file_seek(File *f, int64_t ms) {
    PROPVARIANT v;
    PropVariantInit(&v);
    v.vt = VT_I8;
    v.hVal.QuadPart = ms * (TICKS / 1000);
    if (FAILED(IMFSourceReader_SetCurrentPosition(f->reader, &GUID_NULL, &v))) return FAILED_CALL;
    f->from = ms * RATE / 1000;
    f->frames = f->at = 0;
    f->jumped = 1;
    f->over = 0;
    return 0;
}

/* Keeps one decoded sample, less what lies before the place that was jumped to. */
static int keep(File *f, IMFSample *s, int64_t time) {
    IMFMediaBuffer *buf = NULL;
    BYTE *from = NULL;
    DWORD len = 0;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(s, &buf))) return 0;
    int ok = SUCCEEDED(IMFMediaBuffer_Lock(buf, &from, NULL, &len));
    if (ok) {
        size_t frames = len / FRAME, drop = 0;
        int64_t start = (time * RATE + TICKS / 2) / TICKS;
        if (f->jumped && start < f->from) drop = (size_t)(f->from - start) < frames ? (size_t)(f->from - start) : frames;
        if (drop < frames) f->jumped = 0;
        frames -= drop;
        if (frames > f->room) {
            float *more = realloc(f->held, frames * FRAME);
            if (more) { f->held = more; f->room = frames; } else ok = 0;
        }
        if (ok) { memcpy(f->held, from + drop * FRAME, frames * FRAME); f->frames = frames; f->at = 0; }
        IMFMediaBuffer_Unlock(buf);
    }
    IMFMediaBuffer_Release(buf);
    return ok;
}

/* Copies up to `room` floats; answers how many, 0 at the end, or a negative number. */
int64_t bl_file_read(File *f, float *out, size_t room) {
    while (f->at == f->frames) {
        if (f->over) return 0;
        DWORD flags = 0;
        LONGLONG time = 0;
        IMFSample *s = NULL;
        if (FAILED(IMFSourceReader_ReadSample(f->reader, SOUND, 0, NULL, &flags, &time, &s))) return FAILED_CALL;
        if (flags & MF_SOURCE_READERF_ERROR) { if (s) IMFSample_Release(s); return FAILED_CALL; }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) f->over = 1;
        int ok = !s || keep(f, s, time);
        if (s) IMFSample_Release(s);
        if (!ok) return FAILED_CALL;
    }
    size_t n = f->frames - f->at < room / CHANNELS ? f->frames - f->at : room / CHANNELS;
    memcpy(out, f->held + f->at * CHANNELS, n * FRAME);
    f->at += n;
    return (int64_t)(n * CHANNELS);
}
