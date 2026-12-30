// Runs gx_run once per boot while loading ("sc start"). Each step goes to C:\m23gpu3\log.txt before it runs. Touches no display register.
#include <ntddk.h>
#include "gx.h"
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
static const char *const N[X_MAX] = { "blad", "CX", "zegar_GMU", "napiecia", "glosy", "SMMU_1", "fw_wersja", "fw_start", "oob", "stan_mocy", "GX", "RBBM", "scratch0", "scratch1", "smmu_blad", "uspienie", "rsc", "zostalo", "sqe_wersja", "oob_gpu", "rptr", "gpu_wpis0", "gpu_wpis1", "zegar_kHz", "irq", "cp_int", "smmu_adres", "zatrzymany", "wiadomosc", "zegar_blad", "gmu_irq", "bezczynny" };
static void Step (int k)
{
    static const unsigned char show[] = { X_FAIL, X_GPUOOB, X_HFI, X_DCVS, X_RBBM, X_RPTR, X_CPSCR0, X_CPSCR1, X_CYCLES, X_IRQ, X_CPINT, X_FSR, X_GMUIRQ };
    static const char *const T[17] = { "tabela napiec", "zegary i zasilanie CX", "pamiec dla GPU", "sterowanie napieciem", "firmware GMU", "zasilanie czesci rysujacej", "rdzenie", "rejestry czesci rysujacej", "wiadomosci dla GMU", "zegar GPU", "przygotowanie procesora polecen", "pierwsze polecenie GPU", "drugie polecenie GPU", "oddanie GPU sterownikowi", "zatrzymanie ruchu pamieci", "uspienie GMU", "odciecie zasilania" };
    char b[9] = "Krok 00 "; IO_STATUS_BLOCK io; LARGE_INTEGER t;
    if (k == 14) for (int i = 0; i < (int)sizeof show; i++) Hex (N[show[i]], R[show[i]]);   // before the risky shutdown
    b[5] = (char)('0' + k / 10); b[6] = (char)('0' + k % 10); Put (b); Put (T[k - 1]); Put ("\r\n");
    ZwFlushBuffersFile (Log, &io);
    if (k > 14) return;
    t.QuadPart = -20000000; KeDelayExecutionThread (KernelMode, FALSE, &t);   // 2 s, so the screen shows the step first
}
static NTSTATUS Open (PCWSTR name, BOOLEAN write, HANDLE *h)
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; IO_STATUS_BLOCK io;
    RtlInitUnicodeString (&s, name);
    InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    return ZwCreateFile (h, (write ? FILE_APPEND_DATA : FILE_READ_DATA) | SYNCHRONIZE, &o, &io, 0, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ,
        write ? FILE_OVERWRITE_IF : FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE | (write ? FILE_WRITE_THROUGH : 0), 0, 0);
}
static VOID Unload (PDRIVER_OBJECT d) { UNREFERENCED_PARAMETER (d); }

NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    static __declspec (align (8)) UCHAR Fw[0x8004], Sqe[0x14004]; ULONG sn = 0, fn = 0;
    HANDLE h, k; IO_STATUS_BLOCK io; UNICODE_STRING s; OBJECT_ATTRIBUTES o; ULONG disp = 0; NTSTATUS st; u32 *r = R; int i; gx_t g; void *buf = 0;
    PHYSICAL_ADDRESS lo, hi, no;
    UNREFERENCED_PARAMETER (path);
    drv->DriverUnload = Unload;
    st = Open (L"\\??\\C:\\m23gpu3\\log.txt", TRUE, &Log); if (!NT_SUCCESS (st)) return st;
    Put ("M23 GPU test 3 wersja 3\r\n");
    // once per boot: the power sequencer is left asleep and needs a different start the second time
    RtlInitUnicodeString (&s, L"\\Registry\\Machine\\SOFTWARE\\M23Gpu2Ran");
    InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = ZwCreateKey (&k, KEY_READ, &o, 0, 0, REG_OPTION_VOLATILE, &disp);
    if (NT_SUCCESS (st)) ZwClose (k);
    if (!NT_SUCCESS (st) || disp != REG_CREATED_NEW_KEY) { Put ("Test juz byl. Zrestartuj telefon i sprobuj znowu.\r\nKONIEC M23_GPU3_POWTORKA\r\n"); goto end; }
    st = Open (L"\\??\\C:\\m23gpu3\\a619_gmu.bin", FALSE, &h);
    if (NT_SUCCESS (st)) { st = ZwReadFile (h, 0, 0, 0, &io, Fw, sizeof Fw, 0, 0); fn = (ULONG)io.Information; ZwClose (h); }
    if (NT_SUCCESS (st)) st = Open (L"\\??\\C:\\m23gpu3\\a630_sqe.fw", FALSE, &h);
    if (NT_SUCCESS (st)) { st = ZwReadFile (h, 0, 0, 0, &io, Sqe, sizeof Sqe, 0, 0); sn = (ULONG)io.Information; ZwClose (h); }
    lo.QuadPart = 0; hi.QuadPart = 0xFFFFFFFF; no.QuadPart = 0;
    if (NT_SUCCESS (st)) buf = MmAllocateContiguousMemorySpecifyCache (BUF_PAGES * 0x1000, lo, hi, no, MmNonCached);
    if (!buf) { Put ("Brak firmware albo pamieci.\r\nKONIEC M23_GPU3_BLAD\r\n"); goto end; }
    RtlZeroMemory (buf, BUF_PAGES * 0x1000);
    g.rd = Rd; g.wr = Wr; g.us = Us; g.step = Step; g.fw = (const u32 *)Fw; g.fw_size = fn; g.sqe = (const u32 *)Sqe; g.sqe_size = sn;
    g.buf = (volatile u32 *)buf; g.buf_pa = (u64)MmGetPhysicalAddress (buf).QuadPart;
    gx_run (&g, r);
    for (i = 0; i < X_MAX; i++) Hex (N[i], r[i]);
    Put (Bad ? "KONIEC M23_GPU3_BLAD mapowanie\r\n" : r[X_FAIL] ? "KONIEC M23_GPU3_STOP\r\n" : "KONIEC M23_GPU3_OK\r\n");
    if (!r[X_LEFT]) MmFreeContiguousMemorySpecifyCache (buf, BUF_PAGES * 0x1000, MmNonCached);
end:
    for (i = 0; i < NP; i++) MmUnmapIoSpace ((PVOID)P[i].va, 0x1000);
    ZwFlushBuffersFile (Log, &io); ZwClose (Log);
    return STATUS_SUCCESS;
}
