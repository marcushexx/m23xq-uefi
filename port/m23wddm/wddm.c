// Render-only WDDM 2.0 miniport for the Adreno 619: Windows lists a graphics card and hands out its memory and work, the screen stays with the driver it has.
// 2.0 because Task Manager shows only cards run by dxgmms2, which Windows loads for WDDMVersion >= 0x2000. No GPU page tables (GpuMmu/IoMmu stay 0): addresses are patched as before.
// Follows the structure of Microsoft's render-only sample (MIT licence). One engine, one queue, worked off by a thread; nothing here touches display hardware.
#include <ntddk.h>
#include <dispmprt.h>
#include "hw.h"
#include "umd.h"
#define TAG 'G32M'
#define SEG_AP 1                 // system memory for command buffers; only the processor reads it
#define SEG_VID 2                // the part of the GPU window given to Windows
#define AP_BASE 0xC0000000ull
#define AP_SIZE (64u << 20)
#define CMD_MAX CMD_SIZE
#define QN 256
typedef struct { UCHAR *va; UINT size, paging; } priv_t;             // private data of a DMA buffer
typedef struct { int kind; UINT fence; UCHAR *va; UINT from, to; } job_t;
enum { J_RENDER = 1, J_PAGING, J_PREEMPT };
typedef struct { SIZE_T size; } alloc_t;
typedef struct { alloc_t *a; } open_t;
typedef struct { struct adapter *ad; } dev_t2;
typedef struct { dev_t2 *dev; } ctx_t;
typedef struct adapter
{
    DXGKRNL_INTERFACE dx; DXGK_START_INFO si; KSPIN_LOCK lock; KEVENT work, idle, quit; PKTHREAD worker, starter; BOOLEAN started;
    job_t q[QN]; UINT head, tail; BOOLEAN busy, exit, drop, off, again; volatile UINT done, count; DXGKARGCB_NOTIFY_INTERRUPT_DATA irq;
} adapter_t;
static void *Alloc (SIZE_T n) { void *p = ExAllocatePool2 (POOL_FLAG_NON_PAGED, n, TAG); return p; }      // zeroed
static void Free (void *p) { if (p) ExFreePoolWithTag (p, TAG); }
#define INFO(s) HwLog (s "\r\n")
static LONG Lines;
static void Note (const char *s, unsigned v) { if (HwCanLog () && InterlockedIncrement (&Lines) <= 150) HwLogHex (s, v); }     // the first questions Windows asks, to see where a start ends

// ---- telling Windows that work is finished
static BOOLEAN Sync (PVOID c) { adapter_t *a = c; a->dx.DxgkCbNotifyInterrupt (a->dx.DeviceHandle, &a->irq); return a->dx.DxgkCbQueueDpc (a->dx.DeviceHandle); }
static void Tell (adapter_t *a, const job_t *j)
{
    BOOLEAN r; NTSTATUS st;
    RtlZeroMemory (&a->irq, sizeof a->irq);
    if (j->kind == J_PREEMPT) { a->irq.InterruptType = DXGK_INTERRUPT_DMA_PREEMPTED; a->irq.DmaPreempted.PreemptionFenceId = j->fence; a->irq.DmaPreempted.LastCompletedFenceId = a->done; }
    else { a->done = j->fence; a->irq.InterruptType = DXGK_INTERRUPT_DMA_COMPLETED; a->irq.DmaCompleted.SubmissionFenceId = j->fence; }
    st = a->dx.DxgkCbSynchronizeExecution (a->dx.DeviceHandle, Sync, a, 0, &r);
    if (!NT_SUCCESS (st)) HwLogHex ("powiadomienie", (unsigned)st); else Note ("zgloszone Windows", j->fence);
}

// The registry value SoftGPUAdapter (needed to report finished work without an interrupt) also changes what dxgmms1 expects in
// CpuTranslatedAddress: not a physical address but an MDL. It copies page numbers from it (dxgmms1 22631 +0x43FA8) whenever a program locks memory.
#define VID_SIZE HwVidSize ()
static unsigned PicAt;          // where Windows last put a picture
// ---- memory moves, done by the processor. The window is uncached: whole aligned words only
static void ToWin (volatile UINT *d, const UINT *s, SIZE_T n) { while (n--) *d++ = *s++; }
static void FromWin (UINT *d, const volatile UINT *s, SIZE_T n) { while (n--) *d++ = *s++; }
static BOOLEAN InVid (LONGLONG at, SIZE_T n) { return at >= 0 && !(at & 3) && !(n & 3) && at <= VID_SIZE && n <= VID_SIZE - (SIZE_T)at; }
static void Page (const DXGKARG_BUILDPAGINGBUFFER *b)
{
    volatile UINT *w = HwVid (); SIZE_T n, i;
    if (b->Operation == DXGK_OPERATION_FILL)
    {
        LONGLONG at = b->Fill.Destination.SegmentAddress.QuadPart; n = b->Fill.FillSize;
        if (b->Fill.Destination.SegmentId != SEG_VID || !InVid (at, n)) { INFO ("zle wypelnienie pamieci"); return; }
        for (i = 0; i < n / 4; i++) w[at / 4 + i] = b->Fill.FillPattern;
    }
    else if (b->Operation == DXGK_OPERATION_TRANSFER)
    {
        BOOLEAN sv = b->Transfer.Source.SegmentId == SEG_VID, dv = b->Transfer.Destination.SegmentId == SEG_VID; MDL *m = 0; UCHAR *p = 0; SIZE_T off = (SIZE_T)b->Transfer.MdlOffset * PAGE_SIZE; BOOLEAN mapped = TRUE;
        LONGLONG s = b->Transfer.Source.SegmentAddress.QuadPart, d = b->Transfer.Destination.SegmentAddress.QuadPart; n = b->Transfer.TransferSize;
        if ((!sv && b->Transfer.Source.SegmentId) || (!dv && b->Transfer.Destination.SegmentId) || (!sv && !dv) || (sv && !InVid (s, n)) || (dv && !InVid (d, n))) { INFO ("zle przeniesienie pamieci"); return; }
        if (sv && dv) { if (d <= s) for (i = 0; i < n / 4; i++) w[d / 4 + i] = w[s / 4 + i]; else for (i = n / 4; i--;) w[d / 4 + i] = w[s / 4 + i]; return; }
        m = sv ? b->Transfer.Destination.pMdl : b->Transfer.Source.pMdl;
        if (!m || off + n > MmGetMdlByteCount (m)) { INFO ("zly opis pamieci"); return; }
        mapped = (m->MdlFlags & (MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL)) != 0;
        p = MmGetSystemAddressForMdlSafe (m, HighPagePriority | MdlMappingNoExecute);
        if (!p) { INFO ("brak pamieci na przeniesienie"); return; }
        if (sv) FromWin ((UINT *)(p + off), w + s / 4, n / 4); else ToWin (w + d / 4, (const UINT *)(p + off), n / 4);
        if (!mapped) MmUnmapLockedPages (p, m);
    }
}

