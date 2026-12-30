// Runs gx_run once per boot while loading ("sc start"). Each step goes to C:\m23gpu5\log.txt before it runs. Touches no display register.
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
static const char *const N[X_MAX] = { "blad", "CX", "zegar_GMU", "napiecia", "glosy", "SMMU_1", "fw_wersja", "fw_start", "oob", "stan_mocy", "GX", "RBBM", "scratch0", "scratch1", "smmu_blad", "uspienie", "rsc", "zostalo", "sqe_wersja", "oob_gpu", "rptr", "gpu_wpis0", "gpu_wpis1", "zegar_kHz", "irq", "cp_int", "smmu_adres", "zatrzymany", "wiadomosc", "zegar_blad", "gmu_irq", "bezczynny", "scm", "pas_gpu", "pas_init", "pas_pamiec", "pas_start", "tryb_ok", "ram0", "ram1", "ram2", "pas_pamiec1", "zap_adres", "wypelnianie_ok", "trojkat_ok", "piksele_trojkata", "zle_piksele", "tlo", "prostokat", "srodek", "zajety", "cp_stan" };
static const unsigned char show[] = { X_FAIL, X_FILL, X_TRI, X_TRIPX, X_BADPX, X_PIX0, X_PIX1, X_PIX2, X_BUSY, X_CPST, X_RBBM, X_RPTR, X_IRQ, X_CPINT, X_FSR, X_FAR, X_GMUIRQ, X_PAUTH, X_SEC, X_MEM0, X_MEM2, X_CYCLES };
static void Step (int k)
{
    static const char *const T[23] = { "tabela napiec", "zegary i zasilanie CX", "pamiec dla GPU", "sterowanie napieciem", "firmware GMU", "zasilanie czesci rysujacej", "rdzenie", "rejestry czesci rysujacej", "wiadomosci dla GMU", "zegar GPU", "przygotowanie procesora polecen", "pierwsze polecenie GPU", "drugie polecenie GPU", "plik zabezpieczen (TrustZone)", "wyjscie z trybu chronionego", "GPU zapisuje w RAM", "zapis przez pamiec podreczna GPU", "obrazek 1: wypelnianie kolorem", "obrazek 2: trojkat", "oddanie GPU sterownikowi", "zatrzymanie ruchu pamieci", "uspienie GMU", "odciecie zasilania" };
    char b[9] = "Krok 00 "; IO_STATUS_BLOCK io; LARGE_INTEGER t;
    if (k == 20) for (int i = 0; i < (int)sizeof show; i++) Hex (N[show[i]], R[show[i]]);   // before the risky shutdown
    b[5] = (char)('0' + k / 10); b[6] = (char)('0' + k % 10); Put (b); Put (T[k - 1]); Put ("\r\n");
    ZwFlushBuffersFile (Log, &io);
    if (k > 20) return;
    t.QuadPart = -20000000; KeDelayExecutionThread (KernelMode, FALSE, &t);   // 2 s, so the screen shows the step first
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
// The picture as a BMP, every pixel doubled, so the user can see what the GPU drew
static void Picture (volatile u32 *p)
{
    static UCHAR b[54 + 512 * 512 * 3]; HANDLE h; IO_STATUS_BLOCK io; int x, y; UCHAR *q = b + 54; ULONG v;
    static const ULONG head[13] = { 54 + 512 * 512 * 3, 0, 54, 40, 512, 512, 1 | 24 << 16, 0, 512 * 512 * 3, 2835, 2835, 0, 0 };
    b[0] = 'B'; b[1] = 'M'; RtlCopyMemory (b + 2, head, 52);
    for (y = 511; y >= 0; y--) for (x = 0; x < 512; x++) { if (!(x & 1)) v = p[(y / 2) * 256 + x / 2]; *q++ = (UCHAR)(v >> 16); *q++ = (UCHAR)(v >> 8); *q++ = (UCHAR)v; }
    if (!NT_SUCCESS (Open (L"\\??\\C:\\m23gpu5\\obraz.bmp", TRUE, &h))) return;
    ZwWriteFile (h, 0, 0, 0, &io, b, sizeof b, 0, 0); ZwClose (h);
}
static VOID Unload (PDRIVER_OBJECT d) { UNREFERENCED_PARAMETER (d); }

C_ASSERT (RTL_NUMBER_OF (N) == X_MAX);
NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    static __declspec (align (8)) UCHAR Fw[0x8004], Sqe[0x14004], Mdt[0x2004], B02[0x1004]; volatile u32 *zap = 0; ULONG sn = 0, fn = 0;
    HANDLE h, k; IO_STATUS_BLOCK io; UNICODE_STRING s; OBJECT_ATTRIBUTES o; ULONG disp = 0; NTSTATUS st; u32 *r = R; int i; gx_t g; void *buf = 0;
    PHYSICAL_ADDRESS lo, hi, no;
    UNREFERENCED_PARAMETER (path);
    drv->DriverUnload = Unload;
    st = Open (L"\\??\\C:\\m23gpu5\\log.txt", TRUE, &Log); if (!NT_SUCCESS (st)) return st;
    Put ("M23 GPU test 5+6\r\n");
    // once per boot: the power sequencer is left asleep and needs a different start the second time
    RtlInitUnicodeString (&s, L"\\Registry\\Machine\\SOFTWARE\\M23Gpu2Ran");
    InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = ZwCreateKey (&k, KEY_READ, &o, 0, 0, REG_OPTION_VOLATILE, &disp);
    if (NT_SUCCESS (st)) ZwClose (k);
    if (!NT_SUCCESS (st) || disp != REG_CREATED_NEW_KEY) { Put ("Test juz byl. Zrestartuj telefon i sprobuj znowu.\r\nKONIEC M23_GPU5_POWTORKA\r\n"); goto end; }
    st = Open (L"\\??\\C:\\m23gpu5\\a619_gmu.bin", FALSE, &h);
    if (NT_SUCCESS (st)) { st = ZwReadFile (h, 0, 0, 0, &io, Fw, sizeof Fw, 0, 0); fn = (ULONG)io.Information; ZwClose (h); }
    if (NT_SUCCESS (st)) st = Open (L"\\??\\C:\\m23gpu5\\a630_sqe.fw", FALSE, &h);
    if (NT_SUCCESS (st)) { st = ZwReadFile (h, 0, 0, 0, &io, Sqe, sizeof Sqe, 0, 0); sn = (ULONG)io.Information; ZwClose (h); }
    lo.QuadPart = 0; hi.QuadPart = 0xFFFFFFFF; no.QuadPart = 0;
    if (NT_SUCCESS (st)) buf = MmAllocateContiguousMemorySpecifyCache (BUF_PAGES * 0x1000, lo, hi, no, MmNonCached);
    if (!buf) { Put ("Brak firmware albo pamieci.\r\nKONIEC M23_GPU5_BLAD\r\n"); goto end; }
    RtlZeroMemory (buf, BUF_PAGES * 0x1000);
    g.rd = Rd; g.wr = Wr; g.us = Us; g.step = Step; g.fw = (const u32 *)Fw; g.fw_size = fn; g.sqe = (const u32 *)Sqe; g.sqe_size = sn;
    g.buf = (volatile u32 *)buf; g.buf_pa = (u64)MmGetPhysicalAddress (buf).QuadPart;
    g.smc = Smc; g.mdt = (const u32 *)Mdt; g.b02 = (const u32 *)B02;
    g.mdt_size = Load (L"\\??\\C:\\m23gpu5\\a615_zap.mdt", Mdt, sizeof Mdt); g.b02_size = Load (L"\\??\\C:\\m23gpu5\\a615_zap.b02", B02, sizeof B02);
    lo.QuadPart = ZAP_PA & ~0xFFFu; zap = (volatile u32 *)MmMapIoSpaceEx (lo, 0x3000, PAGE_READWRITE | PAGE_NOCACHE);
    if (!zap || !g.mdt_size || !g.b02_size) { Put ("Brak pliku zabezpieczen.\r\nKONIEC M23_GPU5_BLAD\r\n"); goto end; }
    g.zap = zap + (ZAP_PA & 0xFFF) / 4;
    gx_run (&g, r);
    for (i = 0; i < X_MAX; i++) { int s1 = 0; for (int q = 0; q < (int)sizeof show; q++) s1 |= show[q] == i; if (!s1) Hex (N[i], r[i]); }
    if (r[X_FILL] || r[X_BADPX] || r[X_TRIPX]) Picture (g.buf + IMG_WORD);
    Put (r[X_FILL] ? "WYPELNIANIE: OK\r\n" : "WYPELNIANIE: NIE\r\n"); Put (r[X_TRI] ? "TROJKAT: OK\r\n" : "TROJKAT: NIE\r\n");
    Put (Bad ? "KONIEC M23_GPU5_BLAD mapowanie\r\n" : r[X_FAIL] ? "KONIEC M23_GPU5_STOP\r\n" : "KONIEC M23_GPU5_OK\r\n");
    if (!r[X_LEFT] && r[X_SCM] != 1) MmFreeContiguousMemorySpecifyCache (buf, BUF_PAGES * 0x1000, MmNonCached);
end:
    if (zap) MmUnmapIoSpace ((PVOID)zap, 0x3000);
    for (i = 0; i < NP; i++) MmUnmapIoSpace ((PVOID)P[i].va, 0x1000);
    ZwFlushBuffersFile (Log, &io); ZwClose (Log);
    return STATUS_SUCCESS;
}
