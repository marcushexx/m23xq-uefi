#!/usr/bin/env python3
"""Add the bugcheck trap to the winload shell code and a report on the next boot. usage: patch_trap.py <Mu-Silicium> <bugcheck_trap.S>"""
import sys, subprocess, tempfile, os
from pathlib import Path
mu, asm = Path(sys.argv[1]), sys.argv[2]; tc = os.path.expanduser('~/m23-tools/root/usr'); env = dict(os.environ, LD_LIBRARY_PATH=tc+'/lib/x86_64-linux-gnu')
w = Path(tempfile.mkdtemp()); T = tc + '/bin/aarch64-linux-gnu-'
def run(*a): return subprocess.run([T + a[0], *map(str, a[1:])], env=env, check=True, capture_output=True, text=True).stdout
run('as', '-march=armv8.2-a', '-o', w/'t.o', asm); run('objcopy', '-O', 'binary', '-j', '.text', w/'t.o', w/'t.bin')
sym = {l.split()[-1]: int(l.split()[0], 16) for l in run('objdump', '-t', w/'t.o').splitlines() if ' .text' in l}
b = (w/'t.bin').read_bytes(); pre, post = b[:sym['pre_end']], b[sym['post']:]
arr = lambda x: '\n'.join('  ' + ' '.join(f'0x{v:02X},' for v in x[i:i+4]) for i in range(0, len(x), 4)) + '\n'
git = lambda p: subprocess.run(['git', '-C', str(mu), 'show', 'HEAD:' + p], check=True, capture_output=True, text=True).stdout
def r(t, a, c): assert t.count(a) == 1, (t.count(a), a); return t.replace(a, c)
p = 'Silicon/Qualcomm/QcomPkg/Library/ErrataPatchesLib/ShellCode.h'; t = git(p).replace('\r\n', '\n')
t = r(t, 'TransferToKernelShellCode[] = {\n', 'TransferToKernelShellCode[] = {\n  // M23 trap\n' + arr(pre)); i = t.index('};', t.index('TransferToKernelShellCode[]')); t = t[:i] + '\n  // M23 cache maintenance\n' + arr(post) + t[i:]
(mu/p).write_text(t)
p = 'Silicon/Silicium/SiliciumPkg/Library/KernelErrataPatcherLib/KernelErrataPatcherLib.c'; t = git(p).replace('\r\n', '\n')
t = r(t, 'VOID\nEFIAPI\nReadyToBootHandler (', '''//
// M23: Windows start-up record in ramoops (see bugcheck_trap.S), shown on the next boot
//
STATIC
UINTN
Bits (IN UINT64 V)
{
  UINTN n = 0;

  for ( ; V != 0; V &= V - 1) {
    n++;
  }

  return n;
}

// Majority of the three copies
STATIC
VOID
Vote (OUT UINT8 *E, IN volatile UINT8 *D, IN UINTN Size)
{
  for (UINTN i = 0; i < Size; i++) {
    E[i] = (D[i] & D[i + 0x2000]) | (D[i] & D[i + 0x4000]) | (D[i + 0x2000] & D[i + 0x4000]);
  }
}

STATIC
VOID
Printable (IN OUT CHAR8 *E, IN UINTN Size)
{
  for (UINTN i = 0; i < Size; i++) {
    E[i] = (E[i] == 0) ? 0 : ((E[i] < 0x20 || E[i] > 0x7E || E[i] == '%') ? '?' : E[i]);
  }
}

STATIC
VOID
ShowSavedBugcheck (VOID)
{
  volatile UINT64 *R = M23_REC;
  volatile UINT64 *S = (volatile UINT64 *)M23_BUG;
  UINT64           B[76];
  UINT64           Base;

  // RAM loses single bits during the reset: accept nearly matching magic numbers, take the majority of three copies
  // The stage record is in the ftrace zone of ramoops: a start of TWRP in between overwrites its header, but not the bugcheck itself.
  for (UINTN i = 0; i < 76; i++) {
    B[i] = (S[i] & S[i + 128]) | (S[i] & S[i + 256]) | (S[i + 128] & S[i + 256]);
  }

  if (Bits (R[0] ^ M23_MAGIC) + Bits (R[1] ^ ~M23_MAGIC) > 24 && Bits (B[0] ^ M23_BUG_MAGIC) + Bits (B[1] ^ ~M23_BUG_MAGIC) > 24) {
    DEBUG ((EFI_D_WARN, "M23: no saved Windows report\\n"));
    return;
  }

  R[0] = 0;
  R[1] = 0;
  if (Bits (B[0] ^ M23_BUG_MAGIC) + Bits (B[1] ^ ~M23_BUG_MAGIC) > 24) {
    DEBUG ((EFI_D_WARN, "M23: last Windows start: stage 0x%lx, no bugcheck\\n", R[2]));
    return;
  }

  // Start on an empty screen (text position is kept in the last bytes of the display memory)
  ZeroMem ((VOID *)(UINTN)0xA0000000, 1080 * 2408 * 4);
  ZeroMem ((VOID *)(UINTN)(0xA0000000 + 0x02400000 - 16), 16);
  Base = B[11] - ((B[11] & 0xFFF) == 0x850 ? 0x252850 : 0x272000);
  DEBUG ((EFI_D_ERROR, "\\n\\n\\n===== M23: WINDOWS BUGCHECK ====="));
  DEBUG ((EFI_D_ERROR, "\\nCODE 0x%lx\\nP1 0x%lx\\nP2 0x%lx\\nP3 0x%lx\\nP4 0x%lx", B[2], B[3], B[4], B[5], B[6]));
  DEBUG ((EFI_D_ERROR, "\\nKERNEL 0x%lx\\nLR +0x%lx\\nELR 0x%lx\\nESR 0x%lx\\nFAR 0x%lx\\nSTACK:", Base, B[7] - Base, B[8], B[9], B[10]));
  for (UINTN k = 12, n = 0; k < 76; k++) {
    if (B[k] >= Base + 0x200000 && B[k] < Base + 0xACD000 && n++ < 6) {
      DEBUG ((EFI_D_ERROR, " +%lx", B[k] - Base));
    }
  }

  // Shown once: the next start goes on to Windows
  for (UINTN i = 0; i < 3; i++) {
    S[i * 128]     = 0;
    S[i * 128 + 1] = 0;
  }
  WriteBackInvalidateDataCacheRange ((VOID *)M23_REC, 0x11000);

  // A driver crash: every stack word that points into kernel space. The rest is only about a missing boot disk.
  if (B[2] != 0x7B) {
    DEBUG ((EFI_D_ERROR, "\\nSTOS (numer adres):"));
    for (UINTN k = 12, n = 0; k < 76; k++) {
      if ((B[k] >> 47) == 0x1FFFF && B[k] < 0xFFFFFFFFFFFF0000ULL) {
        DEBUG ((EFI_D_ERROR, "%a%d %lx", (n++ % 3) ? "  " : "\\n", k - 12, B[k]));
      }
    }
    goto Finish;
  }

  // How the boot partition was looked up, and the disks the loader told the kernel about
  {
    volatile UINT8 *D = (volatile UINT8 *)(UINTN)(M23_DEV + 0x1800);
    CHAR8           T[65];
    UINT8           E[64];
    UINT32          Status;
    UINT64          V[2];

    T[64] = 0;
    Vote ((UINT8 *)T, D, 64);
    Printable (T, 64);
    DEBUG ((EFI_D_ERROR, "\\nSZUKA: %a", T));
    for (UINTN k = 0; k < 6; k++) {
      Vote ((UINT8 *)T, D + 64 + k * 64, 64);
      CopyMem (&Status, T + 60, 4);
      T[60] = 0;
      Printable (T, 60);
      if (T[0] != 0 || Status != 0) {
        DEBUG ((EFI_D_ERROR, "\\n %a%d: %x %a", k < 3 ? "PARTYCJA" : "DYSK", k % 3, Status, T));
      }
    }

    DEBUG ((EFI_D_ERROR, "\\nDYSKI OD LOADERA (nazwa, GUID, suma, typ, dopasowany, powtorka)"));
    for (UINTN k = 0; k < 12; k++) {
      Vote (E, D + 0x200 + k * 128, 64);
      Vote ((UINT8 *)T, D + 0x240 + k * 128, 64);
      Printable (T, 64);
      CopyMem (&Status, E + 0x10, 4);
      CopyMem (V, E + 0x28, 16);
      if (T[0] != 0) {
        DEBUG ((EFI_D_ERROR, "\\n %a %g %x %d%d%d %lx %d", T, (EFI_GUID *)(E + 0x18), Status, E[0x14], E[0x15], E[0x16], V[1], E[0x38]));
      }
    }
  }

  // Device list: every device except the software ones under ROOT, unless those have a problem
  DEBUG ((EFI_D_ERROR, "\\nURZADZENIA (nazwa, sterownik, stan, wynik, flagi, uzytk, problem, status)"));
  UINTN Seen = 0, Hidden = 0;
  for (UINTN k = 0; k < 96; k++) {
    volatile UINT8 *D = (volatile UINT8 *)(UINTN)(M23_DEV + k * 64);
    UINT8           E[64];
    UINT32          W[7];

    Vote (E, D, 64);

    CopyMem (W, E + 36, sizeof (W));
    if (W[0] == 0) {
      continue;
    }

    Seen++;
    for (UINTN i = 0; i < 36; i++) {
      E[i] = (E[i] == 0) ? 0 : ((E[i] < 0x20 || E[i] > 0x7E || E[i] == '%') ? '?' : E[i]);
    }

    CHAR8 Name[27], Service[11];
    CopyMem (Name, E, 26);
    Name[26] = 0;
    CopyMem (Service, E + 26, 10);
    Service[10] = 0;
    if (Name[0] == 'R' && Name[1] == 'O' && W[4] == 0) {
      Hidden++;
      continue;
    }

    DEBUG ((EFI_D_ERROR, "\\n%-26a %-10a %x %x %x %x %x %x", Name, Service, W[0], W[1], W[2], W[3], W[4], W[5]));
  }

  DEBUG ((EFI_D_ERROR, "\\nRAZEM %d, UKRYTE %d", Seen, Hidden));
Finish:
  DEBUG ((EFI_D_ERROR, "\\n===== ZROB ZDJECIE TEGO EKRANU =====\\n"));
  gBS->SetWatchdogTimer (0, 0, 0, NULL);
  while (TRUE) {
    gBS->Stall (1000000);
  }
}

VOID
EFIAPI
ReadyToBootHandler (''')
t = r(t, '{\n  // Save Original gBS Functions\n', '{\n  ShowSavedBugcheck ();\n\n  // Save Original gBS Functions\n')
t = r(t, '#include "KernelErrataPatcherLib.h"\n', '''#include <Library/BaseMemoryLib.h>

#include "KernelErrataPatcherLib.h"

#define M23_REC   ((volatile UINT64 *)(UINTN)0xB1B80000)
#define M23_BUG   0xB1B90000UL
#define M23_DEV   0xB1BA0000UL
#define M23_BUG_MAGIC 0x4B4347554233324DULL
#define M23_MAGIC 0x454741545333324DULL
''')
t = r(t, '  // Get Platform Shell Code\n', '''  // M23: fresh record for this start (stage 1: UEFI is about to exit)
  {
    for (UINTN i = 0; i < 0x26000 / 8; i++) {
      M23_REC[i] = 0;
    }
    M23_REC[1]  = ~M23_MAGIC;
    M23_REC[2]  = 1;
    M23_REC[0]  = M23_MAGIC;
    WriteBackInvalidateDataCacheRange ((VOID *)M23_REC, 0x26000);
  }

  // Get Platform Shell Code
''')
if '#include <Library/CacheMaintenanceLib.h>' not in t: t = r(t, '#include <Library/DebugLib.h>\n', '#include <Library/DebugLib.h>\n#include <Library/BaseLib.h>\n#include <Library/CacheMaintenanceLib.h>\n')
assert len(pre)+208+len(post) <= 0x900, f'za duzo: {len(pre)+208+len(post)}'
(mu/p).write_text(t); print('pulapka: pre', len(pre), 'post', len(post), 'razem', len(pre)+208+len(post)); (Path(asm).parent/'trap.bin').write_bytes(pre + post); print(run('objdump', '-d', w/'t.o')[:0] + 'ok')
