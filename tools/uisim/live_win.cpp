// uisim --live: arayuzu Windows penceresinde canli calistirir (fare = dokunmatik).
// Sadece Win32 GDI; ek kutuphane yok. Ekran 2x buyutulur.
#ifdef _WIN32
#include "live_win.h"

#include <windows.h>

namespace {
HWND g_wnd = nullptr;
int g_w = 0, g_h = 0, g_scale = 2;
const uint16_t* g_fb = nullptr;
LiveInput g_in;
bool g_quit = false;

LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_LBUTTONDOWN:
            SetCapture(h);
            g_in.pressed = true;
            [[fallthrough]];
        case WM_MOUSEMOVE: {
            int x = static_cast<short>(LOWORD(lp)) / g_scale;
            int y = static_cast<short>(HIWORD(lp)) / g_scale;
            g_in.x = x < 0 ? 0 : (x >= g_w ? g_w - 1 : x);
            g_in.y = y < 0 ? 0 : (y >= g_h ? g_h - 1 : y);
            return 0;
        }
        case WM_LBUTTONUP:
            ReleaseCapture();
            g_in.pressed = false;
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) g_quit = true;
            if (wp == 'S') g_in.screenshot = true;
            if (wp == '1' || wp == '2') {
                g_scale = static_cast<int>(wp - '0') + 1;  // 1 -> 2x, 2 -> 3x
                RECT r = {0, 0, g_w * g_scale, g_h * g_scale};
                AdjustWindowRect(&r, GetWindowLong(h, GWL_STYLE), FALSE);
                SetWindowPos(h, nullptr, 0, 0, r.right - r.left, r.bottom - r.top,
                             SWP_NOMOVE | SWP_NOZORDER);
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            if (g_fb) {
                struct {
                    BITMAPINFOHEADER h;
                    DWORD masks[3];
                } bi = {};
                bi.h.biSize = sizeof(BITMAPINFOHEADER);
                bi.h.biWidth = g_w;
                bi.h.biHeight = -g_h;  // ustten asagi
                bi.h.biPlanes = 1;
                bi.h.biBitCount = 16;
                bi.h.biCompression = BI_BITFIELDS;
                bi.masks[0] = 0xF800;
                bi.masks[1] = 0x07E0;
                bi.masks[2] = 0x001F;
                SetStretchBltMode(dc, COLORONCOLOR);
                StretchDIBits(dc, 0, 0, g_w * g_scale, g_h * g_scale, 0, 0, g_w, g_h, g_fb,
                              reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, SRCCOPY);
            }
            EndPaint(h, &ps);
            return 0;
        }
        case WM_CLOSE:
            g_quit = true;
            return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
}  // namespace

bool liveOpen(int w, int h, const uint16_t* fb) {
    g_w = w;
    g_h = h;
    g_fb = fb;
    WNDCLASSA wc = {};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "MixNProSim";
    RegisterClassA(&wc);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = {0, 0, w * g_scale, h * g_scale};
    AdjustWindowRect(&r, style, FALSE);
    g_wnd = CreateWindowA(wc.lpszClassName, "MixN Pro - 320x480 (Esc cik, S ekran goruntusu, 1/2 boyut)",
                          style | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left,
                          r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    return g_wnd != nullptr;
}

bool livePump(LiveInput& in) {
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    in = g_in;
    g_in.screenshot = false;
    return !g_quit;
}

void livePresent() { InvalidateRect(g_wnd, nullptr, FALSE); }

uint32_t liveNowMs() { return static_cast<uint32_t>(GetTickCount64()); }
void liveSleep(uint32_t ms) { Sleep(ms); }
#endif