// ---- the queue
static NTSTATUS Push (adapter_t *a, int kind, UINT fence, UCHAR *va, UINT from, UINT to)       // up to DISPATCH_LEVEL
{
    KIRQL q; job_t *j; NTSTATUS st = STATUS_SUCCESS;
    KeAcquireSpinLock (&a->lock, &q);
    if (a->tail - a->head == QN) st = STATUS_UNSUCCESSFUL;           // Windows keeps only a few in flight
    else { j = &a->q[a->tail++ % QN]; j->kind = kind; j->fence = fence; j->va = va; j->from = from; j->to = to; KeClearEvent (&a->idle); }
    KeReleaseSpinLock (&a->lock, q);
    KeSetEvent (&a->work, 0, FALSE);
    return st;
}
static void Run (adapter_t *a, const job_t *j)
{
    UINT n = j->to - j->from; int ok;
    Note (j->kind == J_PAGING ? "praca: pamiec" : j->kind == J_RENDER ? "praca: rysowanie" : "praca: wywlaszczenie", n);
    if (j->kind == J_PAGING) { const DXGKARG_BUILDPAGINGBUFFER *b = (const void *)(j->va + j->from), *e = (const void *)(j->va + j->to); for (; b + 1 <= e; b++) Page (b); }
    if (j->kind == J_RENDER && n >= sizeof (m23_list_t) && !(n & 3) && HwLive () && *(const UINT *)(j->va + j->from) == M23_LIST)
    {
        const m23_list_t *l = (const void *)(j->va + j->from); UINT c = l->n;
        ok = c && c <= M23_LIST_MAX && n == FIELD_OFFSET (m23_list_t, ib) + 8 * c ? HwSubmitList (l->at, l->size, &l->ib[0].offset, c) : 0; Note ("wynik GPU, lista", (unsigned)ok);
        if (ok > 0) a->count++;
    }
    else if (j->kind == J_RENDER && n && n <= CMD_MAX && !(n & 3) && HwLive ())
    {
        ToWin (HwWindow () + CMD_OFF / 4, (const UINT *)(j->va + j->from), n / 4);
        Note ("polecenia skopiowane", n); ok = HwSubmit (n / 4); Note ("wynik GPU", (unsigned)ok);
        if (ok > 0) a->count++;                        // after a hang the GPU is off, and the work still counts as finished so that Windows does not wait
    }
}
static VOID Worker (PVOID c)
{
    adapter_t *a = c; job_t j; KIRQL q; BOOLEAN have, drop; LARGE_INTEGER t;
    for (;;)
    {
        KeAcquireSpinLock (&a->lock, &q);
        have = a->head != a->tail; drop = a->drop;
        if (have) j = a->q[a->head++ % QN]; else KeSetEvent (&a->idle, 0, FALSE);
        KeReleaseSpinLock (&a->lock, q);
        if (!have) { if (a->exit) break; t.QuadPart = -3000000; if (KeWaitForSingleObject (&a->work, Executive, KernelMode, FALSE, HwFast () ? &t : 0) == STATUS_TIMEOUT) HwIdle (); continue; }     // 0.3 s without work: slow down
        if (!drop) { Run (a, &j); if (!a->drop) Tell (a, &j); }      // dropped work was cancelled by a reset
    }
    PsTerminateSystemThread (STATUS_SUCCESS);
}
static BOOLEAN Wait (adapter_t *a, LONG s) { LARGE_INTEGER t; t.QuadPart = -10000000LL * s; return KeWaitForSingleObject (&a->quit, Executive, KernelMode, FALSE, &t) != STATUS_TIMEOUT; }     // TRUE = the driver is being stopped
static BOOLEAN Nothing (PVOID c) { (void)c; return TRUE; }
static BOOLEAN CanTell (adapter_t *a)       // without an interrupt Windows takes our "finished" only with SoftGPUAdapter=1 in the INF, and hangs if it cannot be told
{
    BOOLEAN r = FALSE; NTSTATUS st = a->dx.DxgkCbSynchronizeExecution (a->dx.DeviceHandle, Nothing, a, 0, &r);
    HwLogHex ("proba powiadomienia", (unsigned)st); if (NT_SUCCESS (st) && r) return TRUE;
    INFO ("STOP: Windows nie przyjmuje powiadomien, GPU zostaje wylaczone"); return FALSE;
}
static VOID Starter (PVOID c)       // the GPU comes up on its own time, so Windows never waits for it
{
    adapter_t *a = c;
    if (!Wait (a, a->again ? 1 : 5) && CanTell (a) && HwStart (a->again)) INFO ("sterownik gotowy");
    if (!Wait (a, 30)) HwProven ();
    PsTerminateSystemThread (STATUS_SUCCESS);
}
static NTSTATUS Thread (PKSTART_ROUTINE f, void *c, PKTHREAD *t)
{
    HANDLE h; OBJECT_ATTRIBUTES o; NTSTATUS st;
    InitializeObjectAttributes (&o, 0, OBJ_KERNEL_HANDLE, 0, 0);
    st = PsCreateSystemThread (&h, THREAD_ALL_ACCESS, &o, 0, 0, f, c); if (!NT_SUCCESS (st)) return st;
    ObReferenceObjectByHandle (h, THREAD_ALL_ACCESS, *PsThreadType, KernelMode, (PVOID *)t, 0);      // cannot fail for a handle just made in the kernel
    ZwClose (h); return st;
}
static void Join (PKTHREAD *t) { if (*t) { KeWaitForSingleObject (*t, Executive, KernelMode, FALSE, 0); ObDereferenceObject (*t); *t = 0; } }

