// Screen brightness for Windows on the M23, \\.\M23Jasnosc. Also turns the backlight off when Windows switches the screen off. Writes nothing but two pins and three registers of the backlight chip.
#define INITGUID
#include <ntddk.h>
#include "bl.h"
#include "ioctl.h"
NTSYSAPI NTSTATUS NTAPI ZwDeleteFile (POBJECT_ATTRIBUTES o);
static volatile ULONG *Pin[2]; static ULONG Was[2]; static bl_t B; static KEVENT Lock; static PDEVICE_OBJECT Dev; static PVOID Power; static HANDLE Log; static int Dim, Ended; static WCHAR Key[200];
static void Low (void *c, int p, int v) { UNREFERENCED_PARAMETER (c); WRITE_REGISTER_ULONG (Pin[p], v ? 0x203 : 3); READ_REGISTER_ULONG (Pin[p]); }     // GPIO, pull-up; output (always 0) only to pull down
static int Get (void *c, int p) { UNREFERENCED_PARAMETER (c); return READ_REGISTER_ULONG (Pin[p] + 1) & 1; }
static void Half (void *c) { UNREFERENCED_PARAMETER (c); KeStallExecutionProcessor (3); }
static void Take (void) { int i; for (i = 0; i < 2; i++) { Was[i] = READ_REGISTER_ULONG (Pin[i]); WRITE_REGISTER_ULONG (Pin[i] + 1, 0); Low (0, i, 0); } }
static void Give (void) { int i; for (i = 0; i < 2; i++) { WRITE_REGISTER_ULONG (Pin[i], Was[i]); READ_REGISTER_ULONG (Pin[i]); } }
static int Show (void)
{
    int e, v; KeWaitForSingleObject (&Lock, Executive, KernelMode, FALSE, 0); if (Ended) { KeSetEvent (&Lock, 0, FALSE); return -1; }
    v = B.level; if (Dim) B.level = v / 3; Take (); e = bl_show (&B); Give (); B.level = v; KeSetEvent (&Lock, 0, FALSE); return e;
}
static void Put (const char *s) { IO_STATUS_BLOCK io; ULONG n = 0; while (s[n]) n++; ZwWriteFile (Log, 0, 0, 0, &io, (PVOID)s, n, 0, 0); }
static NTSTATUS File (PCWSTR name, HANDLE *h, ULONG how)
{
    UNICODE_STRING s; OBJECT_ATTRIBUTES o; IO_STATUS_BLOCK io; RtlInitUnicodeString (&s, name); InitializeObjectAttributes (&o, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    if (!h) return ZwDeleteFile (&o);
    return ZwCreateFile (h, FILE_APPEND_DATA | SYNCHRONIZE, &o, &io, 0, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, how, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE | FILE_WRITE_THROUGH, 0, 0);
}
static ULONG Saved (ULONG set)          // HKLM\...\Services\m23bl, value Procent; 0 = read it
{
    UNICODE_STRING k, v; OBJECT_ATTRIBUTES o; HANDLE h; ULONG r = 0, n; union { KEY_VALUE_PARTIAL_INFORMATION i; UCHAR b[64]; } u;
    RtlInitUnicodeString (&k, Key); RtlInitUnicodeString (&v, L"Procent"); InitializeObjectAttributes (&o, &k, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, 0, 0);
    if (!NT_SUCCESS (ZwOpenKey (&h, KEY_READ | KEY_WRITE, &o))) return 0;
    if (set) ZwSetValueKey (h, &v, 0, REG_DWORD, &set, 4); else if (NT_SUCCESS (ZwQueryValueKey (h, &v, KeyValuePartialInformation, &u, sizeof u, &n)) && u.i.Type == REG_DWORD && u.i.DataLength == 4) r = *(ULONG UNALIGNED *)u.i.Data;
    ZwClose (h); return r;
}
static NTSTATUS Screen (LPCGUID g, PVOID v, ULONG n, PVOID c)
{
    UNREFERENCED_PARAMETER (g); UNREFERENCED_PARAMETER (c); if (n < 4 || !v) return STATUS_SUCCESS;
    B.off = *(ULONG *)v == 0; Dim = *(ULONG *)v == 2; Show (); return STATUS_SUCCESS;
}
static void End (void)          // leaves the screen lit, whatever happens next
{
    if (Power) { PoUnregisterPowerSettingCallback (Power); Power = 0; }
    B.off = Dim = 0; Show (); KeWaitForSingleObject (&Lock, Executive, KernelMode, FALSE, 0); Ended = 1; KeSetEvent (&Lock, 0, FALSE);
}
static NTSTATUS Dispatch (PDEVICE_OBJECT d, PIRP irp)
{
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation (irp); NTSTATUS st = STATUS_SUCCESS; ULONG n = 0, *b = irp->AssociatedIrp.SystemBuffer; UNREFERENCED_PARAMETER (d);
    if (s->MajorFunction == IRP_MJ_SHUTDOWN) End ();
    else if (s->MajorFunction == IRP_MJ_DEVICE_CONTROL)
    {
        ULONG code = s->Parameters.DeviceIoControl.IoControlCode, in = s->Parameters.DeviceIoControl.InputBufferLength, out = s->Parameters.DeviceIoControl.OutputBufferLength;
        if (code == M23BL_GET && out >= 4) { *b = (ULONG)bl_percent (B.level); n = 4; }
        else if (code == M23BL_SET && in >= 8 && b[0] >= 1 && b[0] <= 100) { ULONG p = b[0], keep = b[1]; B.level = bl_level ((int)p); if (Show ()) st = STATUS_IO_DEVICE_ERROR; else if (keep) Saved (p); }
        else st = STATUS_INVALID_PARAMETER;
    }
    irp->IoStatus.Status = st; irp->IoStatus.Information = n; IoCompleteRequest (irp, IO_NO_INCREMENT); return st;
}
static void Unmap (void) { int i; for (i = 0; i < 2; i++) if (Pin[i]) MmUnmapIoSpace ((PVOID)Pin[i], 0x1000); }
static VOID Unload (PDRIVER_OBJECT d)
{
    UNICODE_STRING l; UNREFERENCED_PARAMETER (d); IoUnregisterShutdownNotification (Dev); if (!Ended) { B.level = B.first; End (); }
    RtlInitUnicodeString (&l, L"\\DosDevices\\M23Jasnosc"); IoDeleteSymbolicLink (&l); IoDeleteDevice (Dev); Unmap ();
}
NTSTATUS DriverEntry (PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    UNICODE_STRING n, l; HANDLE h; NTSTATUS st; PHYSICAL_ADDRESS pa; int i, e = 9; ULONG p;
    if (path->Length >= sizeof Key) return STATUS_NAME_TOO_LONG; RtlCopyMemory (Key, path->Buffer, path->Length);
    st = File (L"\\??\\C:\\m23bl\\log.txt", &Log, FILE_OVERWRITE_IF); if (!NT_SUCCESS (st)) return st;
    st = File (L"\\??\\C:\\m23bl\\proba.txt", &h, FILE_CREATE); if (!NT_SUCCESS (st)) { Put ("Poprzedni start skonczyl sie awaria. Uruchom jasnosc.cmd.\r\nKONIEC M23_JASNOSC_BLAD\r\n"); ZwClose (Log); return st; } ZwClose (h);
    KeInitializeEvent (&Lock, SynchronizationEvent, TRUE); st = STATUS_UNSUCCESSFUL;
    for (i = 0; i < 2; i++) { pa.QuadPart = 0x0F113000 + i * 0x1000; Pin[i] = MmMapIoSpaceEx (pa, 0x1000, PAGE_READWRITE | PAGE_NOCACHE); if (!Pin[i]) goto bad; }
    B.low = Low; B.get = Get; B.half = Half; Take (); e = bl_open (&B); Give (); if (e) goto bad;
    p = Saved (0); if (p >= 1 && p <= 100) B.level = bl_level ((int)p); e = 3; if (Show ()) goto bad;
    RtlInitUnicodeString (&n, L"\\Device\\M23Jasnosc"); RtlInitUnicodeString (&l, L"\\DosDevices\\M23Jasnosc"); e = 4;
    st = IoCreateDevice (drv, 0, &n, FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, FALSE, &Dev); if (!NT_SUCCESS (st)) goto bad;
    st = IoCreateSymbolicLink (&l, &n); if (!NT_SUCCESS (st)) { IoDeleteDevice (Dev); goto bad; }
    st = IoRegisterShutdownNotification (Dev); if (!NT_SUCCESS (st)) { IoDeleteSymbolicLink (&l); IoDeleteDevice (Dev); goto bad; }
    drv->MajorFunction[IRP_MJ_CREATE] = drv->MajorFunction[IRP_MJ_CLOSE] = drv->MajorFunction[IRP_MJ_CLEANUP] = drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = drv->MajorFunction[IRP_MJ_SHUTDOWN] = Dispatch; drv->DriverUnload = Unload;
    if (!NT_SUCCESS (PoRegisterPowerSettingCallback (Dev, &GUID_CONSOLE_DISPLAY_STATE, Screen, 0, &Power))) { Power = 0; Put ("wygaszanie podswietlenia niedostepne\r\n"); }
    Dev->Flags &= ~DO_DEVICE_INITIALIZING; Put ("KONIEC M23_JASNOSC_OK\r\n"); ZwClose (Log); File (L"\\??\\C:\\m23bl\\proba.txt", 0, 0); return STATUS_SUCCESS;
bad:
    { char t[] = "krok 0\r\nKONIEC M23_JASNOSC_BLAD\r\n"; t[5] = (char)('0' + e); Put (t); } Unmap (); ZwClose (Log); File (L"\\??\\C:\\m23bl\\proba.txt", 0, 0); return NT_SUCCESS (st) ? STATUS_UNSUCCESSFUL : st;
}
