// Hardware side of the WDDM driver: firmware from C:\\m23wddm, start-up as in m23gpu7, log and protection against a crash loop.
#include <ntddk.h>
#include "gx.h"
#include "hw.h"
NTSYSAPI NTSTATUS NTAPI ZwFlushBuffersFile (HANDLE h, PIO_STATUS_BLOCK io);   // declared only in ntifs.h
NTSYSAPI NTSTATUS NTAPI ZwDeleteFile (POBJECT_ATTRIBUTES o);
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
    if (!Log) return;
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
static const char *const N[X_MAX] = { "blad", "CX", "zegar_GMU", "napiecia", "glosy", "SMMU_1", "fw_wersja", "fw_start", "oob", "stan_mocy", "GX", "RBBM", "scratch0", "scratch1", "smmu_blad", "uspienie", "rsc", "zostalo", "sqe_wersja", "oob_gpu", "rptr", "gpu_wpis0", "gpu_wpis1", "zegar_kHz", "irq", "cp_int", "smmu_adres", "zatrzymany", "wiadomosc", "zegar_blad", "gmu_irq", "bezczynny", "scm", "pas_gpu", "pas_init", "pas_pamiec", "pas_start", "tryb_ok", "ram0", "ram1", "ram2", "pas_pamiec1", "zap_adres", "wypelnianie_ok", "trojkat_ok", "piksele_trojkata", "zle_piksele", "tlo", "prostokat", "srodek", "zajety", "cp_stan", "najwyzsza_predkosc", "predkosc", "zegar2_kHz", "zegar3_kHz", "zegar4_kHz" };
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

