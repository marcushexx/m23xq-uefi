/* SPDX-License-Identifier: GPL-2.0-only
 * Windows touchscreen driver for the Samsung Galaxy M23 5G (NT36672C). Binds to ACPI\M23T0001, whose memory resource
 * is the four GPIO register pages of the panel's SPI bus; reports a HID touchscreen through the Virtual HID Framework. */
#include <ntddk.h>
#include <wdf.h>
#include <vhf.h>
#include "nvt.h"
extern const u8 m23_fw[]; extern const u32 m23_fw_size;

#define MAXC 10
#define RPT_LEN 64
static UCHAR Desc[] = {
	0x05,0x0d, 0x09,0x04, 0xa1,0x01, 0x85,0x01,		/* Digitizer, Touch Screen, report 1 */
#define FINGER 0x05,0x0d, 0x09,0x22, 0xa1,0x02, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x01, 0x09,0x42, 0x81,0x02, \
	0x95,0x07, 0x81,0x03, 0x75,0x08, 0x95,0x01, 0x25,0x7f, 0x09,0x51, 0x81,0x02, \
	0x05,0x01, 0x75,0x10, 0x55,0x0e, 0x65,0x11, 0x35,0x00, 0x26,0x37,0x04, 0x46,0xae,0x02, 0x09,0x30, 0x81,0x02, \
	0x26,0x67,0x09, 0x46,0xf9,0x05, 0x09,0x31, 0x81,0x02, 0x45,0x00, 0x55,0x00, 0x65,0x00, 0xc0
	FINGER, FINGER, FINGER, FINGER, FINGER, FINGER, FINGER, FINGER, FINGER, FINGER,
	0x05,0x0d, 0x55,0x0c, 0x66,0x01,0x10, 0x35,0x00, 0x47,0xff,0xff,0x00,0x00, 0x15,0x00, 0x27,0xff,0xff,0x00,0x00,
	0x75,0x10, 0x95,0x01, 0x09,0x56, 0x81,0x02, 0x45,0x00, 0x55,0x00, 0x65,0x00,	/* scan time, 100 us */
	0x09,0x54, 0x25,0x0a, 0x75,0x08, 0x81,0x02,		/* contact count */
	0x85,0x02, 0x09,0x55, 0x25,0x0a, 0xb1,0x02, 0xc0	/* feature 2: contact count maximum */
};

typedef struct { VHFHANDLE Vhf; volatile UCHAR *Pin[4]; PVOID Map[4]; PKTHREAD Thread; KEVENT Stop; struct nvt Chip; BOOLEAN Started; } CTX;
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(CTX, GetCtx)
DRIVER_INITIALIZE DriverEntry;
NTSYSAPI NTSTATUS NTAPI ZwWaitForSingleObject(HANDLE, BOOLEAN, PLARGE_INTEGER);

/* TLMM page: +0 control, +4 bit 0 in, bit 1 out */
static void PinSet(void *c, int p, int v)
{
	volatile ULONG *io = (volatile ULONG *)(((CTX *)c)->Pin[p] + 4);
	WRITE_REGISTER_ULONG(io, v ? 2 : 0);
	READ_REGISTER_ULONG(io);
}
static int PinGet(void *c) { return READ_REGISTER_ULONG((volatile ULONG *)(((CTX *)c)->Pin[PIN_MISO] + 4)) & 1; }
static void Sleep(void *c, int ms)
{
	LARGE_INTEGER t; t.QuadPart = -10000LL * ms;
	KeWaitForSingleObject(&((CTX *)c)->Stop, Executive, KernelMode, FALSE, &t);
}
static int Stopping(void *c) { return KeReadStateEvent(&((CTX *)c)->Stop) != 0; }

/* Visible offline too: HKLM\SYSTEM\CurrentControlSet\Services\m23touch\Parameters */
static void Note(PCWSTR name, ULONG v)
{
	WDFKEY k; UNICODE_STRING n;
	if (!NT_SUCCESS(WdfDriverOpenParametersRegistryKey(WdfGetDriver(), KEY_SET_VALUE, WDF_NO_OBJECT_ATTRIBUTES, &k))) return;
	RtlInitUnicodeString(&n, name);
	WdfRegistryAssignULong(k, &n, v);
	WdfRegistryClose(k);
}

static BOOLEAN Send(CTX *x, const struct nvt_finger *f, int n, struct nvt_finger last[MAXC], ULONG *down)
{
	UCHAR r[RPT_LEN]; HID_XFER_PACKET p; ULONG now = 0; int i, k = 0; ULONG64 qpc;
	RtlZeroMemory(r, sizeof(r)); r[0] = 1;
	for (i = 0; i < n; i++) { now |= 1u << (f[i].id - 1); last[f[i].id - 1] = f[i]; }
	if (!now && !*down) return TRUE;
	for (i = 0; i < MAXC; i++) {		/* fingers down, and those lifted since the last report */
		UCHAR *c = r + 1 + k * 6;
		if (!((now | *down) >> i & 1)) continue;
		c[0] = now >> i & 1; c[1] = (UCHAR)i;
		c[2] = (UCHAR)last[i].x; c[3] = (UCHAR)(last[i].x >> 8); c[4] = (UCHAR)last[i].y; c[5] = (UCHAR)(last[i].y >> 8);
		k++;
	}
	qpc = KeQueryInterruptTimePrecise(&qpc) / 1000;
	r[61] = (UCHAR)qpc; r[62] = (UCHAR)(qpc >> 8); r[63] = (UCHAR)k;
	p.reportBuffer = r; p.reportBufferLen = sizeof(r); p.reportId = 1;
	if (!NT_SUCCESS(VhfReadReportSubmit(x->Vhf, &p))) return FALSE;	/* keep *down: the lift is sent again */
	*down = now;
	return TRUE;
}