// ---- device
static NTSTATUS AddDevice (CONST PDEVICE_OBJECT pdo, PVOID *out) { UNREFERENCED_PARAMETER (pdo); *out = Alloc (sizeof (adapter_t)); return *out ? STATUS_SUCCESS : STATUS_NO_MEMORY; }
static NTSTATUS RemoveDevice (CONST PVOID c) { Free (c); return STATUS_SUCCESS; }
static NTSTATUS StopDevice (CONST PVOID c)
{
    adapter_t *a = c;
    KeSetEvent (&a->quit, 0, FALSE); Join (&a->starter);
    a->exit = TRUE; KeSetEvent (&a->work, 0, FALSE); Join (&a->worker);
    HwStop (); HwProven (); a->started = FALSE; INFO ("zatrzymany");     // an orderly stop is not a crash
    return STATUS_SUCCESS;
}
static NTSTATUS StartDevice (CONST PVOID c, DXGK_START_INFO *si, DXGKRNL_INTERFACE *dx, ULONG *sources, ULONG *children)
{
    adapter_t *a = c; NTSTATUS st;
    RtlZeroMemory (a, sizeof *a); a->dx = *dx; a->si = *si; *sources = 0; *children = 0;
    KeInitializeSpinLock (&a->lock); KeInitializeEvent (&a->work, SynchronizationEvent, FALSE); KeInitializeEvent (&a->idle, NotificationEvent, TRUE); KeInitializeEvent (&a->quit, NotificationEvent, FALSE);
    st = Thread (Worker, a, &a->worker); if (!NT_SUCCESS (st)) return st;
    st = Thread (Starter, a, &a->starter); if (!NT_SUCCESS (st)) { StopDevice (a); return st; }
    a->started = TRUE; INFO ("Windows przyjal karte");
    HwLogHex ("adres sterownika", (unsigned)((ULONG_PTR)StartDevice >> 32)); HwLogHex ("", (unsigned)(ULONG_PTR)StartDevice);             // to place the addresses on UEFI's crash screen
    HwLogHex ("adres dxgkrnl", (unsigned)((ULONG_PTR)dx->DxgkCbNotifyInterrupt >> 32)); HwLogHex ("", (unsigned)(ULONG_PTR)dx->DxgkCbNotifyInterrupt);
    return st;
}
static VOID Unload (VOID) { HwExit (); }
static NTSTATUS SetPower (CONST PVOID c, ULONG uid, DEVICE_POWER_STATE s, POWER_ACTION why)
{
    adapter_t *a = c;
    Note ("zasilanie", (unsigned)s); if (uid != DISPLAY_ADAPTER_HW_ID || !a->started) return STATUS_SUCCESS;
    if (s != PowerDeviceD0 && !a->off)
    {
        KeSetEvent (&a->quit, 0, FALSE); Join (&a->starter); HwLogHex ("uspienie_systemu", why); HwStop (); HwProven (); a->off = TRUE; a->again = why == PowerActionHibernate;
    }
    else if (s == PowerDeviceD0 && a->off)
    {
        a->off = FALSE;                                              // only hibernation cuts the power, and only then can the GPU's controller be started once more
        if (a->again) { KeClearEvent (&a->quit); Thread (Starter, a, &a->starter); }
    }
    return STATUS_SUCCESS;
}
static NTSTATUS IoReq (CONST PVOID c, ULONG s, PVIDEO_REQUEST_PACKET p) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (s); UNREFERENCED_PARAMETER (p); return STATUS_NOT_SUPPORTED; }
static BOOLEAN Isr (CONST PVOID c, ULONG m) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (m); return FALSE; }
static VOID Dpc (CONST PVOID c) { adapter_t *a = c; a->dx.DxgkCbNotifyDpc (a->dx.DeviceHandle); }
static NTSTATUS Children (CONST PVOID c, DXGK_CHILD_DESCRIPTOR *d, ULONG n) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (d); UNREFERENCED_PARAMETER (n); return STATUS_SUCCESS; }
static NTSTATUS ChildStatus (CONST PVOID c, DXGK_CHILD_STATUS *s, BOOLEAN nd) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (s); UNREFERENCED_PARAMETER (nd); return STATUS_NOT_SUPPORTED; }
static NTSTATUS ChildDesc (CONST PVOID c, ULONG u, DXGK_DEVICE_DESCRIPTOR *d) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (u); UNREFERENCED_PARAMETER (d); return STATUS_NOT_SUPPORTED; }
static NTSTATUS AcpiEvent (CONST PVOID c, DXGK_EVENT_TYPE t, ULONG e, PVOID p, ULONG *f) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (t); UNREFERENCED_PARAMETER (e); UNREFERENCED_PARAMETER (p); if (f) *f = 0; return STATUS_SUCCESS; }
static VOID ResetDevice (CONST PVOID c) { UNREFERENCED_PARAMETER (c); }        // crash screen: leave the hardware alone
static NTSTATUS QueryIf (CONST PVOID c, QUERY_INTERFACE *q) { UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (q); return STATUS_NOT_SUPPORTED; }
static VOID Etw (BOOLEAN e, ULONG f, UCHAR l) { UNREFERENCED_PARAMETER (e); UNREFERENCED_PARAMETER (f); UNREFERENCED_PARAMETER (l); }

