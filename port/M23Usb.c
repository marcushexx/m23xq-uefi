/** @file
  Galaxy M23 5G: find a USB accessory before an OS starts; Windows powers it.

  Samsung's UEFI drivers start the port as a USB device and never turn on the 5 V output (ChargerExDxe is a null driver on this
  phone). The output is the boost converter of the SM5714 charger (0x49), the plug is detected by its Type-C part (0x33), both on
  GPIO 27 (SDA) / 28 (SCL). Register meanings: Samsung's sm5714_charger_oper.c and sm5714_typec.c.
  5 V is requested only if the Type-C part reports an accessory and nothing else powers the port.
**/
#ifndef M23_TEST
#include <Uefi.h>
#include <Library/DebugLib.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/CacheMaintenanceLib.h>
#define RD(A)     (*(volatile UINT32 *)(UINTN)(A))
#define WR(A, V)  do { *(volatile UINT32 *)(UINTN)(A) = (V); MemoryFence (); } while (0)
#define US(N)     gBS->Stall (N)
#define GUARD     ((volatile UINT64 *)(UINTN)0xB1B8D000)   // ramoops: survives a reset, unused by the Windows report
#define NOTES     ((volatile UINT32 *)(UINTN)0xB1B95000)   // ramoops too, but past the area the Windows boot patch clears
#define FLUSH(P)  WriteBackInvalidateDataCacheRange ((VOID *)(P), 64)
#endif

#define SDA       0x0F11B000UL
#define SCL       0x0F11C000UL
#define CHG       0x49
#define PD        0x33
#define GUARD_MAGIC 0xC35A96E1D20F7B84ULL   // new value: do not skip because of an older version
#define DWC3_GCTL 0x0A60C110UL

STATIC UINT32 mSdaCtl, mSclCtl;

// Open drain: drive low, or let the bus pull-up raise the line. Bits 0-9: pull, function, drive strength, output enable.
STATIC VOID Line (UINTN Pin, UINT32 Old, BOOLEAN High)
{
  WR (Pin, (Old & ~0x3FFU) | (High ? 0x003 : 0x203));
  US (5);
}
#define SDA_(H) Line (SDA, mSdaCtl, H)

STATIC BOOLEAN SclHigh (VOID)
{
  Line (SCL, mSclCtl, TRUE);
  for (UINTN i = 0; i < 200; i++) {          // clock stretching
    if (RD (SCL + 4) & 1) {
      return TRUE;
    }
    US (5);
  }
  return FALSE;
}
#define SCL_LOW() Line (SCL, mSclCtl, FALSE)

STATIC VOID Start (VOID) { SDA_ (TRUE); SclHigh (); SDA_ (FALSE); SCL_LOW (); }
STATIC VOID Stop  (VOID) { SDA_ (FALSE); SclHigh (); SDA_ (TRUE); }

STATIC BOOLEAN Send (UINT8 B)
{
  BOOLEAN Ack;

  for (INTN i = 7; i >= 0; i--) {
    SDA_ ((B >> i) & 1);
    SclHigh ();
    SCL_LOW ();
  }
  SDA_ (TRUE);
  Ack = SclHigh () && !(RD (SDA + 4) & 1);
  SCL_LOW ();
  return Ack;
}

STATIC INTN RegRead (UINT8 Dev, UINT8 Reg)
{
  INTN V = -1;

  Start ();
  if (Send (Dev << 1) && Send (Reg)) {
    Start ();
    if (Send ((Dev << 1) | 1)) {
      V = 0;
      SDA_ (TRUE);
      for (UINTN i = 0; i < 8; i++) {
        SclHigh ();
        V = (V << 1) | (RD (SDA + 4) & 1);
        SCL_LOW ();
      }
      SDA_ (TRUE);                           // NACK: one byte only
      SclHigh ();
      SCL_LOW ();
    }
  }
  Stop ();
  return V;
}

STATIC BOOLEAN RegWrite (UINT8 Dev, UINT8 Reg, UINT8 Val)
{
  BOOLEAN Ok;

  Start ();
  Ok = Send (Dev << 1) && Send (Reg) && Send (Val);
  Stop ();
  return Ok;
}

// Results for the report in Windows (ACPI device M23E0001 reads them), at NOTES:
// 0 magic, 1 charger status | plug << 8 | mode << 16 | needs 5 V << 24, 2 port mode (1 host, 2 device), 5 0x100 = done, DEAD = skipped
STATIC VOID Note (UINTN i, UINT32 V)
{
  volatile UINT32 *R = NOTES;

  R[i] = V;
  FLUSH (&R[i & ~15U]);
}

