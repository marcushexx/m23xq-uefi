// Pretend Windows kernel for test_wddm.c, on top of ordinary Windows calls
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int Allocs, Bad, Mapped, FailAlloc = -1;
void *ExAllocatePool2 (ULONGLONG f, SIZE_T n, ULONG t) { (void)f; (void)t; if (FailAlloc == 0) return 0; if (FailAlloc > 0) FailAlloc--; InterlockedIncrement ((LONG *)&Allocs); return calloc (1, n); }
void ExFreePoolWithTag (void *p, ULONG t) { (void)t; InterlockedDecrement ((LONG *)&Allocs); free (p); }
void KeInitializeSpinLock (void *l) { *(void **)l = 0; }
UCHAR KeAcquireSpinLockRaiseToDpc (void *l) { AcquireSRWLockExclusive ((SRWLOCK *)l); return 0; }
void KeReleaseSpinLock (void *l, UCHAR q) { (void)q; ReleaseSRWLockExclusive ((SRWLOCK *)l); }
void KeInitializeEvent (void *e, int sync, BOOLEAN s) { *(HANDLE *)e = CreateEventW (0, sync == 0, s, 0); }
LONG KeSetEvent (void *e, LONG i, BOOLEAN w) { (void)i; (void)w; SetEvent (*(HANDLE *)e); return 0; }
void KeClearEvent (void *e) { ResetEvent (*(HANDLE *)e); }
LONG KeWaitForSingleObject (void *o, int r, char m, BOOLEAN al, LARGE_INTEGER *t) { (void)r; (void)m; (void)al; return WaitForSingleObject (*(HANDLE *)o, t ? (DWORD)(-t->QuadPart / 200000) : 20000) == WAIT_OBJECT_0 ? 0 : t ? 0x102 : (Bad++, puts ("ZAWIESZENIE"), exit (9), 0); }    // time runs 20 times faster
static LONG CALLBACK Veh (EXCEPTION_POINTERS *e) { if (e->ExceptionRecord->ExceptionCode == 0xC0000005 && e->ExceptionRecord->ExceptionInformation[1] != 0x10) { printf ("AWARIA rva %llx adres %llx\n", (ULONGLONG)e->ContextRecord->Rip - (ULONGLONG)GetModuleHandleW (0), (ULONGLONG)e->ExceptionRecord->ExceptionInformation[1]); ExitProcess (3); } return 0; }
void Quiet (void) { AddVectoredExceptionHandler (1, Veh); setvbuf (stdout, 0, _IONBF, 0); }
typedef void KS (void *);
static DWORD WINAPI Tramp (void *p) { void **a = p; ((KS *)a[0]) (a[1]); return 0; }
LONG PsCreateSystemThread (HANDLE *h, ULONG a, void *o, HANDLE p, void *c, KS *f, void *x) { void **v = malloc (16); (void)a; (void)o; (void)p; (void)c; v[0] = (void *)f; v[1] = x; *h = CreateThread (0, 0, Tramp, v, 0, 0); return *h ? 0 : -1; }
void PsTerminateSystemThread (LONG s) { (void)s; ExitThread (0); }
static void *TT; void *PsThreadType = &TT;
LONG ObReferenceObjectByHandle (HANDLE h, ULONG a, void *t, char m, void **o, void *i) { HANDLE *b = malloc (8); (void)a; (void)t; (void)m; (void)i; DuplicateHandle (GetCurrentProcess (), h, GetCurrentProcess (), b, 0, FALSE, DUPLICATE_SAME_ACCESS); *o = b; return 0; }
LONG_PTR ObfDereferenceObject (void *o) { CloseHandle (*(HANDLE *)o); free (o); return 0; }
LONG ZwClose (HANDLE h) { CloseHandle (h); return 0; }
typedef struct { void *next; SHORT size, flags; void *proc, *va, *start; ULONG count, off; } mdl_t;
void *MmMapLockedPagesSpecifyCache (void *m, char md, int c, void *b, ULONG bug, ULONG pr) { (void)md; (void)c; (void)b; (void)bug; (void)pr; Mapped++; return ((mdl_t *)m)->va; }
void MmUnmapLockedPages (void *p, void *m) { if (p != ((mdl_t *)m)->va) Bad++; Mapped--; }
