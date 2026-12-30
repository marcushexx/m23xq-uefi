// What Mesa's freedreno asks from Linux' msm kernel driver, answered on Windows by the M23 WDDM driver (m23wddm, version 11 or newer).
// One allocation per process, always seen by the GPU at M23_HEAP_VA; freedreno's buffers are pieces of it. Commands go out as a list of pieces (m23_list_t).
// Built with -DM23_FAKE it needs no card: memory is ordinary memory, and m23_fake_submit takes the place of the GPU.
#include <windows.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "util/vma.h"
#include "util/u_math.h"
#include <xf86drm.h>
#include "drm-uapi/msm_drm.h"
#include <sys/mman.h>
#include "m23_umd.h"
#ifndef M23_FAKE
typedef LONG NTSTATUS;
#include <d3dkmthk.h>
#endif

int m23_open (void); int m23_ready (void); void m23_status (unsigned o[4]);
#define PAGE 4096u
#define MAX_BO 65536
#define FENCES 4096u                      // first page of the heap: +0 the number the GPU writes when a submission is done; then the command that writes it
#define RINGS 64u                         // fence commands in flight, 8 words each, from +256
static pthread_mutex_t Mx = PTHREAD_MUTEX_INITIALIZER;
static struct { uint32_t at, size; } Bo[MAX_BO]; static uint32_t NextBo = 1;
static struct util_vma_heap Vma; static uint8_t *Heap; static uint32_t HeapN, Seq; static int State, Dead;      // State: 0 not tried, 1 card found, -1 no card. The memory is taken by the first buffer (Heap), so that looking at the card costs nothing
static void Log (const char *f, uint32_t v) { char b[160]; snprintf (b, sizeof b, "m23drm: %s %x\n", f, v); OutputDebugStringA (b); if (getenv ("M23_LOG")) fputs (b, stderr); }

