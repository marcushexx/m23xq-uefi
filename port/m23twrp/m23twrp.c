// Runs twrp_signal once while loading ("sc start"), writes the result to its own registry key. twrp.cmd then restarts Windows normally.
#include <ntddk.h>
#include "twrp.h"
static BOOLEAN Bad;
static u32 Io (u32 a, BOOLEAN w, u32 v)
{
    PHYSICAL_ADDRESS pa; volatile UCHAR *p;
    pa.QuadPart = a & ~0xFFFu;
    p = (volatile UCHAR *)MmMapIoSpaceEx (pa, 0x1000, PAGE_READWRITE | PAGE_NOCACHE);
    if (!p) { Bad = TRUE; return 0; }
    if (w) WRITE_REGISTER_ULONG ((volatile ULONG *)(p + (a & 0xFFF)), v); else v = READ_REGISTER_ULONG ((volatile ULONG *)(p + (a & 0xFFF)));
    MmUnmapIoSpace ((PVOID)p, 0x1000);
    return v;
}
static u32 Rd (u32 a) { return Io (a, FALSE, 0); }
static void Wr (u32 a, u32 v) { Io (a, TRUE, v); }
static void Us (u32 n) { KeStallExecutionProcessor (n); }
static VOID Unload (PDRIVER_OBJECT d) { UNREFERENCED_PARAMETER (d); }

NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    static const PCWSTR N[T_MAX] = { L"blad", L"kanal", L"typ", L"przed", L"po", L"imem" };
    static WCHAR key[260]; u32 r[T_MAX]; io_t io = { Rd, Wr, Us }; int i;
    drv->DriverUnload = Unload;
    if (path->Length >= sizeof key - 2) return STATUS_NAME_TOO_LONG;
    RtlZeroMemory (key, sizeof key);
    RtlCopyMemory (key, path->Buffer, path->Length);
    twrp_signal (&io, r);
    if (Bad) r[T_FAIL] = 99;
    for (i = 0; i < T_MAX; i++) RtlWriteRegistryValue (RTL_REGISTRY_ABSOLUTE, key, N[i], REG_DWORD, &r[i], 4);
    return STATUS_SUCCESS;
}
