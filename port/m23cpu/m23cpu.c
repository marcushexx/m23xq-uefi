// CPU speed for Windows on the M23. Started by hand ("sc start m23cpu"), works until a restart. Writes two registers only: the wanted table row of each cluster.
#include <ntddk.h>
#include "cpu.h"
NTSYSAPI NTSTATUS NTAPI ZwFlushBuffersFile (HANDLE h, PIO_STATUS_BLOCK io);
NTSYSAPI NTSTATUS NTAPI ZwDeleteFile (POBJECT_ATTRIBUTES o);
NTSYSAPI NTSTATUS NTAPI ZwQuerySystemInformation (ULONG cls, PVOID out, ULONG n, PULONG got);
typedef struct { LARGE_INTEGER idle, kernel, user, dpc, irq; ULONG irqs; } perf_t;      // SystemProcessorPerformanceInformation (8); kernel includes idle
C_ASSERT (sizeof (perf_t) == 48);
static struct { u32 pa; volatile UCHAR *va; } P[8]; static int NP; static HANDLE Log; static cpu_t C; static PDEVICE_OBJECT Dev; static KEVENT Quit; static PVOID Thread;
static ULONG Cores[2], Last[2][2]; static KEVENT Lock; static BOOLEAN Ended;
static BOOLEAN Map (u32 a)
{
    PHYSICAL_ADDRESS pa; pa.QuadPart = a; P[NP].pa = a; P[NP].va = (volatile UCHAR *)MmMapIoSpaceEx (pa, 0x1000, PAGE_READWRITE | PAGE_NOCACHE);
    if (!P[NP].va) return FALSE; NP++; return TRUE;
}
static volatile ULONG *At (u32 a) { int i; for (i = 0; i < NP; i++) if (P[i].pa == (a & ~0xFFFu)) return (volatile ULONG *)(P[i].va + (a & 0xFFF)); return 0; }
static u32 Rd (u32 a) { volatile ULONG *p = At (a); return p ? READ_REGISTER_ULONG (p) : 0; }
static void Wr (u32 a, u32 v) { volatile ULONG *p = At (a); if (p) WRITE_REGISTER_ULONG (p, v); }
static void Sleep_ (int ms) { LARGE_INTEGER t; t.QuadPart = -10000LL * ms; KeDelayExecutionThread (KernelMode, FALSE, &t); }
static void Wait (void) { Sleep_ (20); }
static void Put (const char *s) { IO_STATUS_BLOCK io; ULONG n = 0; while (s[n]) n++; ZwWriteFile (Log, 0, 0, 0, &io, (PVOID)s, n, 0, 0); }
static void Flush (void) { IO_STATUS_BLOCK io; ZwFlushBuffersFile (Log, &io); }
static int Num (char *b, u32 v) { char t[12]; int n = 0, i; do t[n++] = (char)('0' + v % 10); while (v /= 10); for (i = 0; i < n; i++) b[i] = t[n - 1 - i]; return n; }
static void Say (const char *s, int d, u32 v)
{
    char b[96]; int n = 0; const char *w = d == 0 ? "male:   " : d == 1 ? "duze:   " : "";
    while (*w) b[n++] = *w++; while (*s && n < 70) b[n++] = *s++; b[n++] = ' '; n += Num (b + n, v); b[n++] = '\r'; b[n++] = '\n'; b[n] = 0; Put (b); Flush ();
}
// A crash leaves this file behind, and then nothing starts by itself any more; cpu.cmd removes it
static NTSTATUS Mark (void)
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; IO_STATUS_BLOCK io; HANDLE h; NTSTATUS st;
    RtlInitUnicodeString (&s, L"\\??\\C:\\m23cpu\\proba.txt"); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = ZwCreateFile (&h, FILE_APPEND_DATA | SYNCHRONIZE, &o, &io, 0, FILE_ATTRIBUTE_NORMAL, 0, FILE_CREATE, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE | FILE_WRITE_THROUGH, 0, 0);
    if (NT_SUCCESS (st)) { ZwWriteFile (h, 0, 0, 0, &io, "proba\r\n", 7, 0, 0); ZwFlushBuffersFile (h, &io); ZwClose (h); } return st;
}
static void Unmark (void) { UNICODE_STRING s; OBJECT_ATTRIBUTES o; RtlInitUnicodeString (&s, L"\\??\\C:\\m23cpu\\proba.txt"); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0); ZwDeleteFile (&o); }
// real speed: a chain of additions, each waiting for the previous one, takes exactly one cycle per step
static __declspec (noinline) void Chain (ULONG64 n)
{
    ULONG64 x = 0;
    __asm__ volatile ("1:\n\t.rept 64\n\tadd %0, %0, #1\n\t.endr\n\tsubs %1, %1, #1\n\tb.ne 1b" : "+r"(x), "+r"(n) : : "cc");
}
static u32 Speed (ULONG core)
{
    KAFFINITY old = KeSetSystemAffinityThreadEx ((KAFFINITY)1 << core); u32 best = 0; int i;
    for (i = 0; i < 5; i++)
    {
        LARGE_INTEGER a, b, f; KIRQL q; u32 k; KeRaiseIrql (DISPATCH_LEVEL, &q);
        a = KeQueryPerformanceCounter (&f); Chain (16000); b = KeQueryPerformanceCounter (0); KeLowerIrql (q);
        if (b.QuadPart > a.QuadPart) { k = (u32)(16000ULL * 64 * (ULONG64)f.QuadPart / (ULONG64)(b.QuadPart - a.QuadPart) / 1000); if (k > best) best = k; }
    }
    KeRevertToUserAffinityThreadEx (old); return best;
}
static u32 Measure (int d) { return Speed (d ? 6 : 0); }
static BOOLEAN Layout (void)        // Windows cores 0-5 must be the small ones and 6-7 the big ones
{
    ULONG i; BOOLEAN ok = KeQueryActiveProcessorCount (0) == 8;
    for (i = 0; ok && i < 8; i++) { ULONG64 m; KAFFINITY old = KeSetSystemAffinityThreadEx ((KAFFINITY)1 << i); __asm__ volatile ("mrs %0, mpidr_el1" : "=r"(m)); KeRevertToUserAffinityThreadEx (old); if ((m >> 8 & 0xFF) != i) ok = FALSE; }
    return ok;
}
static VOID Worker (PVOID x)
{
    static perf_t a[8], b[8]; ULONG i, n = 0; LARGE_INTEGER t; u32 top[2] = { 0, 0 }; UNREFERENCED_PARAMETER (x);
    t.QuadPart = -600000;           // 60 ms
    RtlZeroMemory (a, sizeof a); ZwQuerySystemInformation (8, a, sizeof a, 0);
    while (KeWaitForSingleObject (&Quit, Executive, KernelMode, FALSE, &t) == STATUS_TIMEOUT)
    {
        u32 busy[2] = { 0, 0 };
        if (NT_SUCCESS (ZwQuerySystemInformation (8, b, sizeof b, 0)))
            for (i = 0; i < 8; i++)
            {
                LONGLONG all = b[i].kernel.QuadPart - a[i].kernel.QuadPart + b[i].user.QuadPart - a[i].user.QuadPart, idle = b[i].idle.QuadPart - a[i].idle.QuadPart; u32 p = all > 0 && idle < all ? (u32)((all - (idle > 0 ? idle : 0)) * 100 / all) : 0;
                if (p > busy[i >= 6]) busy[i >= 6] = p; a[i] = b[i];
            }
        KeWaitForSingleObject (&Lock, Executive, KernelMode, FALSE, 0); if (!Ended) cpu_tick (&C, busy); KeSetEvent (&Lock, 0, FALSE);
        for (i = 0; i < 2; i++) if (C.d[i].khz[C.d[i].cur] > top[i]) top[i] = C.d[i].khz[C.d[i].cur];
        if (n == 1000) Unmark ();       // a good minute without a crash
        if (++n % 160 == 0 && n <= 160 * 60) { int c = cpu_temp (&C); Say ("temperatura", 2, c < 0 ? 0 : (u32)c / 10); Say ("najwyzej MHz", 0, top[0] / 1000); Say ("najwyzej MHz", 1, top[1] / 1000); top[0] = top[1] = 0; }     // about every 10 s, for 10 minutes
    }
    PsTerminateSystemThread (STATUS_SUCCESS);
}
static void End (void) { KeWaitForSingleObject (&Lock, Executive, KernelMode, FALSE, 0); if (!Ended) { Ended = TRUE; cpu_restore (&C); Unmark (); } KeSetEvent (&Lock, 0, FALSE); }
static NTSTATUS Dispatch (PDEVICE_OBJECT dev, PIRP irp)
{
    NTSTATUS st = STATUS_INVALID_DEVICE_REQUEST; UNREFERENCED_PARAMETER (dev);
    if (IoGetCurrentIrpStackLocation (irp)->MajorFunction == IRP_MJ_SHUTDOWN) { End (); st = STATUS_SUCCESS; }
    irp->IoStatus.Status = st; irp->IoStatus.Information = 0; IoCompleteRequest (irp, IO_NO_INCREMENT); return st;
}
static void Clean (void) { int i; Unmark (); if (Dev) IoDeleteDevice (Dev); for (i = 0; i < NP; i++) MmUnmapIoSpace ((PVOID)P[i].va, 0x1000); Flush (); ZwClose (Log); }
static VOID Unload (PDRIVER_OBJECT d)
{
    UNREFERENCED_PARAMETER (d); IoUnregisterShutdownNotification (Dev); KeSetEvent (&Quit, 0, FALSE); KeWaitForSingleObject (Thread, Executive, KernelMode, FALSE, 0); ObDereferenceObject (Thread);
    End (); Clean ();
}
NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    static const char *const why[] = { "", "uklad taktowania jest wylaczony", "nieznana tabela predkosci", "czujniki temperatury nie odpowiadaja", "predkosc wyzsza niz w tabeli" };
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; IO_STATUS_BLOCK io; NTSTATUS st; HANDLE h; int e, d, i; u32 was[2]; UNREFERENCED_PARAMETER (path);
    RtlInitUnicodeString (&s, L"\\??\\C:\\m23cpu\\log.txt"); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = ZwCreateFile (&Log, FILE_APPEND_DATA | SYNCHRONIZE, &o, &io, 0, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OVERWRITE_IF, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE | FILE_WRITE_THROUGH, 0, 0); if (!NT_SUCCESS (st)) return st;
    KeInitializeEvent (&Quit, NotificationEvent, FALSE); KeInitializeEvent (&Lock, SynchronizationEvent, TRUE); Put ("M23 CPU 2\r\n"); Flush ();
    st = Mark (); if (!NT_SUCCESS (st)) { Put ("Poprzedni start skonczyl sie awaria. Uruchom cpu.cmd.\r\nKONIEC M23_CPU_BLAD\r\n"); Flush (); ZwClose (Log); return st; }
    if (!Layout ()) { Put ("Inny uklad rdzeni niz w M23.\r\nKONIEC M23_CPU_BLAD\r\n"); Clean (); return STATUS_NOT_SUPPORTED; }
    was[0] = Measure (0); was[1] = Measure (1); Say ("TERAZ zmierzone MHz", 0, was[0] / 1000); Say ("TERAZ zmierzone MHz", 1, was[1] / 1000);
    if (!Map (0x18323000) || !Map (0x18325000) || !Map (0x18326000) || !Map (0x0C263000)) { Put ("KONIEC M23_CPU_BLAD\r\n"); Clean (); return STATUS_INSUFFICIENT_RESOURCES; }
    C.rd = Rd; C.wr = Wr; C.measure = Measure; C.wait = Wait; C.say = Say;
    e = cpu_read (&C);
    for (d = 0; d < 2; d++) { Say ("krokow w tabeli", d, (u32)C.d[d].n); Say ("krok teraz", d, (u32)C.d[d].first); for (i = 0; i < C.d[d].n; i++) { Say (" MHz", d, C.d[d].khz[i] / 1000); Say ("  mV", d, C.d[d].mv[i]); } }
    if (!e) { Say ("temperatura", 2, (u32)cpu_temp (&C) / 10); e = cpu_raise (&C); }
    if (e) { Put ("Bez zmian: "); Put (why[e]); Put ("\r\nKONIEC M23_CPU_BLAD\r\n"); Clean (); return STATUS_UNSUCCESSFUL; }
    Say ("PRZEDTEM MHz", 0, was[0] / 1000); Say ("PRZEDTEM MHz", 1, was[1] / 1000); Say ("TERAZ DO MHz", 0, C.d[0].khz[C.d[0].top] / 1000); Say ("TERAZ DO MHz", 1, C.d[1].khz[C.d[1].top] / 1000); Say ("temperatura", 2, (u32)cpu_temp (&C) / 10);
    st = IoCreateDevice (drv, 0, 0, FILE_DEVICE_UNKNOWN, 0, FALSE, &Dev);
    if (NT_SUCCESS (st)) { drv->MajorFunction[IRP_MJ_SHUTDOWN] = Dispatch; st = IoRegisterShutdownNotification (Dev); }
    if (NT_SUCCESS (st))
    {
        InitializeObjectAttributes (&o, 0, OBJ_KERNEL_HANDLE, 0, 0); st = PsCreateSystemThread (&h, THREAD_ALL_ACCESS, &o, 0, 0, Worker, 0);
        if (NT_SUCCESS (st)) { ObReferenceObjectByHandle (h, THREAD_ALL_ACCESS, *PsThreadType, KernelMode, &Thread, 0); ZwClose (h); } else IoUnregisterShutdownNotification (Dev);
    }
    if (!NT_SUCCESS (st)) { cpu_restore (&C); Put ("KONIEC M23_CPU_BLAD\r\n"); Clean (); return st; }
    drv->DriverUnload = Unload; Put ("KONIEC M23_CPU_OK\r\n"); Flush (); return STATUS_SUCCESS;
}
