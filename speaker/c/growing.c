/* A byte stream over a file that is still being written. Windows takes a short read for the end or stumbles
 * over it, so each read is filled, also where the stream has no end. A read past what is there waits a little for it;
 * the player asks `bl_growing_ready` first, so that such waits stay rare. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <stdlib.h>
#include "growing.h"

/* Media Foundation's queue for work that may take a while; older headers leave the name out. */
#ifndef MFASYNCCALLBACK_QUEUE_LONG_FUNCTION
#define MFASYNCCALLBACK_QUEUE_LONG_FUNCTION 0x00000007
#endif

#define NAP_MS 5
#define PATIENCE_MS 5000

struct Growing {
    IMFByteStream stream; /* first, so that one is the other */
    LONG refs;
    HANDLE file;
    int64_t total;
    volatile LONG64 at;
    volatile LONG over;
    IMFAttributes *notes;
};

/* A read that goes on in the background. */
typedef struct {
    IMFAsyncCallback call; /* first, as above */
    LONG refs;
    Growing *g;
    BYTE *to;
    ULONG want, got;
    int64_t at;
    HRESULT hr;
    IMFAsyncResult *told;
} Op;

int64_t bl_growing_size(Growing *g) {
    LARGE_INTEGER n;
    return GetFileSizeEx(g->file, &n) ? n.QuadPart : 0;
}

static int is_whole(Growing *g) { return g->over || (g->total > 0 && bl_growing_size(g) >= g->total); }

int bl_growing_ready(Growing *g, int64_t margin) { return is_whole(g) || bl_growing_size(g) - g->at >= margin; }

void bl_growing_over(Growing *g) { InterlockedExchange(&g->over, 1); }

IMFByteStream *bl_growing_stream(Growing *g) { return &g->stream; }

static HRESULT read_at(Growing *g, int64_t at, BYTE *to, ULONG want, ULONG *got) {
    *got = 0;
    for (DWORD waited = 0; !is_whole(g) && bl_growing_size(g) < at + (int64_t)want; waited += NAP_MS) {
        if (waited >= PATIENCE_MS) return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        Sleep(NAP_MS);
    }
    OVERLAPPED where = {0};
    where.Offset = (DWORD)at;
    where.OffsetHigh = (DWORD)(at >> 32);
    DWORD n = 0;
    if (!ReadFile(g->file, to, want, &n, &where) && GetLastError() != ERROR_HANDLE_EOF) return HRESULT_FROM_WIN32(GetLastError());
    *got = n;
    return S_OK;
}

/* ---- the stream ---- */