static KSTART_ROUTINE Worker;
static VOID Worker(PVOID arg)
{
	CTX *x = arg; struct nvt *n = &x->Chip; struct nvt_finger f[MAXC], last[MAXC]; ULONG down = 0, frames = 0, tries;
	PEX_TIMER t = NULL; PVOID w[2]; LARGE_INTEGER due; int r = -1, c, lost = 0, bad = 0;

	RtlZeroMemory(last, sizeof(last));
	Note(L"Stage", 1);
	for (tries = 0; tries < 5 && !Stopping(x); tries++) {
		r = nvt_probe(n);
		Note(L"ChipId0", n->id[0] | n->id[1] << 8 | n->id[2] << 16 | (ULONG)n->id[3] << 24); Note(L"ChipId1", n->id[4] | n->id[5] << 8);
		if (!r) r = nvt_start(n);
		if (!r) break;
		Sleep(x, 500);
	}
	Note(L"Result", (ULONG)r); Note(L"State", n->state); Note(L"Crc", n->crc);
	if (r) goto out;
	Note(L"Stage", 2);
	t = ExAllocateTimer(NULL, NULL, EX_TIMER_HIGH_RESOLUTION);
	if (!t) goto out;
	KeSetPriorityThread(KeGetCurrentThread(), LOW_REALTIME_PRIORITY);
	due.QuadPart = -80000;
	ExSetTimer(t, due.QuadPart, 80000, NULL);
	w[0] = &x->Stop; w[1] = t;
	while (KeWaitForMultipleObjects(2, w, WaitAny, Executive, KernelMode, FALSE, NULL, NULL) != STATUS_WAIT_0) {
		c = nvt_points(n, f);
		if (c == -2) {
			if (++lost <= 10) continue;
			lost = 0;
			Send(x, f, 0, last, &down);
			KeSetPriorityThread(KeGetCurrentThread(), 8);
			r = nvt_probe(n); if (!r) r = nvt_start(n);
			Note(L"Reload", (ULONG)r);
			if (r) Sleep(x, 1000);
			KeSetPriorityThread(KeGetCurrentThread(), LOW_REALTIME_PRIORITY);
			continue;
		}
		lost = 0;
		if (c < 0) {			/* a torn frame is normal; a long silence must not leave a finger stuck */
			if (++bad == 25) Send(x, f, 0, last, &down);
			continue;
		}
		bad = 0;
		if (c && !frames++) Note(L"Stage", 3);	/* first touch seen */
		Send(x, f, c, last, &down);
	}
	Send(x, f, 0, last, &down);
out:
	if (t) ExDeleteTimer(t, TRUE, TRUE, NULL);
	PsTerminateSystemThread(STATUS_SUCCESS);
}

static EVT_VHF_ASYNC_OPERATION GetFeature;
static VOID GetFeature(PVOID c, VHFOPERATIONHANDLE op, PVOID oc, PHID_XFER_PACKET p)
{
	NTSTATUS s = STATUS_INVALID_PARAMETER;
	UNREFERENCED_PARAMETER(c); UNREFERENCED_PARAMETER(oc);
	if (p->reportId == 2 && p->reportBufferLen >= 2) { p->reportBuffer[0] = 2; p->reportBuffer[1] = MAXC; s = STATUS_SUCCESS; }
	VhfAsyncOperationComplete(op, s);
}

