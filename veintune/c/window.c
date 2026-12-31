// The window's own title bar: Veintune draws the three buttons itself, and Windows keeps
// dragging, snapping and resizing. It also eases the mouse wheel, as Lenis does on the web.
#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <math.h>
#include <stdbool.h>

// From pkg/ui's Windows shell (win/ui_win.h).
uint32_t blood_win_set_titlebar(void *hwnd, float height_pt, uint32_t flags, const float *rects, uint32_t count);
#define TITLEBAR_CUSTOM_BUTTONS 0x1u

static HWND g_window;

// The wheel. A notch moves a target, and once per screen refresh the page covers part of what is
// left. All of it runs on the window's thread but `refresh_loop`, which only posts WM_GLIDE.
#define WM_GLIDE (WM_APP + 0x2B1)
#define NOTCH_SCALE 4.0   // pkg/ui scrolls 24 pt a notch; browsers about 100.
#define GLIDE_RATE 7.0    // Lenis's lerp of 0.1 a frame at 60 frames, made independent of the frame rate.
#define GLIDE_MOST 6000.0 // In wheel units, so that a spun wheel cannot run on for seconds.

static HANDLE g_refresh;
static volatile LONG g_gliding, g_posted;
static double g_left, g_part;
static LONGLONG g_then;
static WPARAM g_wheel_keys;
static LPARAM g_wheel_at; // Where the wheel turned: the glide stays with that panel if the pointer leaves it.

static LONGLONG ticks(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

static DWORD WINAPI refresh_loop(LPVOID arg) {
    HWND h = (HWND)arg;
    for (;;) {
        WaitForSingleObject(g_refresh, INFINITE);
        while (InterlockedCompareExchange(&g_gliding, 0, 0)) {
            if (FAILED(DwmFlush())) Sleep(8);
            // One message at a time: a slow frame must not leave a pile of them behind.
            if (!InterlockedExchange(&g_posted, 1) && !PostMessageW(h, WM_GLIDE, 0, 0)) return 0;
        }
    }
}

static bool wants_glide(WPARAM wp) {
    int delta = GET_WHEEL_DELTA_WPARAM(wp);
    // Touchpads send finer steps and already ease them.
    if (delta == 0 || delta % WHEEL_DELTA != 0 || (LOWORD(wp) & (MK_CONTROL | MK_SHIFT))) return false;
    BOOL motion = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &motion, 0);
    return motion != FALSE;
}

static bool glide_start(HWND h, WPARAM wp, LPARAM lp) {
    if (!g_refresh) {
        g_refresh = CreateEventW(NULL, FALSE, FALSE, NULL);
        HANDLE t = g_refresh ? CreateThread(NULL, 0, refresh_loop, h, 0, NULL) : NULL;
        if (!t) {
            if (g_refresh) CloseHandle(g_refresh);
            g_refresh = NULL;
            return false;
        }
        CloseHandle(t);
    }
    double add = GET_WHEEL_DELTA_WPARAM(wp) * NOTCH_SCALE;
    if (g_left * add < 0) g_left = g_part = 0; // Turning back answers at once.
    g_left = fmax(-GLIDE_MOST, fmin(GLIDE_MOST, g_left + add));
    g_wheel_keys = LOWORD(wp);
    g_wheel_at = lp;
    if (!InterlockedExchange(&g_gliding, 1)) {
        g_then = ticks();
        SetEvent(g_refresh);
    }
    return true;
}

static void glide_step(HWND h) {
    InterlockedExchange(&g_posted, 0);
    if (!g_gliding) return;
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    LONGLONG now = ticks();
    double dt = fmin((double)(now - g_then) / (double)hz.QuadPart, 0.05);
    g_then = now;
    double step = fabs(g_left) < 1.0 ? g_left : g_left * (1.0 - exp(-GLIDE_RATE * dt));
    g_left -= step;
    g_part += step;
    int whole = (int)g_part;
    g_part -= whole;
    if (g_left == 0.0) {
        g_part = 0;
        InterlockedExchange(&g_gliding, 0);
    }
    if (whole != 0) {
        DefSubclassProc(h, WM_MOUSEWHEEL, MAKEWPARAM(g_wheel_keys, (short)whole), g_wheel_at);
    }
}