static HRESULT STDMETHODCALLTYPE s_query(IMFByteStream *s, REFIID id, void **out) {
    Growing *g = (Growing *)s;
    if (!out) return E_POINTER;
    if (IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_IMFByteStream)) {
        InterlockedIncrement(&g->refs);
        *out = s;
        return S_OK;
    }
    if (IsEqualIID(id, &IID_IMFAttributes)) return IMFAttributes_QueryInterface(g->notes, id, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE s_hold(IMFByteStream *s) { return (ULONG)InterlockedIncrement(&((Growing *)s)->refs); }

static ULONG STDMETHODCALLTYPE s_drop(IMFByteStream *s) {
    Growing *g = (Growing *)s;
    LONG left = InterlockedDecrement(&g->refs);
    if (left == 0) {
        if (g->notes) IMFAttributes_Release(g->notes);
        CloseHandle(g->file);
        free(g);
    }
    return (ULONG)left;
}

static HRESULT STDMETHODCALLTYPE s_abilities(IMFByteStream *s, DWORD *out) {
    Growing *g = (Growing *)s;
    /* Windows opens MP3 and AAC only from streams that say they can go back, even where it never does. */
    *out = MFBYTESTREAM_IS_READABLE | MFBYTESTREAM_IS_SEEKABLE;
    if (!is_whole(g)) *out |= MFBYTESTREAM_IS_PARTIALLY_DOWNLOADED;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE s_length(IMFByteStream *s, QWORD *out) {
    Growing *g = (Growing *)s;
    *out = g->total > 0 ? (QWORD)g->total : g->over ? (QWORD)bl_growing_size(g) : (QWORD)-1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE s_place(IMFByteStream *s, QWORD *out) { *out = (QWORD)((Growing *)s)->at; return S_OK; }

static HRESULT STDMETHODCALLTYPE s_go(IMFByteStream *s, QWORD to) { InterlockedExchange64(&((Growing *)s)->at, (LONG64)to); return S_OK; }

static HRESULT STDMETHODCALLTYPE s_is_end(IMFByteStream *s, BOOL *out) {
    Growing *g = (Growing *)s;
    *out = is_whole(g) && g->at >= bl_growing_size(g);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE s_read(IMFByteStream *s, BYTE *to, ULONG want, ULONG *got) {
    Growing *g = (Growing *)s;
    ULONG n = 0;
    HRESULT hr = read_at(g, g->at, to, want, &n);
    if (SUCCEEDED(hr)) InterlockedAdd64(&g->at, n);
    if (got) *got = n;
    return hr;
}

static HRESULT STDMETHODCALLTYPE s_seek(IMFByteStream *s, MFBYTESTREAM_SEEK_ORIGIN from, LONGLONG by, DWORD flags, QWORD *now) {
    Growing *g = (Growing *)s;
    (void)flags;
    int64_t to = from == msoBegin ? by : g->at + by;
    if (to < 0) return E_INVALIDARG;
    InterlockedExchange64(&g->at, to);
    if (now) *now = (QWORD)to;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE s_no_length(IMFByteStream *s, QWORD n) { (void)s; (void)n; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE s_no_write(IMFByteStream *s, const BYTE *b, ULONG n, ULONG *w) { (void)s; (void)b; (void)n; (void)w; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE s_no_begin(IMFByteStream *s, const BYTE *b, ULONG n, IMFAsyncCallback *c, IUnknown *u) { (void)s; (void)b; (void)n; (void)c; (void)u; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE s_no_end(IMFByteStream *s, IMFAsyncResult *r, ULONG *w) { (void)s; (void)r; (void)w; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE s_nothing(IMFByteStream *s) { (void)s; return S_OK; }

/* ---- a read in the background ---- */

static HRESULT STDMETHODCALLTYPE o_query(IMFAsyncCallback *c, REFIID id, void **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualIID(id, &IID_IUnknown) && !IsEqualIID(id, &IID_IMFAsyncCallback)) return E_NOINTERFACE;
    InterlockedIncrement(&((Op *)c)->refs);
    *out = c;
    return S_OK;
}

static ULONG STDMETHODCALLTYPE o_hold(IMFAsyncCallback *c) { return (ULONG)InterlockedIncrement(&((Op *)c)->refs); }

static ULONG STDMETHODCALLTYPE o_drop(IMFAsyncCallback *c) {
    Op *o = (Op *)c;
    LONG left = InterlockedDecrement(&o->refs);
    if (left == 0) {
        s_drop(&o->g->stream);
        free(o);
    }
    return (ULONG)left;
}

static HRESULT STDMETHODCALLTYPE o_how(IMFAsyncCallback *c, DWORD *flags, DWORD *queue) { (void)c; (void)flags; (void)queue; return E_NOTIMPL; }

static HRESULT STDMETHODCALLTYPE o_run(IMFAsyncCallback *c, IMFAsyncResult *r) {
    Op *o = (Op *)c;
    (void)r;
    o->hr = read_at(o->g, o->at, o->to, o->want, &o->got);
    if (SUCCEEDED(o->hr)) InterlockedExchange64(&o->g->at, o->at + o->got);
    IMFAsyncResult *told = o->told;
    o->told = NULL; /* it holds this read, and this read it */
    IMFAsyncResult_SetStatus(told, o->hr);
    MFInvokeCallback(told);
    IMFAsyncResult_Release(told);
    return S_OK;
}

static IMFAsyncCallbackVtbl op_calls = {o_query, o_hold, o_drop, o_how, o_run};

static HRESULT STDMETHODCALLTYPE s_begin(IMFByteStream *s, BYTE *to, ULONG want, IMFAsyncCallback *done, IUnknown *state) {
    Op *o = calloc(1, sizeof *o);
    if (!o) return E_OUTOFMEMORY;
    o->call.lpVtbl = &op_calls;
    o->refs = 1;
    o->g = (Growing *)s;
    s_hold(s);
    o->to = to;
    o->want = want;
    o->at = o->g->at;
    HRESULT hr = MFCreateAsyncResult((IUnknown *)&o->call, done, state, &o->told);
    if (SUCCEEDED(hr)) {
        hr = MFPutWorkItem(MFASYNCCALLBACK_QUEUE_LONG_FUNCTION, &o->call, NULL);
        if (FAILED(hr)) { IMFAsyncResult_Release(o->told); }
    }
    o_drop(&o->call);
    return hr;
}

static HRESULT STDMETHODCALLTYPE s_end(IMFByteStream *s, IMFAsyncResult *r, ULONG *got) {
    (void)s;
    IUnknown *u = NULL;
    HRESULT hr = IMFAsyncResult_GetObject(r, &u);
    if (FAILED(hr)) return hr;
    Op *o = (Op *)u;
    if (got) *got = o->got;
    hr = o->hr;
    IUnknown_Release(u);
    return hr;
}

static IMFByteStreamVtbl stream_calls = {
    s_query, s_hold, s_drop, s_abilities, s_length, s_no_length, s_place, s_go, s_is_end,
    s_read, s_begin, s_end, s_no_write, s_no_begin, s_no_end, s_seek, s_nothing, s_nothing,
};

HRESULT bl_growing_open(const WCHAR *path, int64_t total, const WCHAR *mime, Growing **out) {
    Growing *g = calloc(1, sizeof *g);
    if (!g) return E_OUTOFMEMORY;
    g->stream.lpVtbl = &stream_calls;
    g->refs = 1;
    g->total = total;
    g->file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g->file == INVALID_HANDLE_VALUE) {
        HRESULT hr = HRESULT_FROM_WIN32(GetLastError());
        free(g);
        return hr;
    }
    HRESULT hr = MFCreateAttributes(&g->notes, 1);
    if (SUCCEEDED(hr)) hr = IMFAttributes_SetString(g->notes, &MF_BYTESTREAM_CONTENT_TYPE, mime);
    if (FAILED(hr)) { s_drop(&g->stream); return hr; }
    *out = g;
    return S_OK;
}

void bl_growing_release(Growing *g) { s_drop(&g->stream); }
