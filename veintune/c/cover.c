// Turns a picture file (JPEG, PNG and whatever else Windows reads) into a square of RGBA pixels.
#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>

#define MOST_BYTES (16u * 1024 * 1024)
#define MOST_SIDE 8192u

// The largest square in the middle. YouTube's 4:3 pictures have black bars, a quarter of the height in all.
static WICRect middle(UINT w, UINT h, int32_t barred) {
    UINT tall = barred ? h * 3 / 4 : h, side = w < tall ? w : tall;
    WICRect r = { (INT)((w - side) / 2), (INT)((h - side) / 2), (INT)side, (INT)side };
    return r;
}

static HRESULT decode(IWICImagingFactory *f, const uint8_t *bytes, size_t len, int32_t barred, uint32_t side, uint8_t *out) {
    IWICStream *stream = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *rgba = NULL;
    IWICBitmapClipper *cut = NULL;
    IWICBitmapScaler *scaled = NULL;
    UINT w = 0, h = 0;
    HRESULT hr = IWICImagingFactory_CreateStream(f, &stream);
    if (SUCCEEDED(hr)) hr = IWICStream_InitializeFromMemory(stream, (BYTE *)bytes, (DWORD)len);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateDecoderFromStream(f, (IStream *)stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder);
    if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameDecode_GetSize(frame, &w, &h);
    if (SUCCEEDED(hr) && (w < 2 || h < 2 || w > MOST_SIDE || h > MOST_SIDE)) hr = E_INVALIDARG;
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateBitmapClipper(f, &cut);
    if (SUCCEEDED(hr)) {
        WICRect r = middle(w, h, barred);
        hr = IWICBitmapClipper_Initialize(cut, (IWICBitmapSource *)frame, &r);
    }
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateBitmapScaler(f, &scaled);
    if (SUCCEEDED(hr)) hr = IWICBitmapScaler_Initialize(scaled, (IWICBitmapSource *)cut, side, side, WICBitmapInterpolationModeFant);
    // Last, because the scaler chooses the order of the colours itself.
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateFormatConverter(f, &rgba);
    if (SUCCEEDED(hr)) hr = IWICFormatConverter_Initialize(rgba, (IWICBitmapSource *)scaled, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr = IWICFormatConverter_CopyPixels(rgba, NULL, side * 4, side * side * 4, out);
    if (rgba) IWICFormatConverter_Release(rgba);
    if (scaled) IWICBitmapScaler_Release(scaled);
    if (cut) IWICBitmapClipper_Release(cut);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (stream) IWICStream_Release(stream);
    return hr;
}

int32_t veintune_cover_reads(void) { return 1; }

// 1 when `out`, which holds `side` by `side` pixels, was filled. Any thread may call it.
int32_t veintune_cover_decode(const uint8_t *bytes, size_t len, int32_t barred, uint32_t side, uint8_t *out, size_t room) {
    if (len == 0 || len > MOST_BYTES || side == 0 || side > 1024 || room != (size_t)side * side * 4) return 0;
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 0;
    IWICImagingFactory *f = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f);
    if (SUCCEEDED(hr)) {
        hr = decode(f, bytes, len, barred, side, out);
        IWICImagingFactory_Release(f);
    }
    CoUninitialize();
    return SUCCEEDED(hr) ? 1 : 0;
}
#else
// There is no decoder here yet, so the drawn covers stay.
int32_t veintune_cover_reads(void) { return 0; }

int32_t veintune_cover_decode(const uint8_t *bytes, size_t len, int32_t barred, uint32_t side, uint8_t *out, size_t room) {
    (void)bytes; (void)len; (void)barred; (void)side; (void)out; (void)room;
    return 0;
}
#endif
