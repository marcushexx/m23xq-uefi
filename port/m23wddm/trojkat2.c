// The two triangles again, but asked for the way every Windows program does it: through the graphics kernel (D3DKMT*), with memory handed out by Windows. Result in C:\m23wddm\trojkat.txt
#include <windows.h>
typedef LONG NTSTATUS;
#include <d3dkmthk.h>
#include "umd.h"
#include "frame.h"
int _fltused = 1;
void *memcpy (void *d, const void *s, size_t n) { volatile char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset (void *d, int c, size_t n) { volatile char *a = d; while (n--) *a++ = (char)c; return d; }
static BOOL Quit; static unsigned Img[FN * FN];
#define A_SIZE 0x10C000u        // shaders, corners and picture: offsets as in the scene, counted from F_SH
static D3DKMT_HANDLE Ad, Dev, Ctx, Al; static void *Cb; static UINT Cn, Ln, Pn; static D3DDDI_ALLOCATIONLIST *Lp; static D3DDDI_PATCHLOCATIONLIST *Pp; static const char *Where = "";
static BOOL Ok (NTSTATUS s, const char *w) { static char b[80]; if (s >= 0) return TRUE; wsprintfA (b, "%s %x", w, s); Where = b; return FALSE; }
static unsigned Base;      // pictures the driver had finished before this program
static BOOL Info (D3DKMT_HANDLE a, m23_info_t *o) { D3DKMT_QUERYADAPTERINFO q = {0}; q.hAdapter = a; q.Type = KMTQAITYPE_UMDRIVERPRIVATE; q.pPrivateDriverData = o; q.PrivateDriverDataSize = sizeof *o; o->magic = 0; return D3DKMTQueryAdapterInfo (&q) >= 0 && o->magic == M23_MAGIC; }
static void Fill (unsigned vid);
static BOOL Open (void)
{
    static D3DKMT_ADAPTERINFO l[16]; D3DKMT_ENUMADAPTERS2 e = {0}; m23_info_t o; UINT i; D3DKMT_CREATEDEVICE d = {0}; D3DKMT_CREATECONTEXT c = {0}; D3DKMT_CREATEALLOCATION a = {0}; D3DDDI_ALLOCATIONINFO ai = {0}; m23_alloc_t p = { M23_MAGIC, A_SIZE };
    e.NumAdapters = 16; e.pAdapters = l; if (!Ok (D3DKMTEnumAdapters2 (&e), "lista kart")) return FALSE;
    for (i = 0; i < e.NumAdapters; i++) if (Info (l[i].hAdapter, &o)) Ad = l[i].hAdapter;
    if (!Ad) { Where = "Windows nie pokazuje karty Adreno 619"; return FALSE; }
    for (i = 0; Info (Ad, &o) && !o.live && i < 45; i++) Sleep (1000);
    if (!o.live) { Where = "GPU sie nie wlaczylo"; return FALSE; }
    Base = o.done; d.hAdapter = Ad; if (!Ok (D3DKMTCreateDevice (&d), "urzadzenie")) return FALSE; Dev = d.hDevice;
    c.hDevice = Dev; c.EngineAffinity = 1; c.ClientHint = D3DKMT_CLIENTHINT_UNKNOWN; if (!Ok (D3DKMTCreateContext (&c), "kontekst")) return FALSE;
    Ctx = c.hContext; Cb = c.pCommandBuffer; Cn = c.CommandBufferSize; Lp = c.pAllocationList; Ln = c.AllocationListSize; Pp = c.pPatchLocationList; Pn = c.PatchLocationListSize;
    Fill (o.vid);
    ai.pPrivateDriverData = &p; ai.PrivateDriverDataSize = sizeof p; a.hDevice = Dev; a.NumAllocations = 1; a.pAllocationInfo = &ai;
    if (!Ok (D3DKMTCreateAllocation (&a), "pamiec")) return FALSE; Al = ai.hAllocation; return TRUE;
}
static BOOL Resident (D3DKMT_HANDLE al)      // WDDM 2: the program itself asks for its memory to stay on the card, else Render is refused (dxgmms2 22631 +0x79e18). Older drivers have no paging queue.
{
    D3DKMT_CREATEPAGINGQUEUE q = {0}; D3DDDI_MAKERESIDENT m = {0}; NTSTATUS st; volatile UINT64 *f; int i;
    q.hDevice = Dev; q.Priority = D3DDDI_PAGINGQUEUE_PRIORITY_NORMAL; if (!Ok (D3DKMTCreatePagingQueue (&q), "kolejka pamieci")) return FALSE;
    m.hPagingQueue = q.hPagingQueue; m.NumAllocations = 1; m.AllocationList = &al; st = D3DKMTMakeResident (&m); if (!Ok (st, "pamiec na karcie")) return FALSE;
    if (st != 0x103) return TRUE;       // STATUS_PENDING: done when the fence gets there
    f = q.FenceValueCPUVirtualAddress; for (i = 0; *f < m.PagingFenceValue && i < 1000; i++) Sleep (5);
    if (*f < m.PagingFenceValue) { Where = "pamiec na karcie: brak odpowiedzi"; return FALSE; }
    return TRUE;
}
static unsigned Big;     // MB of extra memory that kept what was written to it, 0 = the attempt failed
static void Fill (unsigned vid)       // takes three quarters of the card's memory before the picture, so that the picture has to go somewhere else than the first 2 MB
{
    D3DKMT_CREATEALLOCATION a = {0}; D3DDDI_ALLOCATIONINFO ai = {0}; m23_alloc_t p = { M23_MAGIC, vid / 4 * 3 }; D3DKMT_LOCK2 l = {0}; D3DKMT_UNLOCK2 u = {0}; volatile unsigned *w; unsigned i, bad = 0;
    ai.pPrivateDriverData = &p; ai.PrivateDriverDataSize = sizeof p; a.hDevice = Dev; a.NumAllocations = 1; a.pAllocationInfo = &ai;
    if (!Ok (D3DKMTCreateAllocation (&a), "duza pamiec") || !Resident (ai.hAllocation)) return;
    l.hDevice = u.hDevice = Dev; l.hAllocation = u.hAllocation = ai.hAllocation; if (!Ok (D3DKMTLock2 (&l), "dostep do duzej pamieci")) return;
    w = l.pData; for (i = 0; i < p.size / 4; i += 1024) w[i] = i * 2654435761u + 1;
    for (i = 0; i < p.size / 4; i += 1024) bad += w[i] != i * 2654435761u + 1;
    D3DKMTUnlock2 (&u); if (bad) Where = "duza pamiec gubi dane"; else Big = p.size >> 20;
}
static BOOL Ready (unsigned n)      // Lock2 does not wait for the GPU, so ask the driver how many pictures are done
{
    m23_info_t o; int i; for (i = 0; i < 2000; i++) { if (!Info (Ad, &o)) break; if (o.done - Base >= n) return TRUE; Sleep (1); }
    Where = "GPU nie skonczylo obrazka"; return FALSE;
}
static BOOL New;     // memory opened the WDDM 2 way
static BOOL Io (BOOL rd, unsigned off, void *p, DWORD n)      // whole words; waits until the GPU is done with the memory
{
    D3DKMT_LOCK l = {0}; D3DKMT_UNLOCK u = {0}; unsigned *s = p; volatile unsigned *w; DWORD i;
    l.hDevice = Dev; l.hAllocation = Al; if (rd) l.Flags.ReadOnly = 1;
    if (!New && D3DKMTLock (&l) < 0) New = TRUE;
    if (New) { D3DKMT_LOCK2 m = {0}; m.hDevice = Dev; m.hAllocation = Al; if (!Ok (D3DKMTLock2 (&m), "dostep do pamieci")) return FALSE; l.pData = m.pData; l.hAllocation = Al; }
    w = (volatile unsigned *)l.pData + (off - F_SH) / 4; for (i = 0; i < n / 4; i++) if (rd) s[i] = w[i]; else w[i] = s[i];
    if (New) { D3DKMT_UNLOCK2 m = {0}; m.hDevice = Dev; m.hAllocation = Al; return Ok (D3DKMTUnlock2 (&m), "oddanie pamieci"); }
    Al = l.hAllocation; u.hDevice = Dev; u.NumAllocations = 1; u.phAllocations = &Al; return Ok (D3DKMTUnlock (&u), "oddanie pamieci");
}
static BOOL Draw (void)
{
    D3DKMT_RENDER r = {0}; unsigned *c = Cb, i, np = 0;
    if (Cn < F_WORDS * 4 || !Ln || Pn < 32) { Where = "za male bufory"; return FALSE; }
    for (i = 0; i < F_WORDS; i++)
    {
        unsigned v = i < sizeof FILL / 4 ? FILL[i] : i < (sizeof FILL + sizeof TRI1) / 4 ? TRI1[i - sizeof FILL / 4] : TRI2[i - (sizeof FILL + sizeof TRI1) / 4];
        c[i] = v; if (v - (M23_IOVA + F_SH) >= A_SIZE) continue;
        if (np == 32) { Where = "za duzo adresow"; return FALSE; }
        memset (&Pp[np], 0, sizeof *Pp); Pp[np].PatchOffset = 4 * i; Pp[np++].AllocationOffset = v - (M23_IOVA + F_SH); c[i] = 0;
    }
    memset (Lp, 0, sizeof *Lp); Lp->hAllocation = Al; Lp->WriteOperation = 1;
    r.hContext = Ctx; r.CommandLength = F_WORDS * 4; r.AllocationCount = 1; r.PatchLocationCount = np; r.NewCommandBufferSize = Cn; r.NewAllocationListSize = Ln; r.NewPatchLocationListSize = Pn;
    if (!Ok (D3DKMTRender (&r), "rysowanie")) return FALSE;
    Cb = r.pNewCommandBuffer; Cn = r.NewCommandBufferSize; Lp = r.pNewAllocationList; Ln = r.NewAllocationListSize; Pp = r.pNewPatchLocationList; Pn = r.NewPatchLocationListSize; return TRUE;
}
static LRESULT CALLBACK Win (HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_CLOSE || (m == WM_KEYDOWN && a == VK_ESCAPE)) { Quit = TRUE; return 0; }
    return DefWindowProcW (w, m, a, b);
}
static void End (const char *s)
{
    DWORD n; HANDLE h = CreateFileW (L"C:\\m23wddm\\trojkat.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (h != INVALID_HANDLE_VALUE) { WriteFile (h, s, lstrlenA (s), &n, 0); CloseHandle (h); }
}
void Main (void)
{
    WNDCLASSW c = {0}; HWND w; MSG m; HDC dc; float v[24]; unsigned t, bad = 0, checked = 0, hung = 0; m23_info_t inf = {0}; char s[400]; wchar_t ti[120];
    struct { BITMAPINFOHEADER h; DWORD mask[3]; } bi = { { sizeof (BITMAPINFOHEADER), FN, -FN, 1, 32, BI_BITFIELDS }, { 0xFF, 0xFF00, 0xFF0000 } }; ULONGLONG t0, tl; unsigned fl = 0, fps10 = 0; RECT r = { 0, 0, FN, FN };
    if (!Open () || !Resident (Al) || !Io (0, F_SH, (void *)VS, sizeof VS) || !Io (0, F_SH + 0x100, (void *)PS1, sizeof PS1) || !Io (0, F_SH + 0x200, (void *)PS2, sizeof PS2)) { wsprintfA (s, "M23_TROJKAT_BLAD %s\r\n", Where); End (s); ExitProcess (1); }
    c.lpfnWndProc = Win; c.hInstance = GetModuleHandleW (0); c.lpszClassName = L"M23WDDM"; c.hCursor = LoadCursorW (0, (LPCWSTR)IDC_ARROW); RegisterClassW (&c);
    AdjustWindowRect (&r, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), FALSE);
    w = CreateWindowExW (WS_EX_TOPMOST, L"M23WDDM", L"Adreno 619", (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX)) | WS_VISIBLE, 40, 160, r.right - r.left, r.bottom - r.top, 0, 0, c.hInstance, 0);
    dc = GetDC (w); t0 = tl = GetTickCount64 ();
    for (t = 0; !Quit; t++)
    {
        while (PeekMessageW (&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageW (&m); }
        frame (t, v);
        if (!Io (0, F_SH + 0x300, v, 48) || !Io (0, F_SH + 0x340, v + 12, 48) || !Draw () || !Ready (t + 1) || !Io (1, F_IMG, Img, sizeof Img)) { hung = 1; break; }
        if (t < 100 || t % 60 == 0) { bad += check (Img, v); checked++; }
        SetDIBitsToDevice (dc, 0, 0, FN, FN, 0, 0, 0, FN, Img, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        fl++;
        if (GetTickCount64 () - tl >= 1000)
        {
            fps10 = (unsigned)(fl * 10000ull / (GetTickCount64 () - tl)); fl = 0; tl = GetTickCount64 ();
            wsprintfW (ti, L"Adreno 619 przez Windows: %u,%u kl/s, zle %u", fps10 / 10, fps10 % 10, bad); SetWindowTextW (w, ti);
            wsprintfA (s, "klatki=%u sprawdzone=%u zle_piksele=%u klatek_na_s=%u.%u trwa\r\n", t + 1, checked, bad, fps10 / 10, fps10 % 10); End (s);
        }
        Sleep (5);          // leaves the processor time for Windows
    }
    Info (Ad, &inf); hung |= inf.done - Base < t;
    wsprintfA (s, "klatki=%u sprawdzone=%u zle_piksele=%u klatek_na_s=%u.%u czas_s=%u gpu_skonczylo=%u %s\r\npamiec_karty_MB=%u proba_MB=%u obraz_na_MB=%u\r\n%s\r\n", t, checked, bad, fps10 / 10, fps10 % 10, (unsigned)((GetTickCount64 () - t0) / 1000), inf.done, Where, inf.vid >> 20, Big, inf.at >> 20,
        hung ? "M23_TROJKAT_STOP" : bad || !t ? "M23_TROJKAT_ZLE" : "M23_TROJKAT_OK");
    End (s); ExitProcess (hung || bad);
}
