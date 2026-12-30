// Demo program: two triangles drawn by the M23's GPU through \\.\M23GPU, 512x512, until the window is closed. Result in C:\m23gpu7\trojkat.txt
#include <windows.h>
#include "frame.h"
int _fltused = 1;
void *memcpy (void *d, const void *s, size_t n) { volatile char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset (void *d, int c, size_t n) { volatile char *a = d; while (n--) *a++ = (char)c; return d; }
static HANDLE Gpu; static BOOL Quit; static unsigned Img[FN * FN];
static BOOL Io (BOOL rd, unsigned off, void *p, DWORD n) { OVERLAPPED o = {0}; DWORD k = 0; o.Offset = off; return (rd ? ReadFile (Gpu, p, n, &k, &o) : WriteFile (Gpu, p, n, &k, &o)) && k == n; }
static LRESULT CALLBACK Win (HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_CLOSE || (m == WM_KEYDOWN && a == VK_ESCAPE)) { Quit = TRUE; return 0; }
    return DefWindowProcW (w, m, a, b);
}
static void End (const char *s)
{
    DWORD n; HANDLE h = CreateFileW (L"C:\\m23gpu7\\trojkat.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (h != INVALID_HANDLE_VALUE) { WriteFile (h, s, lstrlenA (s), &n, 0); CloseHandle (h); }
}
void Main (void)
{
    WNDCLASSW c = {0}; HWND w; MSG m; HDC dc; float v[24]; unsigned t, bad = 0, checked = 0, us = 0, hung = 0; m23_submit_t q = { F_CMD, F_WORDS }; m23_done_t d = {0}; DWORD n; char s[200]; wchar_t ti[120];
    struct { BITMAPINFOHEADER h; DWORD mask[3]; } bi = { { sizeof (BITMAPINFOHEADER), FN, -FN, 1, 32, BI_BITFIELDS }, { 0xFF, 0xFF00, 0xFF0000 } }; ULONGLONG t0, tl; unsigned fl = 0, fps10 = 0; RECT r = { 0, 0, FN, FN };
    Gpu = CreateFileW (L"\\\\.\\M23GPU", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
    if (Gpu == INVALID_HANDLE_VALUE) { wsprintfA (s, "M23_TROJKAT_BLAD brak sterownika, kod %u\r\n", GetLastError ()); End (s); ExitProcess (1); }
    if (!Io (0, F_CMD, (void *)FILL, sizeof FILL) || !Io (0, F_CMD + sizeof FILL, (void *)TRI1, sizeof TRI1) || !Io (0, F_CMD + sizeof FILL + sizeof TRI1, (void *)TRI2, sizeof TRI2)
        || !Io (0, F_SH, (void *)VS, sizeof VS) || !Io (0, F_SH + 0x100, (void *)PS1, sizeof PS1) || !Io (0, F_SH + 0x200, (void *)PS2, sizeof PS2)) { End ("M23_TROJKAT_BLAD zapis\r\n"); ExitProcess (1); }
    c.lpfnWndProc = Win; c.hInstance = GetModuleHandleW (0); c.lpszClassName = L"M23GPU"; c.hCursor = LoadCursorW (0, (LPCWSTR)IDC_ARROW); RegisterClassW (&c);
    AdjustWindowRect (&r, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), FALSE);
    w = CreateWindowExW (WS_EX_TOPMOST, L"M23GPU", L"Adreno 619", (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX)) | WS_VISIBLE, 40, 160, r.right - r.left, r.bottom - r.top, 0, 0, c.hInstance, 0);
    dc = GetDC (w); t0 = tl = GetTickCount64 ();
    for (t = 0; !Quit; t++)
    {
        while (PeekMessageW (&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageW (&m); }
        frame (t, v);
        if (!Io (0, F_SH + 0x300, v, 48) || !Io (0, F_SH + 0x340, v + 12, 48) || !DeviceIoControl (Gpu, M23_SUBMIT, &q, sizeof q, &d, sizeof d, &n, 0) || !d.ok || !Io (1, F_IMG, Img, sizeof Img)) { hung = 1; break; }
        us += d.us;
        if (t < 100 || t % 60 == 0) { bad += check (Img, v); checked++; }
        SetDIBitsToDevice (dc, 0, 0, FN, FN, 0, 0, 0, FN, Img, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        fl++;
        if (GetTickCount64 () - tl >= 1000)
        {
            fps10 = (unsigned)(fl * 10000ull / (GetTickCount64 () - tl)); fl = 0; tl = GetTickCount64 ();
            wsprintfW (ti, L"Adreno 619: %u,%u kl/s, GPU %u us, zle %u", fps10 / 10, fps10 % 10, d.us, bad); SetWindowTextW (w, ti);
            wsprintfA (s, "klatki=%u sprawdzone=%u zle_piksele=%u klatek_na_s=%u.%u gpu_us=%u trwa\r\n", t + 1, checked, bad, fps10 / 10, fps10 % 10, d.us); End (s);
        }
        Sleep (5);          // leaves the processor time for Windows
    }
    wsprintfA (s, "klatki=%u sprawdzone=%u zle_piksele=%u klatek_na_s=%u.%u gpu_us=%u czas_s=%u\r\n%s\r\n", t, checked, bad, fps10 / 10, fps10 % 10, t ? us / t : 0, (unsigned)((GetTickCount64 () - t0) / 1000),
        hung ? "M23_TROJKAT_STOP" : bad || !t ? "M23_TROJKAT_ZLE" : "M23_TROJKAT_OK");
    End (s); CloseHandle (Gpu); ExitProcess (hung || bad);
}
