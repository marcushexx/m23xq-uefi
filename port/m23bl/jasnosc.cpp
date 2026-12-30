// The brightness window: a big slider for a finger. "jasnosc.exe 40" sets 40% and ends. "jasnosc.exe /okno" shows the window without the driver (PC check).
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include "ioctl.h"
static HANDLE H; static int P = 60; static bool Down; static int U = 96;
static int S (int v) { return MulDiv (v, U, 96); }
static bool Set (int p, int keep) { DWORD in[2] = { (DWORD)p, (DWORD)keep }, n; return H == INVALID_HANDLE_VALUE || DeviceIoControl (H, M23BL_SET, in, 8, 0, 0, &n, 0); }
static void Bar (HWND w, RECT *r) { GetClientRect (w, r); r->left += S (28); r->right -= S (28); r->top = S (70); r->bottom = S (106); }
static void Move (HWND w, int x, int keep) { RECT r; Bar (w, &r); int p = (x - r.left) * 100 / (r.right - r.left); P = p < 1 ? 1 : p > 100 ? 100 : p; Set (P, keep); InvalidateRect (w, 0, 0); }
static LRESULT CALLBACK Proc (HWND w, UINT m, WPARAM a, LPARAM l)
{
    switch (m)
    {
    case WM_LBUTTONDOWN: Down = true; SetCapture (w); Move (w, (short)LOWORD (l), 0); return 0;
    case WM_MOUSEMOVE: if (Down) Move (w, (short)LOWORD (l), 0); return 0;
    case WM_LBUTTONUP: if (Down) { Down = false; ReleaseCapture (); Move (w, (short)LOWORD (l), 1); } return 0;
    case WM_CAPTURECHANGED: Down = false; return 0;
    case WM_KEYDOWN: if (a == VK_ESCAPE) DestroyWindow (w); if (a == VK_LEFT || a == VK_RIGHT) { P += a == VK_LEFT ? -5 : 5; P = P < 1 ? 1 : P > 100 ? 100 : P; Set (P, 1); InvalidateRect (w, 0, 0); } return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: case WM_PAINT:
    {
        PAINTSTRUCT q; HDC d = m == WM_PAINT ? BeginPaint (w, &q) : (HDC)a; RECT c, r; GetClientRect (w, &c); HDC g = CreateCompatibleDC (d); HBITMAP b = CreateCompatibleBitmap (d, c.right, c.bottom); HGDIOBJ o = SelectObject (g, b); wchar_t t[40];
        HBRUSH bg = CreateSolidBrush (0x2B2B2B), dark = CreateSolidBrush (0x555555), on = CreateSolidBrush (0xFFC24C), knob = CreateSolidBrush (0xFFFFFF); FillRect (g, &c, bg);
        HFONT f = CreateFont (-S (22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); HGDIOBJ of = SelectObject (g, f); SetTextColor (g, 0xFFFFFF); SetBkMode (g, TRANSPARENT);
        wsprintf (t, L"Jasno\x015B\x0107: %d%%", P); r = c; r.top = S (18); r.left = S (28); DrawText (g, t, -1, &r, DT_SINGLELINE);
        Bar (w, &r); int x = r.left + (r.right - r.left) * P / 100, h = S (12); SelectObject (g, GetStockObject (NULL_PEN));
        SelectObject (g, dark); RoundRect (g, r.left, r.top + h, r.right, r.bottom - h, h, h); SelectObject (g, on); RoundRect (g, r.left, r.top + h, x, r.bottom - h, h, h); SelectObject (g, knob); Ellipse (g, x - S (18), r.top, x + S (18), r.bottom);
        BitBlt (d, 0, 0, c.right, c.bottom, g, 0, 0, SRCCOPY); SelectObject (g, of); SelectObject (g, o); DeleteObject (f); DeleteObject (b); DeleteObject (bg); DeleteObject (dark); DeleteObject (on); DeleteObject (knob); DeleteDC (g); if (m == WM_PAINT) EndPaint (w, &q); return 0;
    }
    case WM_DESTROY: PostQuitMessage (0); return 0;
    }
    return DefWindowProc (w, m, a, l);
}
int WINAPI wWinMain (HINSTANCE i, HINSTANCE, PWSTR, int)
{
    const wchar_t *arg = __argc > 1 ? __wargv[1] : L"";
    bool look = !wcscmp (arg, L"/okno"); DWORD n, v; H = look ? INVALID_HANDLE_VALUE : CreateFile (L"\\\\.\\M23Jasnosc", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    if (!look && H == INVALID_HANDLE_VALUE) { if (!*arg) MessageBox (0, L"Sterownik jasno\x015B" L"ci nie dzia\x0142" L"a. Uruchom jasnosc.cmd.", L"M23", MB_ICONWARNING); return 2; }
    if (*arg && !look) { int p = _wtoi (arg); return p >= 1 && p <= 100 && Set (p, 1) ? 0 : 1; }
    if (!look && DeviceIoControl (H, M23BL_GET, 0, 0, &v, 4, &n, 0)) P = (int)v;
    HWND old = FindWindow (L"M23Jasnosc", 0); if (old) { SetForegroundWindow (old); return 0; }
    SetProcessDpiAwarenessContext (DPI_AWARENESS_CONTEXT_SYSTEM_AWARE); U = GetDpiForSystem (); WNDCLASS c = {}; c.lpfnWndProc = Proc; c.hInstance = i; c.lpszClassName = L"M23Jasnosc"; c.hCursor = LoadCursor (0, IDC_ARROW); RegisterClass (&c);
    RECT wa; SystemParametersInfo (SPI_GETWORKAREA, 0, &wa, 0); int W = S (420), hh = S (170); if (W > wa.right - wa.left) W = wa.right - wa.left;
    HWND w = CreateWindowEx (WS_EX_TOPMOST, L"M23Jasnosc", L"Jasno\x015B\x0107 ekranu", WS_CAPTION | WS_SYSMENU | WS_VISIBLE, wa.left + (wa.right - wa.left - W) / 2, wa.bottom - hh - S (20), W, hh, 0, 0, i, 0); if (!w) return 3;
    MSG m; while (GetMessage (&m, 0, 0, 0) > 0) { TranslateMessage (&m); DispatchMessage (&m); } return 0;
}