// ---- what the card can do
static NTSTATUS QueryDo (CONST HANDLE h, CONST DXGKARG_QUERYADAPTERINFO *q)
{
    adapter_t *a = h; UINT n = q->OutputDataSize;
    switch (q->Type)
    {
    case DXGKQAITYPE_UMDRIVERPRIVATE:
    {
        m23_info_t *o = q->pOutputData; if (n < sizeof *o) return STATUS_BUFFER_TOO_SMALL;
        o->magic = M23_MAGIC; o->version = 12; o->live = (unsigned)HwLive (); o->done = a->count; o->vid = VID_SIZE; o->at = PicAt; return STATUS_SUCCESS;
    }
    case DXGKQAITYPE_DRIVERCAPS:
    {
        DXGK_DRIVERCAPS *o = q->pOutputData; if (n < sizeof *o) return STATUS_BUFFER_TOO_SMALL;
        RtlZeroMemory (o, sizeof *o);
        o->HighestAcceptableAddress.QuadPart = -1; o->WDDMVersion = DXGKDDI_WDDMv2; o->GpuEngineTopology.NbAsymetricProcessingNodes = 1;
        o->PresentationCaps.NoScreenToScreenBlt = 1; o->PresentationCaps.NoOverlapScreenBlt = 1; o->PresentationCaps.MaxTextureWidthShift = 3; o->PresentationCaps.MaxTextureHeightShift = 3;
        o->FlipCaps.FlipOnVSyncMmIo = 1;
        o->SchedulingCaps.MultiEngineAware = 1; o->SchedulingCaps.PreemptionAware = 1;
        o->PreemptionCaps.GraphicsPreemptionGranularity = D3DKMDT_GRAPHICS_PREEMPTION_DMA_BUFFER_BOUNDARY; o->PreemptionCaps.ComputePreemptionGranularity = D3DKMDT_COMPUTE_PREEMPTION_DMA_BUFFER_BOUNDARY;
        o->SupportNonVGA = TRUE;
        // Windows 11 turns a WDDM 1.2+ card away without these two (dxgkrnl 22631, checked in its code)
        o->SupportPerEngineTDR = TRUE; o->PresentationCaps.SupportKernelModeCommandBuffer = 1;
        return STATUS_SUCCESS;
    }
    case DXGKQAITYPE_QUERYSEGMENT3:
    {
        DXGK_QUERYSEGMENTOUT3 *o = q->pOutputData; DXGK_SEGMENTDESCRIPTOR3 *s; if (n < sizeof *o) return STATUS_BUFFER_TOO_SMALL;
        s = o->pSegmentDescriptor; if (!s) { o->NbSegment = 2; return STATUS_SUCCESS; }
        o->PagingBufferPrivateDataSize = sizeof (priv_t); o->PagingBufferSegmentId = SEG_AP; o->PagingBufferSize = PAGE_SIZE;
        RtlZeroMemory (s, 2 * sizeof *s);
        s[0].Flags.Aperture = 1; s[0].Flags.CacheCoherent = 1; s[0].Flags.CpuVisible = 1; s[0].BaseAddress.QuadPart = AP_BASE; s[0].CpuTranslatedAddress.QuadPart = (LONGLONG)0xFFFFFFFE00000000ull; s[0].Size = s[0].CommitLimit = AP_SIZE;
        s[1].Flags.CpuVisible = 1; s[1].CpuTranslatedAddress.QuadPart = (LONGLONG)(ULONG_PTR)HwVidMdl (); s[1].Size = VID_SIZE;       // base 0: the driver adds the window offset itself
        return STATUS_SUCCESS;
    }
    case DXGKQAITYPE_QUERYSEGMENT4:     // the same two segments in the 2.0 layout
    {
        DXGK_QUERYSEGMENTOUT4 *o = q->pOutputData; DXGK_SEGMENTDESCRIPTOR4 *s; UCHAR *p; SIZE_T step; if (n < sizeof *o) return STATUS_BUFFER_TOO_SMALL;
        p = o->pSegmentDescriptor; step = o->SegmentDescriptorStride; if (!p) { o->NbSegment = 2; return STATUS_SUCCESS; }
        Note (" krok opisu", (unsigned)step); if (step < FIELD_OFFSET (DXGK_SEGMENTDESCRIPTOR4, NumInvalidMemoryRanges)) return STATUS_INVALID_PARAMETER;
        o->PagingBufferPrivateDataSize = sizeof (priv_t); o->PagingBufferSegmentId = SEG_AP; o->PagingBufferSize = PAGE_SIZE;
        RtlZeroMemory (p, 2 * step);
        s = (DXGK_SEGMENTDESCRIPTOR4 *)p; s->Flags.Aperture = 1; s->Flags.CacheCoherent = 1; s->Flags.CpuVisible = 1; s->BaseAddress.QuadPart = AP_BASE; s->CpuTranslatedAddress.QuadPart = (LONGLONG)0xFFFFFFFE00000000ull; s->Size = s->CommitLimit = AP_SIZE;
        s = (DXGK_SEGMENTDESCRIPTOR4 *)(p + step); s->Flags.CpuVisible = 1; s->CpuTranslatedAddress.QuadPart = (LONGLONG)(ULONG_PTR)HwVidMdl (); s->Size = s->CommitLimit = VID_SIZE;       // dxgmms2 reads the MDL the same way (22631 +0x36324)
        return STATUS_SUCCESS;
    }
    case DXGKQAITYPE_PHYSICALADAPTERCAPS:       // refused on purpose: Windows then fills in one engine by itself (dxgkrnl 22631 +0x182824). Version 7 answered and Windows crashed before the first device; version 6 refused and got through.
        return STATUS_NOT_SUPPORTED;
    case DXGKQAITYPE_NUMPOWERCOMPONENTS: if (n < sizeof (UINT)) return STATUS_BUFFER_TOO_SMALL; *(UINT *)q->pOutputData = 0; return STATUS_SUCCESS;
    case DXGKQAITYPE_HISTORYBUFFERPRECISION: { DXGKARG_HISTORYBUFFERPRECISION *o = q->pOutputData; for (; n >= sizeof *o; n -= sizeof *o) (o++)->PrecisionBits = 64; return STATUS_SUCCESS; }
    default: return STATUS_NOT_SUPPORTED;
    }
}
static NTSTATUS Query (CONST HANDLE h, CONST DXGKARG_QUERYADAPTERINFO *q)
{
    NTSTATUS st = QueryDo (h, q);
    if (q->Type != DXGKQAITYPE_UMDRIVERPRIVATE) { Note ("pytanie", (unsigned)q->Type); if (!NT_SUCCESS (st)) Note (" odmowa", (unsigned)st); }
    return st;
}
static NTSTATUS Node (CONST HANDLE h, UINT n, DXGKARG_GETNODEMETADATA *o)
{
    static const WCHAR nm[] = L"Adreno 3D"; UNREFERENCED_PARAMETER (h);
    Note ("GetNodeMetadata", n); if (n) return STATUS_INVALID_PARAMETER;
    RtlZeroMemory (o, sizeof *o); o->EngineType = DXGK_ENGINE_TYPE_3D; RtlCopyMemory (o->FriendlyName, nm, sizeof nm); return STATUS_SUCCESS;
}