#define DIR L"\\??\\C:\\m23wddm\\"
static int Late (int begin) { static LONGLONG t0; LONGLONG t = (LONGLONG)KeQueryInterruptTime (); if (begin) t0 = t; return t - t0 > 12000000; }
static gx_t Gx; static void *Buf; static KEVENT Lock; static volatile LONG Live; static BOOLEAN Marked;
static UCHAR __declspec (align (8)) Fw[0x8004], Sqe[0x14004], Mdt[0x2004], B02[0x1004];
static void Enter (void) { KeEnterCriticalRegion (); KeWaitForSingleObject (&Lock, Executive, KernelMode, FALSE, 0); }
static void Leave (void) { KeSetEvent (&Lock, 0, FALSE); KeLeaveCriticalRegion (); }
static void Flush (void) { IO_STATUS_BLOCK io; if (Log) ZwFlushBuffersFile (Log, &io); }
int HwCanLog (void) { return KeGetCurrentIrql () == PASSIVE_LEVEL && !KeAreAllApcsDisabled (); }
void HwLog (const char *s) { Put (s); Flush (); }
void HwLogHex (const char *s, unsigned v) { Hex (s, v); Flush (); }
int HwLive (void) { return Live; }
static void Mhz (const char *s, u32 v) { char b[8]; int n = 0; if (v > 9999) v = 9999; if (v > 999) b[n++] = (char)('0' + v / 1000); if (v > 99) b[n++] = (char)('0' + v / 100 % 10); if (v > 9) b[n++] = (char)('0' + v / 10 % 10); b[n++] = (char)('0' + v % 10); b[n] = 0; Put (s); Put (b); }
static void Lvl (u32 mhz) { Mhz ("proba GPU MHz ", mhz); Put ("\r\n"); Flush (); }
// ---- speed: full while there is work, slower when warm
static u32 Cap; static LONGLONG Looked;
static int Temp (void)              // hotter of the two sensors in the GPU, 0.1 C; 10000 when one is silent
{
    int k, i, n, m = -10000;
    for (k = 13; k <= 14; k++)
    {
        for (i = 0, n = 10000; i < 3 && n == 10000; i++) { u32 v = Rd (0x0C2630A0u + 4 * (u32)k); if (v >> 21 & 1) { n = (int)(v & 0xFFF); if (n & 0x800) n -= 0x1000; } }
        if (n > m) m = n;
    }
    return m;
}
static int Boost (void)             // with the lock held, before a submission
{
    LONGLONG t = (LONGLONG)KeQueryInterruptTime (); static u32 told;
    if (t - Looked >= 2000000)
    {
        int c = Temp (); u32 was = Cap; Looked = t; Cap = gx_cap (c, Cap, R[X_TOP]);
        if (Cap < was && told < 40) { told++; Mhz ("cieplo, stopni ", c < 0 ? 0 : (u32)c / 10); Mhz (", predkosc ", Cap); Put ("\r\n"); }
    }
    if (Cap > R[X_TOP]) Cap = R[X_TOP];
    return gx_level (&Gx, R, Cap);
}
int HwFast (void) { return Live && R[X_CUR] > 1; }
volatile unsigned *HwWindow (void) { return (volatile unsigned *)Buf + 3 * 1024; }
static MDL *VidM; static volatile unsigned *VidVa; static unsigned VidN;
volatile unsigned *HwVid (void) { return VidVa; } void *HwVidMdl (void) { return VidM; } unsigned HwVidSize (void) { return VidN; }
static void VidFree (void)
{
    if (VidVa) MmUnmapLockedPages ((PVOID)VidVa, VidM);
    if (VidM) { MmFreePagesFromMdl (VidM); ExFreePool (VidM); }
    VidVa = 0; VidM = 0; VidN = 0;
}
static BOOLEAN VidAlloc (void)
{
    PHYSICAL_ADDRESS lo, hi, no; unsigned n;
    lo.QuadPart = 0; hi.QuadPart = 0xFFFFFFFF; no.QuadPart = 0;
    for (n = VID_MAX; n >= VID_MIN; n /= 2)
    {
        VidM = MmAllocatePagesForMdlEx (lo, hi, no, n, MmNonCached, MM_ALLOCATE_FULLY_REQUIRED);       // zeroed
        if (VidM && MmGetMdlByteCount (VidM) == n && (VidVa = MmMapLockedPagesSpecifyCache (VidM, KernelMode, MmNonCached, 0, FALSE, NormalPagePriority | MdlMappingNoExecute)) != 0) { VidN = n; return TRUE; }
        VidFree ();
    }
    return FALSE;
}
static NTSTATUS Key (PCWSTR name, BOOLEAN create, ULONG *disp)      // volatile keys disappear at the next boot
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; HANDLE k; NTSTATUS st;
    RtlInitUnicodeString (&s, name); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = create ? ZwCreateKey (&k, KEY_READ, &o, 0, 0, REG_OPTION_VOLATILE, disp) : ZwOpenKey (&k, KEY_READ, &o);
    if (NT_SUCCESS (st)) ZwClose (k);
    return st;
}
static NTSTATUS Mark (void)         // the file stays behind if the phone dies before HwProven; a file that is already there means that happened
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; IO_STATUS_BLOCK io; HANDLE h; NTSTATUS st;
    RtlInitUnicodeString (&s, DIR L"proba.txt"); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    st = ZwCreateFile (&h, FILE_WRITE_DATA | SYNCHRONIZE, &o, &io, 0, FILE_ATTRIBUTE_NORMAL, 0, FILE_CREATE, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE | FILE_WRITE_THROUGH, 0, 0);
    if (!NT_SUCCESS (st)) return st;
    st = ZwWriteFile (h, 0, 0, 0, &io, (PVOID)"start\r\n", 7, 0, 0); if (NT_SUCCESS (st)) st = ZwFlushBuffersFile (h, &io);
    ZwClose (h); Marked = TRUE; return st;
}
void HwProven (void)
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o;
    if (!Marked) return;
    Marked = FALSE; RtlInitUnicodeString (&s, DIR L"proba.txt"); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    ZwDeleteFile (&o);
}
void HwExit (void)
{
    int i;
    HwProven ();
    if (Buf && !R[X_LEFT] && R[X_SCM] != 1) MmFreeContiguousMemorySpecifyCache (Buf, BUF_PAGES * 0x1000, MmNonCached);     // after TrustZone has seen the buffer it stays reserved until the next boot
    Buf = 0; if (!R[X_LEFT]) VidFree ();                // the GPU is off and never starts twice, so nothing can still write there
    for (i = 0; i < NP; i++) MmUnmapIoSpace ((PVOID)P[i].va, 0x1000);
    NP = 0; Flush (); if (Log) ZwClose (Log); Log = 0;
}
NTSTATUS HwInit (void)
{
    PHYSICAL_ADDRESS lo, hi, no; NTSTATUS st;
    KeInitializeEvent (&Lock, SynchronizationEvent, TRUE);
    if (!NT_SUCCESS (Key (L"\\Registry\\Machine\\SOFTWARE\\M23WddmGo", FALSE, 0))) return STATUS_DEVICE_NOT_READY;      // made by "m23wddm.exe start" once Windows is up: nothing here runs during boot
    if (NT_SUCCESS (Key (L"\\Registry\\Machine\\SOFTWARE\\M23Gpu2Ran", FALSE, 0))) return STATUS_DEVICE_BUSY;           // the GPU was already on since the last boot
    st = Mark (); if (!NT_SUCCESS (st)) return st;
    st = Open (DIR L"log.txt", TRUE, &Log); if (!NT_SUCCESS (st)) { Log = 0; HwExit (); return st; }
    HwLog ("M23 WDDM 12\r\n");
    Gx.fw_size = Load (DIR L"a619_gmu.bin", Fw, sizeof Fw); Gx.sqe_size = Load (DIR L"a630_sqe.fw", Sqe, sizeof Sqe);
    Gx.mdt_size = Load (DIR L"a615_zap.mdt", Mdt, sizeof Mdt); Gx.b02_size = Load (DIR L"a615_zap.b02", B02, sizeof B02);
    lo.QuadPart = 0; hi.QuadPart = 0xFFFFFFFF; no.QuadPart = 0;
    if (Gx.fw_size && Gx.sqe_size && Gx.mdt_size && Gx.b02_size) Buf = MmAllocateContiguousMemorySpecifyCache (BUF_PAGES * 0x1000, lo, hi, no, MmNonCached);
    if (Buf && VidAlloc ()) HwLogHex ("pamiec karty", VidN);
    if (!Buf || !VidN) { HwLog ("Brak firmware albo pamieci.\r\nKONIEC M23_WDDM_BLAD\r\n"); HwExit (); return STATUS_INSUFFICIENT_RESOURCES; }
    for (int i = 0; i < BUF_PAGES * 1024; i++) ((volatile u32 *)Buf)[i] = 0;
    Gx.rd = Rd; Gx.wr = Wr; Gx.us = Us; Gx.nap = Nap; Gx.late = Late; Gx.step = Step; Gx.lvl = Lvl; Gx.fw = (const u32 *)Fw; Gx.sqe = (const u32 *)Sqe; Gx.mdt = (const u32 *)Mdt; Gx.b02 = (const u32 *)B02;
    Gx.buf = (volatile u32 *)Buf; Gx.buf_pa = (u64)MmGetPhysicalAddress (Buf).QuadPart; Gx.smc = Smc; Gx.vid = (const u64 *)MmGetMdlPfnArray (VidM); Gx.vid_pages = VidN >> PAGE_SHIFT;
    return STATUS_SUCCESS;
}
C_ASSERT (RTL_NUMBER_OF (N) == X_MAX); C_ASSERT (HEAP_VA + VID_MAX <= 0x80000000u);
C_ASSERT (VID_MAX == VID_TABS * 0x200000u && sizeof (PFN_NUMBER) == 8 && CMD_OFF + CMD_SIZE <= WIN_PAGES * 0x1000);
int HwStart (BOOLEAN again)
{
    PHYSICAL_ADDRESS pa; volatile u32 *zap; ULONG disp = 0; int i; NTSTATUS st;
    if (Live) return 1;
    st = Key (L"\\Registry\\Machine\\SOFTWARE\\M23Gpu2Ran", TRUE, &disp);
    if (!NT_SUCCESS (st) || (disp != REG_CREATED_NEW_KEY && !again)) { HwLog ("GPU juz bylo wlaczane. Zrestartuj telefon.\r\nKONIEC M23_WDDM_POWTORKA\r\n"); return 0; }
    Enter ();
    if (again) { for (i = 0; i < (3 + 48) * 1024; i++) ((volatile u32 *)Buf)[i] = 0; for (i = 0; i < X_MAX; i++) R[i] = 0; }
    pa.QuadPart = ZAP_PA & ~0xFFFu; zap = (volatile u32 *)MmMapIoSpaceEx (pa, 0x3000, PAGE_READWRITE | PAGE_NOCACHE);
    if (!zap) { Leave (); HwLog ("KONIEC M23_WDDM_BLAD\r\n"); return 0; }
    Gx.zap = zap + (ZAP_PA & 0xFFF) / 4;
    i = gx_start (&Gx, R);
    MmUnmapIoSpace ((PVOID)zap, 0x3000); Gx.zap = 0;
    if (!i && Bad) { gx_stop (&Gx, R); i = 99; }
    if (!i)
    {
        static const u32 mhz[LEVELS + 1] = { 0, 253, 355, 430, 565 }; int c = Temp ();
        Cap = c < 750 ? R[X_TOP] : 1; Looked = 0;
        Mhz ("GPU do MHz ", mhz[R[X_TOP]]); Mhz (", zmierzone ", R[X_CYCLES] / 1000); for (int k = 0; k < LEVELS - 1; k++) Mhz (" ", R[X_KHZ2 + k] / 1000); Mhz (", stopni ", c < 0 ? 0 : (u32)c / 10); Put ("\r\n");
        InterlockedExchange (&Live, 1);
    }
    else for (disp = 0; disp < X_MAX; disp++) Hex (N[disp], R[disp]);
    Leave ();
    HwLog (i ? "KONIEC M23_WDDM_STOP\r\n" : "KONIEC M23_WDDM_GPU_WLACZONE\r\n");
    return !i;
}
static void Off (void)              // with the lock held
{
    if (!InterlockedExchange (&Live, 0)) return;
    gx_stop (&Gx, R);
    Hex ("uspienie", R[X_SLUMBER]); Hex ("zostalo", R[X_LEFT]);
    HwLog (R[X_FAIL] ? "GPU WYLACZONE PO BLEDZIE\r\n" : "GPU WYLACZONE\r\n");
}
void HwStop (void) { Enter (); Off (); Leave (); }
void HwIdle (void) { Enter (); if (Live && gx_level (&Gx, R, 1) < 0) { HwLog ("GPU STANELO\r\n"); Off (); } Leave (); }
int HwSubmit (unsigned words)
{
    int k = 0;
    Enter ();
    if (Live) { k = Boost (); if (k >= 0) k = gx_submit (&Gx, R, CMD_OFF, words); if (k < 0) { HwLog ("GPU STANELO\r\n"); Off (); } }
    Leave ();
    return k;
}
int HwSubmitList (unsigned at, unsigned size, const unsigned *pairs, unsigned n)
{
    int k = 0;
    Enter ();
    if (Live) { k = Boost (); if (k >= 0) k = gx_submit_list (&Gx, R, at, size, pairs, n); if (k < 0) { HwLog ("GPU STANELO\r\n"); Off (); } }
    Leave ();
    return k;
}
