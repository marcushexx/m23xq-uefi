// Keeps the Adreno 619 on and runs commands for programs through \\.\M23GPU (see proto.h). Started by hand ("sc start m23gpu7"), once per boot.
// Programs reach only their part of one 2 MB buffer; the GPU itself sees nothing but that buffer. Touches no display register.
#include <ntddk.h>
#include "gx.h"
#include "proto.h"
NTKERNELAPI BOOLEAN NTAPI SeTokenIsAdmin (PACCESS_TOKEN t);                    // ntifs.h
C_ASSERT (M23_SUBMIT == CTL_CODE (FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS));
C_ASSERT (M23_END == WIN_PAGES * 0x1000);
NTSYSAPI NTSTATUS NTAPI ZwFlushBuffersFile (HANDLE h, PIO_STATUS_BLOCK io);   // declared only in ntifs.h
static struct { u32 pa; volatile UCHAR *va; } P[160]; static int NP; static BOOLEAN Bad;
static HANDLE Log;
static volatile ULONG *At (u32 a)
{
    PHYSICAL_ADDRESS pa; int i;
    for (i = 0; i < NP; i++) if (P[i].pa == (a & ~0xFFFu)) return (volatile ULONG *)(P[i].va + (a & 0xFFF));
    if (NP == 160) { Bad = TRUE; return 0; }
    pa.QuadPart = a & ~0xFFFu;
    P[NP].va = (volatile UCHAR *)MmMapIoSpaceEx (pa, 0x1000, PAGE_READWRITE | PAGE_NOCACHE);
    if (!P[NP].va) { Bad = TRUE; return 0; }
    P[NP].pa = a & ~0xFFFu;
    return (volatile ULONG *)(P[NP++].va + (a & 0xFFF));
}
static u32 Rd (u32 a) { volatile ULONG *p = At (a); return p ? READ_REGISTER_ULONG (p) : 0; }
static void Wr (u32 a, u32 v) { volatile ULONG *p = At (a); if (p) WRITE_REGISTER_ULONG (p, v); }
static void Us (u32 n) { while (n > 50) { KeStallExecutionProcessor (50); n -= 50; } KeStallExecutionProcessor (n); }
static void Put (const char *s)
{
    IO_STATUS_BLOCK io; ULONG n = 0;
    while (s[n]) n++;
    ZwWriteFile (Log, 0, 0, 0, &io, (PVOID)s, n, 0, 0);
}
static void Hex (const char *name, u32 v)
{
    char b[48]; int n = 0, i;
    b[n++] = ' '; b[n++] = ' ';
    while (*name) b[n++] = *name++;
    b[n++] = ' '; b[n++] = '='; b[n++] = ' ';
    for (i = 28; i >= 0; i -= 4) b[n++] = "0123456789ABCDEF"[(v >> i) & 15];
    b[n++] = '\r'; b[n++] = '\n'; b[n] = 0;
    Put (b);
}
static u32 R[X_MAX];
static const char *const N[X_MAX] = { "blad", "CX", "zegar_GMU", "napiecia", "glosy", "SMMU_1", "fw_wersja", "fw_start", "oob", "stan_mocy", "GX", "RBBM", "scratch0", "scratch1", "smmu_blad", "uspienie", "rsc", "zostalo", "sqe_wersja", "oob_gpu", "rptr", "gpu_wpis0", "gpu_wpis1", "zegar_kHz", "irq", "cp_int", "smmu_adres", "zatrzymany", "wiadomosc", "zegar_blad", "gmu_irq", "bezczynny", "scm", "pas_gpu", "pas_init", "pas_pamiec", "pas_start", "tryb_ok", "ram0", "ram1", "ram2", "pas_pamiec1", "zap_adres", "wypelnianie_ok", "trojkat_ok", "piksele_trojkata", "zle_piksele", "tlo", "prostokat", "srodek", "zajety", "cp_stan" };
static const unsigned char show[] = { X_FAIL, X_BUSY, X_CPST, X_RBBM, X_RPTR, X_IRQ, X_CPINT, X_FSR, X_FAR, X_GMUIRQ, X_PAUTH, X_SEC, X_MEM0, X_MEM2, X_CYCLES };
static void Step (int k)
{
    static const char *const T[21] = { "tabela napiec", "zegary i zasilanie CX", "pamiec dla GPU", "sterowanie napieciem", "firmware GMU", "zasilanie czesci rysujacej", "rdzenie", "rejestry czesci rysujacej", "wiadomosci dla GMU", "zegar GPU", "przygotowanie procesora polecen", "pierwsze polecenie GPU", "drugie polecenie GPU", "plik zabezpieczen (TrustZone)", "wyjscie z trybu chronionego", "GPU zapisuje w RAM", "zapis przez pamiec podreczna GPU", "oddanie GPU sterownikowi", "zatrzymanie ruchu pamieci", "uspienie GMU", "odciecie zasilania" };
    char b[9] = "Krok 00 "; IO_STATUS_BLOCK io; LARGE_INTEGER t;
    if (k == 18) for (int i = 0; i < (int)sizeof show; i++) Hex (N[show[i]], R[show[i]]);   // before the risky shutdown
    b[5] = (char)('0' + k / 10); b[6] = (char)('0' + k % 10); Put (b); Put (T[k - 1]); Put ("\r\n");
    ZwFlushBuffersFile (Log, &io);
    if (k > 17) return;
    t.QuadPart = -2000000; KeDelayExecutionThread (KernelMode, FALSE, &t);   // 0.2 s
}
// SMC with the Qualcomm rule that x6 is kept when TrustZone asks to continue an interrupted call (x0 = 1)
static u64 Smc (u32 fn, u64 info, u64 a, u64 b, u64 c, u64 *r1)
{
    u64 f = fn, s6 = 0; int busy = 0; ULONG n;
    for (n = 0; n < 1000000; n++)
    {
        register u64 x0 __asm__ ("x0") = f; register u64 x1 __asm__ ("x1") = info; register u64 x2 __asm__ ("x2") = a; register u64 x3 __asm__ ("x3") = b;
        register u64 x4 __asm__ ("x4") = c; register u64 x5 __asm__ ("x5") = 0; register u64 x6 __asm__ ("x6") = s6; register u64 x7 __asm__ ("x7") = 0;
        __asm__ volatile ("dsb sy\n\tsmc #0\n\tisb" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x6), "+r"(x7) : :
            "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "memory", "cc");
        *r1 = x1;
        if (x0 == 1) { f = 1; s6 = x6; continue; }
        if ((LONG)x0 == -12 && busy++ < 20) { LARGE_INTEGER t; t.QuadPart = -300000; KeDelayExecutionThread (KernelMode, FALSE, &t); f = fn; s6 = 0; continue; }
        return x0;
    }
    return 0xFFFF;
}
static ULONG Load (PCWSTR name, void *to, ULONG room);
static NTSTATUS Open (PCWSTR name, BOOLEAN write, HANDLE *h)
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; IO_STATUS_BLOCK io;
    RtlInitUnicodeString (&s, name);
    InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    return ZwCreateFile (h, (write ? FILE_APPEND_DATA : FILE_READ_DATA) | SYNCHRONIZE, &o, &io, 0, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ,
        write ? FILE_OVERWRITE_IF : FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE | (write ? FILE_WRITE_THROUGH : 0), 0, 0);
}
static ULONG Load (PCWSTR name, void *to, ULONG room)
{
    HANDLE h; IO_STATUS_BLOCK io; NTSTATUS st = Open (name, FALSE, &h);
    if (!NT_SUCCESS (st)) return 0;
    st = ZwReadFile (h, 0, 0, 0, &io, to, room, 0, 0); ZwClose (h);
    return NT_SUCCESS (st) ? (ULONG)io.Information : 0;
}
static void Nap (void) { LARGE_INTEGER t; t.QuadPart = -10000; KeDelayExecutionThread (KernelMode, FALSE, &t); }
static gx_t Gx; static void *Buf; static PDEVICE_OBJECT Dev; static KEVENT Lock; static BOOLEAN Live; static ULONG Count;
static UCHAR __declspec (align (8)) Fw[0x8004], Sqe[0x14004], Mdt[0x2004], B02[0x1004];
static void Enter (void) { KeEnterCriticalRegion (); KeWaitForSingleObject (&Lock, Executive, KernelMode, FALSE, 0); }
static void Leave (void) { KeSetEvent (&Lock, 0, FALSE); KeLeaveCriticalRegion (); }
static void Stop (void)             // with the lock held
{
    IO_STATUS_BLOCK io;
    if (!Live) return;
    Live = FALSE; Hex ("obrazki_i_polecenia", Count);
    gx_stop (&Gx, R);
    Hex ("uspienie", R[X_SLUMBER]); Hex ("zostalo", R[X_LEFT]);
    Put (R[X_FAIL] ? "GPU WYLACZONE PO BLEDZIE\r\n" : "GPU WYLACZONE\r\n"); ZwFlushBuffersFile (Log, &io);
}
static NTSTATUS Done (PIRP irp, NTSTATUS st, ULONG_PTR n) { irp->IoStatus.Status = st; irp->IoStatus.Information = n; IoCompleteRequest (irp, IO_NO_INCREMENT); return st; }
static NTSTATUS Dispatch (PDEVICE_OBJECT dev, PIRP irp)
{
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation (irp); NTSTATUS st = STATUS_SUCCESS; ULONG_PTR out = 0;
    UNREFERENCED_PARAMETER (dev);
    switch (s->MajorFunction)
    {
    case IRP_MJ_CREATE:
    {
        SECURITY_SUBJECT_CONTEXT c; PACCESS_TOKEN tk; BOOLEAN ok;
        SeCaptureSubjectContext (&c); SeLockSubjectContext (&c);
        tk = c.ClientToken ? c.ClientToken : c.PrimaryToken; ok = SeTokenIsAdmin (tk) && (!c.ClientToken || c.ImpersonationLevel >= SecurityImpersonation);
        SeUnlockSubjectContext (&c); SeReleaseSubjectContext (&c);
        if (!ok) st = STATUS_ACCESS_DENIED;
        break;
    }
    case IRP_MJ_CLOSE: case IRP_MJ_CLEANUP: break;
    case IRP_MJ_SHUTDOWN: Enter (); Stop (); Leave (); break;
    case IRP_MJ_READ: case IRP_MJ_WRITE:
    {
        BOOLEAN rd = s->MajorFunction == IRP_MJ_READ; ULONG n = rd ? s->Parameters.Read.Length : s->Parameters.Write.Length, i;
        LONGLONG at = rd ? s->Parameters.Read.ByteOffset.QuadPart : s->Parameters.Write.ByteOffset.QuadPart; ULONG *u;
        if (at < M23_USER || at >= M23_END || (at & 3) || (n & 3) || n > M23_END - at) { st = STATUS_INVALID_PARAMETER; break; }
        if (!n) break;
        u = irp->MdlAddress ? (ULONG *)MmGetSystemAddressForMdlSafe (irp->MdlAddress, NormalPagePriority | MdlMappingNoExecute) : 0;
        if (!u || ((ULONG_PTR)u & 3)) { st = u ? STATUS_DATATYPE_MISALIGNMENT : STATUS_INSUFFICIENT_RESOURCES; break; }
        Enter ();
        if (!Live) st = STATUS_DEVICE_NOT_READY;
        else
        {
            volatile u32 *w = Gx.buf + 1024 * 3 + (ULONG)at / 4;
            i = 0;
            if (!(((ULONG_PTR)u | (ULONG_PTR)w) & 7)) for (; i + 2 <= n / 4; i += 2) if (rd) *(ULONG64 *)(u + i) = *(volatile ULONG64 *)(w + i); else *(volatile ULONG64 *)(w + i) = *(ULONG64 *)(u + i);
            for (; i < n / 4; i++) if (rd) u[i] = w[i]; else w[i] = u[i];
            out = n;
        }
        Leave ();
        break;
    }
    case IRP_MJ_DEVICE_CONTROL:
    {
        m23_submit_t q; m23_done_t *d = (m23_done_t *)irp->AssociatedIrp.SystemBuffer; LARGE_INTEGER f, a, b; int k;
        if (s->Parameters.DeviceIoControl.IoControlCode != M23_SUBMIT) { st = STATUS_INVALID_DEVICE_REQUEST; break; }
        if (s->Parameters.DeviceIoControl.InputBufferLength != sizeof q || s->Parameters.DeviceIoControl.OutputBufferLength != sizeof *d) { st = STATUS_INVALID_PARAMETER; break; }
        q = *(m23_submit_t *)d;
        Enter ();
        if (!Live) st = STATUS_DEVICE_NOT_READY;
        else
        {
            a = KeQueryPerformanceCounter (&f); k = gx_submit (&Gx, R, q.offset, q.words); b = KeQueryPerformanceCounter (0);
            if (!k) st = STATUS_INVALID_PARAMETER;
            else
            {
                d->ok = k > 0; d->us = (ULONG)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart); d->number = ++Count; d->state = k > 0 ? 0 : R[X_BUSY]; out = sizeof *d;
                if (k < 0) { Put ("GPU STANELO\r\n"); Stop (); }
            }
        }
        Leave ();
        break;
    }
    default: st = STATUS_INVALID_DEVICE_REQUEST;
    }
    return Done (irp, st, out);
}
static void Clean (void)
{
    IO_STATUS_BLOCK io; int i;
    if (Buf && !R[X_LEFT] && R[X_SCM] != 1) MmFreeContiguousMemorySpecifyCache (Buf, BUF_PAGES * 0x1000, MmNonCached);     // after TrustZone has seen the buffer it stays reserved until the next boot
    for (i = 0; i < NP; i++) MmUnmapIoSpace ((PVOID)P[i].va, 0x1000);
    ZwFlushBuffersFile (Log, &io); ZwClose (Log);
}
static VOID Unload (PDRIVER_OBJECT d)
{
    UNICODE_STRING s; UNREFERENCED_PARAMETER (d);
    IoUnregisterShutdownNotification (Dev);
    RtlInitUnicodeString (&s, L"\\??\\M23GPU"); IoDeleteSymbolicLink (&s);
    Enter (); Stop (); Leave ();
    IoDeleteDevice (Dev); Clean ();
}
C_ASSERT (RTL_NUMBER_OF (N) == X_MAX);
NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    HANDLE k; IO_STATUS_BLOCK io; UNICODE_STRING s, l; OBJECT_ATTRIBUTES o; ULONG disp = 0; NTSTATUS st; volatile u32 *zap; int i; PHYSICAL_ADDRESS lo, hi, no;
    UNREFERENCED_PARAMETER (path);
    st = Open (L"\\??\\C:\\m23gpu7\\log.txt", TRUE, &Log); if (!NT_SUCCESS (st)) return st;
    Put ("M23 GPU sterownik 7\r\n");
    KeInitializeEvent (&Lock, SynchronizationEvent, TRUE);
    Gx.fw_size = Load (L"\\??\\C:\\m23gpu7\\a619_gmu.bin", Fw, sizeof Fw); Gx.sqe_size = Load (L"\\??\\C:\\m23gpu7\\a630_sqe.fw", Sqe, sizeof Sqe);
    Gx.mdt_size = Load (L"\\??\\C:\\m23gpu7\\a615_zap.mdt", Mdt, sizeof Mdt); Gx.b02_size = Load (L"\\??\\C:\\m23gpu7\\a615_zap.b02", B02, sizeof B02);
    lo.QuadPart = 0; hi.QuadPart = 0xFFFFFFFF; no.QuadPart = 0;
    if (Gx.fw_size && Gx.sqe_size && Gx.mdt_size && Gx.b02_size) Buf = MmAllocateContiguousMemorySpecifyCache (BUF_PAGES * 0x1000, lo, hi, no, MmNonCached);
    if (!Buf) { Put ("Brak firmware albo pamieci.\r\nKONIEC M23_GPU7_BLAD\r\n"); Clean (); return STATUS_INSUFFICIENT_RESOURCES; }
    for (i = 0; i < BUF_PAGES * 1024; i++) ((volatile u32 *)Buf)[i] = 0;
    RtlInitUnicodeString (&s, L"\\Device\\M23GPU"); RtlInitUnicodeString (&l, L"\\??\\M23GPU");
    st = IoCreateDevice (drv, 0, &s, FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, TRUE, &Dev);
    if (!NT_SUCCESS (st)) { Put ("Brak urzadzenia.\r\nKONIEC M23_GPU7_BLAD\r\n"); Clean (); return st; }
    Dev->Flags |= DO_DIRECT_IO;
    // once per boot: the power sequencer is left asleep and needs a different start the second time
    RtlInitUnicodeString (&s, L"\\Registry\\Machine\\SOFTWARE\\M23Gpu2Ran");
    InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = ZwCreateKey (&k, KEY_READ, &o, 0, 0, REG_OPTION_VOLATILE, &disp);
    if (NT_SUCCESS (st)) ZwClose (k);
    if (!NT_SUCCESS (st) || disp != REG_CREATED_NEW_KEY) { Put ("GPU juz bylo wlaczane. Zrestartuj telefon i sprobuj znowu.\r\nKONIEC M23_GPU7_POWTORKA\r\n"); IoDeleteDevice (Dev); Clean (); return STATUS_DEVICE_BUSY; }
    lo.QuadPart = ZAP_PA & ~0xFFFu; zap = (volatile u32 *)MmMapIoSpaceEx (lo, 0x3000, PAGE_READWRITE | PAGE_NOCACHE);
    if (!zap) { Put ("KONIEC M23_GPU7_BLAD\r\n"); IoDeleteDevice (Dev); Clean (); return STATUS_INSUFFICIENT_RESOURCES; }
    Gx.rd = Rd; Gx.wr = Wr; Gx.us = Us; Gx.nap = Nap; Gx.step = Step; Gx.fw = (const u32 *)Fw; Gx.sqe = (const u32 *)Sqe; Gx.mdt = (const u32 *)Mdt; Gx.b02 = (const u32 *)B02;
    Gx.buf = (volatile u32 *)Buf; Gx.buf_pa = (u64)MmGetPhysicalAddress (Buf).QuadPart; Gx.smc = Smc; Gx.zap = zap + (ZAP_PA & 0xFFF) / 4;
    i = gx_start (&Gx, R);
    MmUnmapIoSpace ((PVOID)zap, 0x3000); Gx.zap = 0;
    if (!i && Bad) { gx_stop (&Gx, R); i = 99; }
    if (!i)
    {
        Live = TRUE;
        for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) drv->MajorFunction[i] = Dispatch;
        st = IoRegisterShutdownNotification (Dev);
        if (NT_SUCCESS (st)) { RtlInitUnicodeString (&s, L"\\Device\\M23GPU"); st = IoCreateSymbolicLink (&l, &s); if (!NT_SUCCESS (st)) IoUnregisterShutdownNotification (Dev); }
        if (NT_SUCCESS (st))
        {
            drv->DriverUnload = Unload;
            Hex ("zegar_kHz", R[X_CYCLES]); Put ("KONIEC M23_GPU7_WLACZONE\r\n"); ZwFlushBuffersFile (Log, &io);
            return STATUS_SUCCESS;
        }
        Stop (); i = 98;
    }
    for (disp = 0; disp < X_MAX; disp++) Hex (N[disp], R[disp]);
    Put ("KONIEC M23_GPU7_STOP\r\n"); IoDeleteDevice (Dev); Clean ();
    return STATUS_UNSUCCESSFUL;
}