// ---- devices, contexts, memory
static NTSTATUS CreateDevice (CONST HANDLE h, DXGKARG_CREATEDEVICE *c) { dev_t2 *d = Alloc (sizeof *d); Note ("CreateDevice", c->Flags.Value); if (!d) return STATUS_NO_MEMORY; d->ad = h; c->hDevice = d; return STATUS_SUCCESS; }
static NTSTATUS DestroyDevice (CONST HANDLE h) { Free (h); return STATUS_SUCCESS; }
static NTSTATUS CreateContext (CONST HANDLE h, DXGKARG_CREATECONTEXT *c)
{
    ctx_t *x; Note ("CreateContext", c->Flags.Value); if (c->NodeOrdinal) return STATUS_INVALID_PARAMETER;
    x = Alloc (sizeof *x); if (!x) return STATUS_NO_MEMORY;
    x->dev = h; c->hContext = x;
    c->ContextInfo.DmaBufferSegmentSet = 1u << (SEG_AP - 1); c->ContextInfo.DmaBufferSize = CMD_MAX; c->ContextInfo.DmaBufferPrivateDataSize = sizeof (priv_t);
    c->ContextInfo.AllocationListSize = 256; c->ContextInfo.PatchLocationListSize = 1024;
    return STATUS_SUCCESS;
}
static NTSTATUS DestroyContext (CONST HANDLE h) { Free (h); return STATUS_SUCCESS; }
static NTSTATUS DestroyAlloc (CONST HANDLE h, CONST DXGKARG_DESTROYALLOCATION *d)
{
    UINT i; UNREFERENCED_PARAMETER (h);
    for (i = 0; i < d->NumAllocations; i++) Free (d->pAllocationList[i]);
    if (d->Flags.DestroyResource) Free (d->hResource);
    return STATUS_SUCCESS;
}
static NTSTATUS CreateAlloc (CONST HANDLE h, DXGKARG_CREATEALLOCATION *c)
{
    UINT i; void *res = 0; NTSTATUS st = STATUS_INVALID_PARAMETER; UNREFERENCED_PARAMETER (h);
    for (i = 0; i < c->NumAllocations; i++) c->pAllocationInfo[i].hAllocation = 0;
    for (i = 0; i < c->NumAllocations; i++)
    {
        DXGK_ALLOCATIONINFO *o = &c->pAllocationInfo[i]; m23_alloc_t d; alloc_t *m; DXGK_ALLOCATIONINFO in = *o;
        if (in.PrivateDriverDataSize != sizeof d || !in.pPrivateDriverData) goto bad;
        d = *(const m23_alloc_t *)in.pPrivateDriverData; if (d.magic != M23_MAGIC || !d.size || d.size > VID_SIZE) goto bad;
        m = Alloc (sizeof *m); if (!m) { st = STATUS_NO_MEMORY; goto bad; }
        m->size = ROUND_TO_PAGES (d.size);
        RtlZeroMemory (o, sizeof *o); o->pPrivateDriverData = in.pPrivateDriverData; o->PrivateDriverDataSize = in.PrivateDriverDataSize;
        o->hAllocation = m; o->Size = m->size; o->Alignment = m->size >= 0x200000 ? 0x200000 : PAGE_SIZE; o->Flags.CpuVisible = 1; o->AllocationPriority = D3DDDI_ALLOCATIONPRIORITY_NORMAL;
        o->PreferredSegment.SegmentId0 = SEG_VID; o->SupportedReadSegmentSet = o->SupportedWriteSegmentSet = 1u << (SEG_VID - 1);
    }
    if (c->Flags.Resource && !c->hResource) { res = Alloc (8); if (!res) { st = STATUS_NO_MEMORY; goto bad; } c->hResource = res; }
    return STATUS_SUCCESS;
bad:
    Note ("CreateAllocation odmowa", (unsigned)st);
    for (i = 0; i < c->NumAllocations; i++) { Free (c->pAllocationInfo[i].hAllocation); c->pAllocationInfo[i].hAllocation = 0; }
    return st;
}
static NTSTATUS Describe (CONST HANDLE h, DXGKARG_DESCRIBEALLOCATION *d) { UNREFERENCED_PARAMETER (h); d->Width = (UINT)(((alloc_t *)d->hAllocation)->size / 4); d->Height = 1; d->Format = D3DDDIFMT_A8B8G8R8; d->MultisampleMethod.NumSamples = 1; d->MultisampleMethod.NumQualityLevels = 0; d->RefreshRate.Numerator = d->RefreshRate.Denominator = 0; return STATUS_SUCCESS; }
static NTSTATUS Standard (CONST HANDLE h, DXGKARG_GETSTANDARDALLOCATIONDRIVERDATA *s) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (s); return STATUS_NOT_SUPPORTED; }     // surfaces for a screen we do not have
static NTSTATUS CloseAlloc (CONST HANDLE h, CONST DXGKARG_CLOSEALLOCATION *c) { UINT i; UNREFERENCED_PARAMETER (h); for (i = 0; i < c->NumAllocations; i++) Free (c->pOpenHandleList[i]); return STATUS_SUCCESS; }
static NTSTATUS OpenAlloc (CONST HANDLE h, CONST DXGKARG_OPENALLOCATION *c)
{
    dev_t2 *d = h; UINT i;
    for (i = 0; i < c->NumAllocations; i++)
    {
        DXGKARGCB_GETHANDLEDATA g; DXGKARGCB_RELEASEHANDLEDATA rl; open_t *o = Alloc (sizeof *o); NTSTATUS st = STATUS_NO_MEMORY;
        if (o)
        {   // the older DxgkCbGetHandleData returns nothing to a WDDM 2 driver (dxgkrnl 22631 +0x2d08f4). The allocation outlives its open handles, so the lock goes back at once
            RtlZeroMemory (&g, sizeof g); g.hObject = c->pOpenAllocation[i].hAllocation; g.Type = DXGK_HANDLE_ALLOCATION; RtlZeroMemory (&rl, sizeof rl); rl.Type = DXGK_HANDLE_ALLOCATION;
            o->a = d->ad->dx.DxgkCbAcquireHandleData (&g, &rl.ReleaseHandle); if (o->a) d->ad->dx.DxgkCbReleaseHandleData (rl);
            else { Note ("brak danych pamieci", (unsigned)g.hObject); Free (o); o = 0; st = STATUS_INVALID_PARAMETER; }
        }
        if (!o) { while (i--) { Free (c->pOpenAllocation[i].hDeviceSpecificAllocation); c->pOpenAllocation[i].hDeviceSpecificAllocation = 0; } return st; }
        c->pOpenAllocation[i].hDeviceSpecificAllocation = o;
    }
    return STATUS_SUCCESS;
}

