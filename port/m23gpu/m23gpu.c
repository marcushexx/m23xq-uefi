// Runs gpu_probe once while loading ("sc start"), writes the numbers to its own registry key and does nothing after that.
#include <ntddk.h>
#include "probe.h"
static struct { u32 pa, size; volatile UCHAR *va; } M[] = { {0x00140000, 0x10000, 0}, {0x03D40000, 0x1000, 0}, {0x03D7E000, 0x1000, 0}, {0x03D90000, 0x9000, 0} };
static volatile u32 *At (u32 a)
{
    for (int i = 0; i < 4; i++) if (a >= M[i].pa && a - M[i].pa < M[i].size) return (volatile u32 *)(M[i].va + (a - M[i].pa));
    return 0;
}
static u32 Rd (u32 a) { volatile u32 *p = At (a); return p ? READ_REGISTER_ULONG ((volatile ULONG *)p) : 0xFFFFFFFFu; }
static void Wr (u32 a, u32 v) { volatile u32 *p = At (a); if (p) { WRITE_REGISTER_ULONG ((volatile ULONG *)p, v); READ_REGISTER_ULONG ((volatile ULONG *)p); } }
static void Us (u32 n)
{
    if (n >= 1000) { LARGE_INTEGER t0 = KeQueryPerformanceCounter (0), f, t; do { KeStallExecutionProcessor (50); t = KeQueryPerformanceCounter (&f); } while ((t.QuadPart - t0.QuadPart) * 1000000 / f.QuadPart < n); }
    else KeStallExecutionProcessor (n);
}
static VOID Unload (PDRIVER_OBJECT d) { UNREFERENCED_PARAMETER (d); }

NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    static const PCWSTR N[R_MAX] = { L"etap", L"zegar_szyny", L"zegar_gpucc", L"zasilanie_CX", L"zegar_GMU", L"licznik_10ms", L"SMMU_0", L"SMMU_7", L"zasilanie_GX", L"blad" };
    static WCHAR key[260];
    RTL_QUERY_REGISTRY_TABLE q[2]; ULONG stage = 1; u32 r[R_MAX]; io_t io = { Rd, Wr, Us }; NTSTATUS st = STATUS_SUCCESS; int i;
    drv->DriverUnload = Unload;
    if (path->Length >= sizeof key - 2) return STATUS_NAME_TOO_LONG;
    RtlZeroMemory (key, sizeof key);
    RtlCopyMemory (key, path->Buffer, path->Length);
    RtlZeroMemory (q, sizeof q);
    q[0].Flags = RTL_QUERY_REGISTRY_DIRECT | RTL_QUERY_REGISTRY_TYPECHECK;
    q[0].Name = L"Etap"; q[0].EntryContext = &stage; q[0].DefaultType = (REG_DWORD << RTL_QUERY_REGISTRY_TYPECHECK_SHIFT) | REG_NONE;
    RtlQueryRegistryValues (RTL_REGISTRY_ABSOLUTE, key, q, 0, 0);
    if (stage < 1 || stage > 5) return STATUS_INVALID_PARAMETER;
    for (i = 0; i < 4 && NT_SUCCESS (st); i++)
    {
        PHYSICAL_ADDRESS pa; pa.QuadPart = M[i].pa;
        M[i].va = (volatile UCHAR *)MmMapIoSpaceEx (pa, M[i].size, PAGE_READWRITE | PAGE_NOCACHE);
        if (!M[i].va) st = STATUS_INSUFFICIENT_RESOURCES;
    }
    if (NT_SUCCESS (st))
    {
        gpu_probe (&io, (int)stage, r);
        for (i = 1; i < R_MAX; i++) RtlWriteRegistryValue (RTL_REGISTRY_ABSOLUTE, key, N[i], REG_DWORD, &r[i], 4);
        RtlWriteRegistryValue (RTL_REGISTRY_ABSOLUTE, key, L"wykonany", REG_DWORD, &r[R_STAGE], 4);
    }
    for (i = 0; i < 4; i++) if (M[i].va) MmUnmapIoSpace ((PVOID)M[i].va, M[i].size);
    return st;
}