// Set while this code runs. Still set at the next start = the phone hung or reset here (a few bits may flip during a reset).
STATIC BOOLEAN GuardIs (UINTN i, UINT64 Magic)
{
  UINT64 D;
  UINTN  N = 0;

  FLUSH (GUARD);
  for (D = GUARD[i] ^ Magic; D != 0; D &= D - 1) {
    N++;
  }
  return N <= 8;
}

STATIC VOID SetGuard (UINTN i, UINT64 V) { GUARD[i] = V; FLUSH (GUARD); }

VOID
M23UsbHostSetup (VOID)
{
  INTN    Id, St, Cc = -1, Mode, Bst;
  BOOLEAN Power = FALSE, Host = FALSE;

  for (UINTN i = 0; i < 16; i++) {
    Note (i, i == 0 ? 0x4D323355 : 0);
  }
  if (GuardIs (0, GUARD_MAGIC)) {
    Note (5, 0xDEAD);
    SetGuard (0, 0);
    DEBUG ((EFI_D_ERROR, "M23 USB: skipped, the last try reset the phone\n"));
    return;
  }
  SetGuard (0, GUARD_MAGIC);

  mSdaCtl = RD (SDA);
  mSclCtl = RD (SCL);
  WR (SDA + 4, 0);                           // output latch low; the lines are only ever driven low
  WR (SCL + 4, 0);
  SDA_ (TRUE);
  SclHigh ();
  for (UINTN i = 0; i < 9 && !(RD (SDA + 4) & 1); i++) {   // free a slave stuck in the middle of a byte
    SCL_LOW ();
    SclHigh ();
  }
  Stop ();

  Id = RegRead (CHG, 0x4E);
  St = RegRead (CHG, 0x0D);
  if (Id == 0x57 && St >= 0) {
    // Leave a possible earlier 5 V output state first, so that bit 0 of the status shows outside power only
    Mode = RegRead (CHG, 0x14);
    if (Mode >= 0 && (Mode & 0xF) == 0x7) {
      RegWrite (CHG, 0x14, (UINT8)((Mode & 0xF0) | 0x5));
      US (300000);
      St = RegRead (CHG, 0x0D);
    }
    if (St >= 0 && (St & 1)) {               // powered from outside: a hub with its own supply still needs host mode
      Cc   = RegRead (PD, 0x28);
      Host = Cc >= 0 && (Cc & 7) == 2;
    } else if (St >= 0) {
      Cc = RegRead (PD, 0x28);
      if (Cc >= 0 && (Cc & 7) == 0) {        // nothing seen yet: look for both chargers and accessories
        RegWrite (PD, 0x29, 0x41);
        RegWrite (PD, 0x2B, 0x80);
        for (UINTN i = 0; i < 20 && Cc >= 0 && (Cc & 7) == 0; i++) {
          US (50000);
          Cc = RegRead (PD, 0x28);
        }
      }
      St   = RegRead (CHG, 0x0D);
      Mode = RegRead (CHG, 0x14);
      Bst  = RegRead (CHG, 0x23);
      if (Cc >= 0 && (Cc & 7) == 2 && St >= 0 && !(St & 1) && Mode >= 0 && Bst >= 0) {
        Power = Host = TRUE;                 // Windows turns 5 V on (PWR5 in DSDT.asl), once its driver runs
      }
    }
  }
  DEBUG ((EFI_D_ERROR, "M23 USB: chip %x status %x plug %x mode %x int3 %x -> accessory %a\n", (UINT32)Id, (UINT32)St, (UINT32)Cc,
    (UINT32)RegRead (CHG, 0x14), (UINT32)RegRead (CHG, 0x0F), Power ? "YES" : "no"));
  Note (1, (UINT32)(St & 0xFF) | (UINT32)(Cc & 0xFF) << 8 | (UINT32)(RegRead (CHG, 0x14) & 0xFF) << 16 | (UINT32)Power << 24);
  WR (SCL, mSclCtl);
  WR (SDA, mSdaCtl);

  // 5 V stays off: with a powered keyboard the port did not survive the switch to host mode (v22, v23), without one it did (v21).
  // Nothing else here: v17-v21 also switched the port to host mode, read the SMMU and tested the port, and the phone hung after the
  // switch. Windows does the switch itself just before its driver starts (HOST in DSDT.asl), which works.
  Note (2, (RD (DWC3_GCTL) >> 12) & 3);
  Note (5, 0x100 | Host);
  SetGuard (0, 0);
}