// pkg/ui hands clicks on the button corner to Windows. Taken back as ordinary client
// area, the buttons drawn there get hover and press like any other.
static LRESULT CALLBACK on_message(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    (void)data;
    if (msg == WM_NCHITTEST) {
        LRESULT at = DefSubclassProc(h, msg, wp, lp);
        return at == HTMINBUTTON || at == HTMAXBUTTON || at == HTCLOSE ? HTCLIENT : at;
    }
    if (msg == WM_MOUSEWHEEL && wants_glide(wp) && glide_start(h, wp, lp)) return 0;
    if (msg == WM_GLIDE) {
        glide_step(h);
        return 0;
    }
    // A click takes hold of the page where it is.
    if (msg == WM_LBUTTONDOWN) g_left = 0;
    if (msg == WM_NCDESTROY) {
        InterlockedExchange(&g_gliding, 0);
        RemoveWindowSubclass(h, on_message, id);
        g_window = NULL;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

typedef struct { float height; const float *rects; uint32_t count; HWND found; } Dress;

static BOOL CALLBACK try_window(HWND h, LPARAM arg) {
    Dress *d = (Dress *)arg;
    // It refuses every window that is not pkg/ui's.
    if (!blood_win_set_titlebar(h, d->height, TITLEBAR_CUSTOM_BUTTONS, d->rects, d->count)) return TRUE;
    d->found = h;
    return FALSE;
}

static BOOL CALLBACK first_window(HWND h, LPARAM arg) {
    if (!IsWindowVisible(h)) return TRUE;
    ((Dress *)arg)->found = h;
    return FALSE;
}

// The icon that icon/stamp.py writes into the program, for the taskbar and Alt+Tab.
static void give_icon(HWND h) {
    HMODULE self = GetModuleHandleW(NULL);
    int sizes[2] = {GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CXICON)};
    for (int big = 0; big < 2; big++) {
        HANDLE icon = LoadImageW(self, MAKEINTRESOURCEW(1), IMAGE_ICON, sizes[big], sizes[big], LR_SHARED);
        if (icon) SendMessageW(h, WM_SETICON, (WPARAM)big, (LPARAM)icon);
    }
}

// `rects` holds x, y, w, h for each part of the bar that takes clicks; the rest drags the window.
int32_t veintune_window_dress(float height, const float *rects, size_t len) {
    Dress d = { height, rects, (uint32_t)(len / 4), NULL };
    EnumThreadWindows(GetCurrentThreadId(), try_window, (LPARAM)&d);
    if (!d.found) return 0;
    if (g_window != d.found && !SetWindowSubclass(d.found, on_message, 1, 0)) return 0;
    if (g_window != d.found) give_icon(d.found);
    g_window = d.found;
    return 1;
}

// Width of the client area in points; 0 until the window is there.
float veintune_window_width(void) {
    Dress d = { 0 };
    HWND h = g_window;
    if (!h) {
        EnumThreadWindows(GetCurrentThreadId(), first_window, (LPARAM)&d);
        h = d.found;
    }
    RECT r;
    if (!h || !GetClientRect(h, &r)) return 0.0f;
    return (float)r.right * 96.0f / (float)GetDpiForWindow(h);
}

int32_t veintune_window_zoomed(void) { return g_window && IsZoomed(g_window) ? 1 : 0; }

// 0 minimises, 1 maximises or restores, 2 closes. Posted, so that no window code runs inside a frame.
void veintune_window_act(int32_t what) {
    if (!g_window) return;
    WPARAM order = what == 0 ? SC_MINIMIZE : what == 2 ? SC_CLOSE : IsZoomed(g_window) ? SC_RESTORE : SC_MAXIMIZE;
    PostMessageW(g_window, WM_SYSCOMMAND, order, 0);
}
#else
float veintune_window_width(void) { return 0.0f; }
int32_t veintune_window_dress(float height, const float *rects, size_t len) { (void)height; (void)rects; (void)len; return 1; }
int32_t veintune_window_zoomed(void) { return 0; }
void veintune_window_act(int32_t what) { (void)what; }
#endif