// ---- work
static __declspec (noinline) void CopyIn (void *d, const void *s, SIZE_T n) { volatile UCHAR *a = d; const volatile UCHAR *b = s; while (n--) *a++ = *b++; }
static NTSTATUS CopyUser (void *d, const void *s, SIZE_T n) { __try { CopyIn (d, s, n); } __except (EXCEPTION_EXECUTE_HANDLER) { return STATUS_INVALID_PARAMETER; } return STATUS_SUCCESS; }
static NTSTATUS Fix (UCHAR *dma, UINT size, const DXGK_ALLOCATIONLIST *al, UINT na, const D3DDDI_PATCHLOCATIONLIST *p, UINT np)       // writes the addresses Windows chose into the commands
{
    UINT i;
    for (i = 0; i < np; i++)
    {
        const DXGK_ALLOCATIONLIST *l; const open_t *o;
        if (p[i].AllocationIndex >= na || (p[i].PatchOffset & 3) || p[i].PatchOffset > size - 4) return STATUS_INVALID_PARAMETER;
        l = &al[p[i].AllocationIndex]; o = l->hDeviceSpecificAllocation;
        if (!o || !o->a || p[i].AllocationOffset >= o->a->size) return STATUS_INVALID_PARAMETER;
        if (l->SegmentId == SEG_VID) *(UINT *)(dma + p[i].PatchOffset) = VID_VA + (PicAt = l->PhysicalAddress.LowPart) + p[i].AllocationOffset;
    }
    return STATUS_SUCCESS;
}
static NTSTATUS Render (CONST HANDLE h, DXGKARG_RENDER *r)
{
    priv_t *pv = r->pDmaBufferPrivateData; UINT n = r->CommandLength; NTSTATUS st; UNREFERENCED_PARAMETER (h);
    Note ("Render", n);
    if (!HwLive () || !n || (n & 3) || n > CMD_MAX) return STATUS_INVALID_PARAMETER;
    if (n > r->DmaSize || r->DmaBufferPrivateDataSize < sizeof *pv || r->PatchLocationListInSize > r->PatchLocationListOutSize) return STATUS_GRAPHICS_INSUFFICIENT_DMA_BUFFER;
    st = CopyUser (r->pDmaBuffer, r->pCommand, n);
    if (NT_SUCCESS (st)) st = CopyUser (r->pPatchLocationListOut, r->pPatchLocationListIn, (SIZE_T)r->PatchLocationListInSize * sizeof *r->pPatchLocationListOut);
    if (NT_SUCCESS (st)) st = Fix (r->pDmaBuffer, n, r->pAllocationList, r->AllocationListSize, r->pPatchLocationListOut, r->PatchLocationListInSize);
    Note ("Render wynik", (unsigned)st); if (!NT_SUCCESS (st)) return st;
    pv->va = r->pDmaBuffer; pv->size = n; pv->paging = 0;
    r->pDmaBuffer = (UCHAR *)r->pDmaBuffer + n; r->pPatchLocationListOut += r->PatchLocationListInSize;
    return STATUS_SUCCESS;
}
static NTSTATUS Patch (CONST HANDLE h, CONST DXGKARG_PATCH *p)
{
    priv_t *pv = p->pDmaBufferPrivateData; UNREFERENCED_PARAMETER (h);
    Note ("Patch", p->PatchLocationListSubmissionLength);
    if (pv->paging || !pv->va) return STATUS_SUCCESS;
    return Fix (pv->va, pv->size, p->pAllocationList, p->AllocationListSize, p->pPatchLocationList + p->PatchLocationListSubmissionStart, p->PatchLocationListSubmissionLength);
}
static NTSTATUS Submit (CONST HANDLE h, CONST DXGKARG_SUBMITCOMMAND *s)
{
    priv_t *pv = s->pDmaBufferPrivateData; UINT f = s->DmaBufferSubmissionStartOffset, t = s->DmaBufferSubmissionEndOffset;
    if (!pv || !pv->va || t < f || t > pv->size) f = t = 0;         // nothing to do, but the fence must still come back
    return Push (h, s->Flags.Paging ? J_PAGING : J_RENDER, s->SubmissionFenceId, pv ? pv->va : 0, f, t);
}
static NTSTATUS Preempt (CONST HANDLE h, CONST DXGKARG_PREEMPTCOMMAND *p) { return Push (h, J_PREEMPT, p->PreemptionFenceId, 0, 0, 0); }       // reported once everything before it is finished
static NTSTATUS Paging (CONST HANDLE h, DXGKARG_BUILDPAGINGBUFFER *b)
{
    priv_t *pv = b->pDmaBufferPrivateData; UNREFERENCED_PARAMETER (h); Note ("BuildPagingBuffer", (unsigned)b->Operation);
    if (b->Operation != DXGK_OPERATION_FILL && b->Operation != DXGK_OPERATION_TRANSFER) return STATUS_SUCCESS;          // the "aperture" is only ever read by the processor, nothing to map
    if (b->DmaSize < sizeof *b) return STATUS_GRAPHICS_INSUFFICIENT_DMA_BUFFER;
    if (pv && !(b->DmaSize & (PAGE_SIZE - 1))) { pv->va = b->pDmaBuffer; pv->size = b->DmaSize; pv->paging = 1; }
    RtlCopyMemory (b->pDmaBuffer, b, sizeof *b); b->pDmaBuffer = (UCHAR *)b->pDmaBuffer + sizeof *b;
    return STATUS_SUCCESS;
}
static NTSTATUS Fence (CONST HANDLE h, DXGKARG_QUERYCURRENTFENCE *f) { f->CurrentFence = ((adapter_t *)h)->done; return STATUS_SUCCESS; }
static NTSTATUS Reset (CONST HANDLE h)
{
    adapter_t *a = h; LARGE_INTEGER t; t.QuadPart = -50000000LL;
    INFO ("Windows resetuje karte"); a->drop = TRUE; KeSetEvent (&a->work, 0, FALSE);
    return KeWaitForSingleObject (&a->idle, Executive, KernelMode, FALSE, &t) == STATUS_SUCCESS ? STATUS_SUCCESS : STATUS_UNSUCCESSFUL;      // a single job is limited to about 1.2 s
}
static NTSTATUS Restart (CONST HANDLE h) { ((adapter_t *)h)->drop = FALSE; return STATUS_SUCCESS; }
static NTSTATUS EngineReset (CONST HANDLE h, DXGKARG_RESETENGINE *r) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (r); return STATUS_NOT_SUPPORTED; }     // makes Windows reset the whole card instead
static NTSTATUS EngineStatus (CONST HANDLE h, DXGKARG_QUERYENGINESTATUS *s) { UNREFERENCED_PARAMETER (h); s->EngineStatus.Value = 0; s->EngineStatus.Responsive = 1; return STATUS_SUCCESS; }
static NTSTATUS EngineGroup (CONST HANDLE h, DXGKARG_QUERYDEPENDENTENGINEGROUP *g) { UNREFERENCED_PARAMETER (h); g->DependentNodeOrdinalMask = 1; return STATUS_SUCCESS; }
static NTSTATUS Cancel (CONST HANDLE h, CONST DXGKARG_CANCELCOMMAND *c) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (c); return STATUS_SUCCESS; }
static NTSTATUS Escape (CONST HANDLE h, CONST DXGKARG_ESCAPE *e) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (e); return STATUS_NOT_SUPPORTED; }
static NTSTATUS DbgInfo (CONST HANDLE h, CONST DXGKARG_COLLECTDBGINFO *i) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (i); return STATUS_SUCCESS; }
static NTSTATUS Present (CONST HANDLE h, DXGKARG_PRESENT *p) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (p); return STATUS_NOT_SUPPORTED; }
static NTSTATUS RenderKm (CONST HANDLE h, DXGKARG_RENDER *r) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (r); return STATUS_NOT_SUPPORTED; }
static NTSTATUS Interrupt (CONST HANDLE h, CONST DXGK_INTERRUPT_TYPE t, BOOLEAN on) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (t); UNREFERENCED_PARAMETER (on); return STATUS_NOT_IMPLEMENTED; }
static NTSTATUS FState (CONST HANDLE h, UINT c, UINT f) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (c); UNREFERENCED_PARAMETER (f); return STATUS_SUCCESS; }
static NTSTATUS PowerCtl (CONST HANDLE h, LPCGUID g, PVOID i, SIZE_T ni, PVOID o, SIZE_T no, PSIZE_T r) { UNREFERENCED_PARAMETER (h); UNREFERENCED_PARAMETER (g); UNREFERENCED_PARAMETER (i); UNREFERENCED_PARAMETER (ni); UNREFERENCED_PARAMETER (o); UNREFERENCED_PARAMETER (no); if (r) *r = 0; return STATUS_NOT_SUPPORTED; }

NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    static DRIVER_INITIALIZATION_DATA d; NTSTATUS st = HwInit ();
    if (!NT_SUCCESS (st)) return st;
    RtlZeroMemory (&d, sizeof d); d.Version = DXGKDDI_INTERFACE_VERSION;
    d.DxgkDdiAddDevice = AddDevice; d.DxgkDdiStartDevice = StartDevice; d.DxgkDdiStopDevice = StopDevice; d.DxgkDdiRemoveDevice = RemoveDevice; d.DxgkDdiDispatchIoRequest = IoReq;
    d.DxgkDdiInterruptRoutine = Isr; d.DxgkDdiDpcRoutine = Dpc; d.DxgkDdiQueryChildRelations = Children; d.DxgkDdiQueryChildStatus = ChildStatus; d.DxgkDdiQueryDeviceDescriptor = ChildDesc;
    d.DxgkDdiSetPowerState = SetPower; d.DxgkDdiNotifyAcpiEvent = AcpiEvent; d.DxgkDdiResetDevice = ResetDevice; d.DxgkDdiUnload = Unload; d.DxgkDdiQueryInterface = QueryIf; d.DxgkDdiControlEtwLogging = Etw;
    d.DxgkDdiQueryAdapterInfo = Query; d.DxgkDdiCreateDevice = CreateDevice; d.DxgkDdiCreateAllocation = CreateAlloc; d.DxgkDdiDestroyAllocation = DestroyAlloc; d.DxgkDdiDescribeAllocation = Describe;
    d.DxgkDdiGetStandardAllocationDriverData = Standard; d.DxgkDdiPatch = Patch; d.DxgkDdiSubmitCommand = Submit; d.DxgkDdiPreemptCommand = Preempt; d.DxgkDdiBuildPagingBuffer = Paging;
    d.DxgkDdiResetFromTimeout = Reset; d.DxgkDdiRestartFromTimeout = Restart; d.DxgkDdiEscape = Escape; d.DxgkDdiCollectDbgInfo = DbgInfo; d.DxgkDdiQueryCurrentFence = Fence; d.DxgkDdiControlInterrupt = Interrupt;
    d.DxgkDdiDestroyDevice = DestroyDevice; d.DxgkDdiOpenAllocation = OpenAlloc; d.DxgkDdiCloseAllocation = CloseAlloc; d.DxgkDdiRender = Render; d.DxgkDdiPresent = Present;
    d.DxgkDdiCreateContext = CreateContext; d.DxgkDdiDestroyContext = DestroyContext; d.DxgkDdiRenderKm = RenderKm;
    d.DxgkDdiSetPowerComponentFState = FState; d.DxgkDdiQueryDependentEngineGroup = EngineGroup; d.DxgkDdiQueryEngineStatus = EngineStatus; d.DxgkDdiResetEngine = EngineReset; d.DxgkDdiCancelCommand = Cancel;
    d.DxgkDdiPowerRuntimeControlRequest = PowerCtl; d.DxgkDdiGetNodeMetadata = Node;
    st = DxgkInitialize (drv, path, &d);
    if (!NT_SUCCESS (st)) { HwLogHex ("DxgkInitialize", (unsigned)st); HwLog ("KONIEC M23_WDDM_ODRZUCONY\r\n"); HwExit (); }
    return st;
}