#ifdef M23_FAKE
void m23_fake_submit (uint8_t *heap, uint32_t size, const m23_list_t *l); void m23_fake_report (void);
static int CardFind (void) { HeapN = 64u << 20; return !getenv ("M23_RT"); }
static int CardOpen (void) { if (getenv ("M23_FULL")) return 0; Heap = VirtualAlloc (0, HeapN, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); return Heap != 0; }
static int CardRun (const m23_list_t *l) { m23_fake_submit (Heap, HeapN, l); return 1; }
#else
static D3DKMT_HANDLE Ad, Dev, Ctx, Al; static void *Cb; static UINT Cn, Ln, Pn; static D3DDDI_ALLOCATIONLIST *Lp; static D3DDDI_PATCHLOCATIONLIST *Pp;
// Mesa's DLL carries empty D3DKMT* functions of its own (frontends/d3d10umd/D3DKMT.cpp), which would win over the real ones: take those from gdi32 by name
#define KMT(X) X (EnumAdapters2) X (QueryAdapterInfo) X (CreateDevice) X (CreateContext) X (CreateAllocation) X (CreatePagingQueue) X (MakeResident) X (Lock2) X (Render)
#define X(n) static __typeof__ (D3DKMT##n) *P##n;
KMT (X)
#undef X
static int Kmt (void)
{
    HMODULE g = LoadLibraryExA ("gdi32.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); int ok = g != 0;
#define X(n) if (ok) { P##n = (void *)GetProcAddress (g, "D3DKMT" #n); ok = P##n != 0; }
    KMT (X)
#undef X
    return ok;
}
static int Ok (NTSTATUS s, const char *w) { if (s >= 0) return 1; Log (w, (uint32_t)s); return 0; }
static int Info (D3DKMT_HANDLE a, m23_info_t *o) { D3DKMT_QUERYADAPTERINFO q = {0}; q.hAdapter = a; q.Type = KMTQAITYPE_UMDRIVERPRIVATE; q.pPrivateDriverData = o; q.PrivateDriverDataSize = sizeof *o; o->magic = 0; return PQueryAdapterInfo (&q) >= 0 && o->magic == M23_MAGIC; }
static int CardFind (void)
{
    static D3DKMT_ADAPTERINFO l[16]; D3DKMT_ENUMADAPTERS2 e = {0}; m23_info_t o = {0}; UINT i;
    if (!Kmt ()) { Log ("brak funkcji grafiki w Windows", 0); return 0; }
    e.NumAdapters = 16; e.pAdapters = l; if (!Ok (PEnumAdapters2 (&e), "lista kart")) return 0;
    for (i = 0; i < e.NumAdapters; i++) if (Info (l[i].hAdapter, &o)) { Ad = l[i].hAdapter; break; }
    if (!Ad || o.version < 11 || !o.live || o.vid < (8u << 20)) { Log ("karta niegotowa, wersja", o.version); return 0; }
    HeapN = (o.vid / 2) & ~0x1FFFFFu; return 1;                 // half of the card, so two programs fit next to each other
}
static int CardOpen (void)
{
    UINT i; D3DKMT_CREATEDEVICE d = {0}; D3DKMT_CREATECONTEXT c = {0}; D3DKMT_CREATEALLOCATION a = {0}; D3DDDI_ALLOCATIONINFO ai = {0};
    m23_alloc_t p = { M23_MAGIC, 0 }; D3DKMT_CREATEPAGINGQUEUE q = {0}; D3DDDI_MAKERESIDENT m = {0}; D3DKMT_LOCK2 k = {0}; NTSTATUS st;
    d.hAdapter = Ad; if (!Ok (PCreateDevice (&d), "urzadzenie")) return 0; Dev = d.hDevice;
    c.hDevice = Dev; c.EngineAffinity = 1; c.ClientHint = D3DKMT_CLIENTHINT_DX10; if (!Ok (PCreateContext (&c), "kontekst")) return 0;
    Ctx = c.hContext; Cb = c.pCommandBuffer; Cn = c.CommandBufferSize; Lp = c.pAllocationList; Ln = c.AllocationListSize; Pp = c.pPatchLocationList; Pn = c.PatchLocationListSize;
    p.size = HeapN;
    ai.pPrivateDriverData = &p; ai.PrivateDriverDataSize = sizeof p; a.hDevice = Dev; a.NumAllocations = 1; a.pAllocationInfo = &ai; if (!Ok (PCreateAllocation (&a), "pamiec")) return 0; Al = ai.hAllocation;
    q.hDevice = Dev; q.Priority = D3DDDI_PAGINGQUEUE_PRIORITY_NORMAL; if (!Ok (PCreatePagingQueue (&q), "kolejka pamieci")) return 0;
    m.hPagingQueue = q.hPagingQueue; m.NumAllocations = 1; m.AllocationList = &Al; st = PMakeResident (&m); if (!Ok (st, "pamiec na karcie")) return 0;
    if (st == 0x103) { volatile UINT64 *f = q.FenceValueCPUVirtualAddress; for (i = 0; *f < m.PagingFenceValue && i < 1000; i++) Sleep (5); if (*f < m.PagingFenceValue) { Log ("pamiec na karcie: brak odpowiedzi", 0); return 0; } }
    k.hDevice = Dev; k.hAllocation = Al; if (!Ok (PLock2 (&k), "dostep do pamieci")) return 0; Heap = k.pData; return 1;      // stays open for the life of the process
}
static int CardRun (const m23_list_t *l)
{
    D3DKMT_RENDER r = {0}; UINT n = (UINT)offsetof (m23_list_t, ib) + 8 * l->n;
    if (Cn < n || !Ln || !Pn) { Log ("za male bufory", Cn); return 0; }
    memcpy (Cb, l, n); memset (Lp, 0, sizeof *Lp); Lp->hAllocation = Al; Lp->WriteOperation = 1; memset (Pp, 0, sizeof *Pp); Pp->PatchOffset = 4;
    r.hContext = Ctx; r.CommandLength = n; r.AllocationCount = 1; r.PatchLocationCount = 1; r.NewCommandBufferSize = Cn; r.NewAllocationListSize = Ln; r.NewPatchLocationListSize = Pn;
    if (!Ok (PRender (&r), "rysowanie")) return 0;
    Cb = r.pNewCommandBuffer; Cn = r.NewCommandBufferSize; Lp = r.pNewAllocationList; Ln = r.NewAllocationListSize; Pp = r.pNewPatchLocationList; Pn = r.NewPatchLocationListSize; return 1;
}
#endif

// Windows' own programs (explorer, Task Manager, the sign-in screen) crash on this library, so it serves only programs the user gave the Adreno to:
// HKCU\Software\Microsoft\DirectX\UserGpuPreferences, value = full path of the program, "GpuPreference=2;" (Settings - Display - Graphics, or adreno.cmd), and our two tests.
int m23_allowed (void);
int m23_allowed (void)
{
    static const WCHAR *const own[3] = { L"C:\\m23d3d\\d3dwin.exe", L"C:\\m23d3d\\d3dtest.exe", L"C:\\m23d3d\\d3ddesk.exe" }; static int known; WCHAR p[1024], v[256]; DWORD n, k = sizeof v - 2; int i;
#ifndef __aarch64__
    if (!getenv ("M23_GATE")) return 1;
#endif
    if (known) return known > 0;
    known = -1; n = GetModuleFileNameW (0, p, 1024); if (!n || n >= 1024) return 0;
    for (i = 0; i < 3; i++) if (!_wcsicmp (p, own[i])) known = 1;
    memset (v, 0, sizeof v);
    if (known < 0 && !RegGetValueW (HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", p, RRF_RT_REG_SZ, 0, v, &k) && wcsstr (v, L"GpuPreference=2;")) known = 1;
    return known > 0;
}

int m23_open (void)          // is there an Adreno that can take work?
{
    pthread_mutex_lock (&Mx);
    if (!State)
    {
        State = CardFind () ? 1 : -1;
    }
    pthread_mutex_unlock (&Mx); return State == 1;
}
static int Ready (void)      // with Mx held
{
    static int tried; if (Heap || tried) return Heap != 0;
    tried = 1; if (!CardOpen ()) { Heap = 0; return 0; }
    memset (Heap, 0, FENCES); util_vma_heap_init (&Vma, M23_HEAP_VA + FENCES, HeapN - FENCES); return 1;
}
int m23_ready (void) { int r; if (!m23_open ()) return 1; pthread_mutex_lock (&Mx); r = Ready () && !Dead; pthread_mutex_unlock (&Mx); return r; }    // before a device is made; other drivers are always ready
static uint32_t Done (void) { return Heap ? *(volatile uint32_t *)Heap : 0; }
static uint32_t New (uint64_t size)
{
    uint32_t h = 0, i, n; uint64_t at;
    if (!size || size > HeapN) return 0; n = (uint32_t)align64 (size, PAGE);
    pthread_mutex_lock (&Mx);
    if (!Ready ()) { pthread_mutex_unlock (&Mx); return 0; }
    for (i = 0; i < MAX_BO - 1 && !h; i++) { uint32_t k = 1 + (NextBo - 1 + i) % (MAX_BO - 1); if (!Bo[k].size) h = k; }
    at = h ? util_vma_heap_alloc (&Vma, n, PAGE) : 0;
    if (at) { Bo[h].at = (uint32_t)at - M23_HEAP_VA; Bo[h].size = n; NextBo = h + 1; } else h = 0;
    pthread_mutex_unlock (&Mx); if (!h) Log ("brak pamieci karty, potrzeba", n); return h;
}
// freedreno frees a buffer only when its fences are done (fd_bo_cache / fd_bo_state), except at shutdown; the memory is ours either way
static void Drop (uint32_t h) { if (!h || h >= MAX_BO) return; pthread_mutex_lock (&Mx); if (Bo[h].size) { util_vma_heap_free (&Vma, M23_HEAP_VA + Bo[h].at, Bo[h].size); Bo[h].size = 0; } pthread_mutex_unlock (&Mx); }
// Sleep (1) lasts until the next tick of the Windows clock, up to 15.6 ms, which held every picture to 64 a second.
// So: watch the counter closely for 4 ms (most pictures are done by then), and after that sleep in steps of 0.5 ms with a precise timer.
static void Doze (LONGLONG t0)
{
    static __thread HANDLE tm; static LONGLONG hz; LARGE_INTEGER t, d; int i;
    if (!hz) { QueryPerformanceFrequency (&t); hz = t.QuadPart; }
    QueryPerformanceCounter (&t);
    if ((t.QuadPart - t0) * 1000 < 4 * hz) { for (i = 0; i < 32; i++) YieldProcessor (); if (t.QuadPart % 8 == 0) SwitchToThread (); return; }
    if (!tm) { tm = CreateWaitableTimerExW (0, 0, 2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS); if (!tm) tm = INVALID_HANDLE_VALUE; }
    d.QuadPart = -5000;
    if (tm != INVALID_HANDLE_VALUE && SetWaitableTimer (tm, &d, 0, 0, 0, FALSE)) WaitForSingleObject (tm, 50); else Sleep (1);
}
static int WaitSeq (uint32_t s, int64_t ns)
{
    ULONGLONG t0 = GetTickCount64 (), ms = ns < 0 ? 0 : ns / 1000000 > 5000 ? 5000 : (ULONGLONG)(ns / 1000000); LARGE_INTEGER q; QueryPerformanceCounter (&q);
    while ((int32_t)(Done () - s) < 0)
    {
        if (Dead) return -EIO;
        if (GetTickCount64 () - t0 >= ms) { if (ms < 5000) return -ETIMEDOUT; Dead = 1; Log ("GPU nie skonczylo pracy", s); return -EIO; }    // the driver gives the GPU 1.2 s
        Doze (q.QuadPart);
    }
    return 0;
}
static uint32_t Odd (uint32_t v) { return !(__builtin_popcount (v) & 1); }
static int Submit (struct drm_msm_gem_submit *q)
{
    static union { m23_list_t l; uint32_t w[4 + 2 * M23_LIST_MAX]; } u; const struct drm_msm_gem_submit_cmd *c = (const void *)(uintptr_t)q->cmds; const struct drm_msm_gem_submit_bo *b = (const void *)(uintptr_t)q->bos;
    uint32_t i = 0, s = 0; int ok = 1;
    pthread_mutex_lock (&Mx);
    while (ok && i < q->nr_cmds)
    {
        uint32_t n = 0, f; volatile uint32_t *w;
        for (; i < q->nr_cmds && n < M23_LIST_MAX - 1; i++)
        {
            uint32_t h, k = c[i].submit_idx; if (c[i].type != MSM_SUBMIT_CMD_BUF || !c[i].size) continue;
            if (k >= q->nr_bos || (h = b[k].handle) >= MAX_BO || !Bo[h].size || (c[i].size & 3) || (c[i].submit_offset & 3) || c[i].submit_offset > Bo[h].size || c[i].size > Bo[h].size - c[i].submit_offset) { ok = 0; Log ("zle polecenie", i); break; }
            u.l.ib[n].offset = Bo[h].at + c[i].submit_offset; u.l.ib[n++].words = c[i].size / 4;
        }
        if (!ok) break;
        s = ++Seq; if (s > RINGS && WaitSeq (s - RINGS, INT64_MAX)) { ok = 0; break; }
        f = 256 + 32 * (s % RINGS); w = (volatile uint32_t *)(Heap + f);
        w[0] = 7u << 28 | 4 | Odd (4) << 15 | 0x46u << 16 | Odd (0x46) << 23; w[1] = 4; w[2] = M23_HEAP_VA; w[3] = 0; w[4] = s; (void)w[4];       // CP_EVENT_WRITE CACHE_FLUSH_TS
        u.l.ib[n].offset = f; u.l.ib[n++].words = 5;
        u.l.magic = M23_LIST; u.l.at = 0; u.l.size = HeapN; u.l.n = n; MemoryBarrier ();
        if (Dead || !CardRun (&u.l)) { ok = 0; Dead = 1; }
    }
    q->fence = s; q->fence_fd = -1; pthread_mutex_unlock (&Mx); return ok ? 0 : -EIO;
}
static int Fail (int e) { errno = -e; return e; }
static int Call (unsigned long nr, void *p)
{
    switch (nr)
    {
    case DRM_MSM_GET_PARAM: { struct drm_msm_param *a = p; switch (a->param) {
        case MSM_PARAM_GPU_ID: a->value = 619; return 0;
        case MSM_PARAM_CHIP_ID: a->value = 0x06010900; return 0;
        case MSM_PARAM_GMEM_SIZE: a->value = 512 << 10; return 0;
        case MSM_PARAM_GMEM_BASE: a->value = 0x100000; return 0;
        case MSM_PARAM_MAX_FREQ: a->value = 253000000; return 0;         // the one speed our driver uses
        case MSM_PARAM_PRIORITIES: a->value = 1; return 0;
        case MSM_PARAM_FAULTS: case MSM_PARAM_SUSPENDS: a->value = 0; return 0;
        case MSM_PARAM_VA_START: a->value = M23_HEAP_VA; return 0;
        case MSM_PARAM_VA_SIZE: a->value = HeapN; return 0;
        case MSM_PARAM_UCHE_TRAP_BASE: a->value = 0x1fffffffff000ull; return 0; } return Fail (-EINVAL); }
    case DRM_MSM_SET_PARAM: case DRM_MSM_GEM_CPU_FINI: case DRM_MSM_SUBMITQUEUE_CLOSE: return 0;
    case DRM_MSM_GEM_NEW: { struct drm_msm_gem_new *a = p; a->handle = New (a->size); return a->handle ? 0 : Fail (-ENOMEM); }
    case DRM_MSM_GEM_INFO: { struct drm_msm_gem_info *a = p; if (!a->handle || a->handle >= MAX_BO || !Bo[a->handle].size) return Fail (-ENOENT);
        if (a->info == MSM_INFO_GET_OFFSET) a->value = Bo[a->handle].at; else if (a->info == MSM_INFO_GET_IOVA) a->value = M23_HEAP_VA + Bo[a->handle].at; else if (a->info != MSM_INFO_SET_NAME && a->info != MSM_INFO_SET_METADATA) return Fail (-EINVAL); return 0; }
    case DRM_MSM_GEM_CPU_PREP: return WaitSeq (Seq, INT64_MAX);
    case DRM_MSM_GEM_SUBMIT: { int e = Submit (p); return e ? Fail (e) : 0; }
    case DRM_MSM_WAIT_FENCE: { struct drm_msm_wait_fence *a = p; struct timespec t; int e; clock_gettime (CLOCK_MONOTONIC, &t); e = WaitSeq (a->fence, (a->timeout.tv_sec - (int64_t)t.tv_sec) > 100 ? INT64_MAX : (a->timeout.tv_sec - (int64_t)t.tv_sec) * 1000000000 + a->timeout.tv_nsec - t.tv_nsec); return e ? Fail (e) : 0; }
    case DRM_MSM_GEM_MADVISE: ((struct drm_msm_gem_madvise *)p)->retained = 1; return 0;
    case DRM_MSM_SUBMITQUEUE_NEW: ((struct drm_msm_submitqueue *)p)->id = 1; return 0;
    case DRM_MSM_SUBMITQUEUE_QUERY: { struct drm_msm_submitqueue_query *a = p; if (a->len >= 8) *(uint64_t *)(uintptr_t)a->data = Dead; return 0; }
    }
    return Fail (-EINVAL);
}
int drmCommandWriteRead (int fd, unsigned long i, void *d, unsigned long n) { (void)fd; (void)n; return Call (i, d); }
int drmCommandWrite (int fd, unsigned long i, void *d, unsigned long n) { (void)fd; (void)n; return Call (i, d); }
int drmIoctl (int fd, unsigned long r, void *a)
{
    (void)fd; if (r == DRM_IOCTL_GEM_CLOSE) { Drop (((struct drm_gem_close *)a)->handle); return 0; }
    if (((r >> 8) & 0xFF) == 'd' && (r & 0xFF) >= DRM_COMMAND_BASE) return Call ((r & 0xFF) - DRM_COMMAND_BASE, a) ? -1 : 0;
    errno = EINVAL; return -1;
}
drmVersionPtr drmGetVersion (int fd) { static drmVersion v = { 1, 9, 0, "msm" }; (void)fd; return m23_open () ? &v : 0; }
void drmFreeVersion (drmVersionPtr v) { (void)v; }
int drmGetCap (int fd, uint64_t c, uint64_t *v) { (void)fd; (void)c; *v = 0; return -EINVAL; }
int drmOpenWithType (const char *n, const char *b, int t) { (void)n; (void)b; (void)t; return -1; }
void *m23_mmap (void *a, size_t n, int p, int f, int fd, int64_t o) { (void)a; (void)p; (void)f; (void)fd; return Heap && o >= 0 && (uint64_t)o + n <= HeapN ? Heap + o : MAP_FAILED; }
int m23_munmap (void *a, size_t n) { (void)a; (void)n; return 0; }
int drmPrimeFDToHandle (int fd, int p, uint32_t *h) { (void)fd; (void)p; *h = 0; return -EINVAL; }
int drmPrimeHandleToFD (int fd, uint32_t h, uint32_t f, int *p) { (void)fd; (void)h; (void)f; *p = -1; return -EINVAL; }
int drmSyncobjDestroy (int fd, uint32_t h) { (void)fd; (void)h; return -EINVAL; }
int drmSyncobjFDToHandle (int fd, int o, uint32_t *h) { (void)fd; (void)o; *h = 0; return -EINVAL; }
int drmSyncobjExportSyncFile (int fd, uint32_t h, int *s) { (void)fd; (void)h; *s = -1; return -EINVAL; }
int drmSyncobjImportSyncFile (int fd, uint32_t h, int s) { (void)fd; (void)h; (void)s; return -EINVAL; }
int drmSyncobjReset (int fd, const uint32_t *h, uint32_t n) { (void)fd; (void)h; (void)n; return -EINVAL; }
// for d3dtest: { an Adreno is in use, submissions made, submissions finished, given up }
void m23_status (unsigned o[4]) { o[0] = State == 1; o[1] = Seq; o[2] = State == 1 ? Done () : 0; o[3] = Dead;
#ifdef M23_FAKE
    m23_fake_report ();
#endif
}
// separate display devices are a Linux thing; never called because fd_screen gets no "renderonly"
struct renderonly; struct renderonly_scanout; struct pipe_resource; struct winsys_handle;
void renderonly_scanout_destroy (struct renderonly_scanout *s, struct renderonly *r); struct renderonly_scanout *renderonly_create_gpu_import_for_resource (struct pipe_resource *p, struct renderonly *r, struct winsys_handle *h);
void renderonly_scanout_destroy (struct renderonly_scanout *s, struct renderonly *r) { (void)s; (void)r; }
struct renderonly_scanout *renderonly_create_gpu_import_for_resource (struct pipe_resource *p, struct renderonly *r, struct winsys_handle *h) { (void)p; (void)r; (void)h; return 0; }