static EVT_WDF_DEVICE_PREPARE_HARDWARE Prepare;
static NTSTATUS Prepare(WDFDEVICE d, WDFCMRESLIST raw, WDFCMRESLIST tr)
{
	CTX *x = GetCtx(d); ULONG i, k = 0; NTSTATUS s;
	UNREFERENCED_PARAMETER(raw);
	for (i = 0; i < WdfCmResourceListGetCount(tr) && k < 4; i++) {
		PCM_PARTIAL_RESOURCE_DESCRIPTOR r = WdfCmResourceListGetDescriptor(tr, i);
		if (r->Type != CmResourceTypeMemory || r->u.Memory.Length < 0x1000) continue;
		x->Map[k] = MmMapIoSpaceEx(r->u.Memory.Start, 0x1000, PAGE_READWRITE | PAGE_NOCACHE);
		if (!x->Map[k]) return STATUS_INSUFFICIENT_RESOURCES;
		x->Pin[k] = x->Map[k]; k++;
	}
	if (k != 4) return STATUS_DEVICE_CONFIGURATION_ERROR;
	if (!x->Started) { s = VhfStart(x->Vhf); if (!NT_SUCCESS(s)) return s; x->Started = TRUE; }
	return STATUS_SUCCESS;
}
static EVT_WDF_DEVICE_RELEASE_HARDWARE Release;
static NTSTATUS Release(WDFDEVICE d, WDFCMRESLIST tr)
{
	CTX *x = GetCtx(d); int i;
	UNREFERENCED_PARAMETER(tr);
	for (i = 0; i < 4; i++) if (x->Map[i]) { MmUnmapIoSpace(x->Map[i], 0x1000); x->Map[i] = NULL; x->Pin[i] = NULL; }
	return STATUS_SUCCESS;
}
static EVT_WDF_DEVICE_D0_ENTRY D0Entry;
static NTSTATUS D0Entry(WDFDEVICE d, WDF_POWER_DEVICE_STATE prev)
{
	CTX *x = GetCtx(d); HANDLE h; NTSTATUS s; int i;
	UNREFERENCED_PARAMETER(prev);
	for (i = 0; i < 4; i++) {		/* GPIO function, no pull; outputs at 6 mA, level set first */
		if (i != PIN_MISO) PinSet(x, i, i == PIN_CS);
		WRITE_REGISTER_ULONG((volatile ULONG *)x->Pin[i], i == PIN_MISO ? 0 : 0x280);
		READ_REGISTER_ULONG((volatile ULONG *)x->Pin[i]);
	}
	KeClearEvent(&x->Stop);
	s = PsCreateSystemThread(&h, THREAD_ALL_ACCESS, NULL, NULL, NULL, Worker, x);
	if (!NT_SUCCESS(s)) return s;
	s = ObReferenceObjectByHandle(h, THREAD_ALL_ACCESS, *PsThreadType, KernelMode, (PVOID *)&x->Thread, NULL);
	if (!NT_SUCCESS(s)) { KeSetEvent(&x->Stop, 0, FALSE); ZwWaitForSingleObject(h, FALSE, NULL); x->Thread = NULL; }
	ZwClose(h);
	return s;
}
static EVT_WDF_DEVICE_D0_EXIT D0Exit;
static NTSTATUS D0Exit(WDFDEVICE d, WDF_POWER_DEVICE_STATE next)
{
	CTX *x = GetCtx(d);
	UNREFERENCED_PARAMETER(next);
	if (x->Thread) {
		KeSetEvent(&x->Stop, 0, FALSE);
		KeWaitForSingleObject(x->Thread, Executive, KernelMode, FALSE, NULL);
		ObDereferenceObject(x->Thread); x->Thread = NULL;
	}
	return STATUS_SUCCESS;
}
static EVT_WDF_OBJECT_CONTEXT_CLEANUP Cleanup;
static VOID Cleanup(WDFOBJECT o) { CTX *x = GetCtx(o); if (x->Vhf) { VhfDelete(x->Vhf, TRUE); x->Vhf = NULL; } }

static EVT_WDF_DRIVER_DEVICE_ADD DeviceAdd;
static NTSTATUS DeviceAdd(WDFDRIVER drv, PWDFDEVICE_INIT init)
{
	WDF_PNPPOWER_EVENT_CALLBACKS pnp; WDF_OBJECT_ATTRIBUTES a; WDFDEVICE d; VHF_CONFIG v; CTX *x; NTSTATUS s;
	UNREFERENCED_PARAMETER(drv);
	WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&pnp);
	pnp.EvtDevicePrepareHardware = Prepare; pnp.EvtDeviceReleaseHardware = Release; pnp.EvtDeviceD0Entry = D0Entry; pnp.EvtDeviceD0Exit = D0Exit;
	WdfDeviceInitSetPnpPowerEventCallbacks(init, &pnp);
	WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&a, CTX);
	a.EvtCleanupCallback = Cleanup; a.ExecutionLevel = WdfExecutionLevelPassive;
	s = WdfDeviceCreate(&init, &a, &d);
	if (!NT_SUCCESS(s)) return s;
	x = GetCtx(d);
	KeInitializeEvent(&x->Stop, NotificationEvent, FALSE);
	x->Chip.ctx = x; x->Chip.set = PinSet; x->Chip.get = PinGet; x->Chip.ms = Sleep; x->Chip.stop = Stopping;
	x->Chip.fw = m23_fw; x->Chip.fw_size = m23_fw_size;
	VHF_CONFIG_INIT(&v, WdfDeviceWdmGetDeviceObject(d), sizeof(Desc), Desc);
	v.VhfClientContext = x; v.VendorID = 0x04e8; v.ProductID = 0x4d23; v.VersionNumber = 1;
	v.EvtVhfAsyncOperationGetFeature = GetFeature;
	return VhfCreate(&v, &x->Vhf);
}

NTSTATUS DriverEntry(PDRIVER_OBJECT o, PUNICODE_STRING reg)
{
	WDF_DRIVER_CONFIG c;
	WDF_DRIVER_CONFIG_INIT(&c, DeviceAdd);
	return WdfDriverCreate(o, reg, WDF_NO_OBJECT_ATTRIBUTES, &c, WDF_NO_HANDLE);
}
