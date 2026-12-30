#!/usr/bin/env python3
"""Put the winload shell code into the zero padding at the end of winload's .text page instead of the PE header page
(which is data, possibly not executable), and end it with a branch to TransferToKernel. usage: patch_winload.py <Mu-Silicium>"""
import sys
from pathlib import Path
p = Path(sys.argv[1]) / 'Silicon/Silicium/SiliciumPkg/Library/KernelErrataPatcherLib/Winload.c'
t = p.read_text(newline=''); nl = '\r\n' if '\r\n' in t else '\n'; t = t.replace('\r\n', '\n')
if 'M23: text padding' in t: print('Winload.c juz zmieniony'); sys.exit()
def r(a, b):
    global t
    assert t.count(a) == 1, (t.count(a), a); t = t.replace(a, b)
r('''STATIC
BOOLEAN
IsValidString (''', '''//
// M23: free, zero-filled and executable end of the last page of a winload section
//
STATIC EFI_PHYSICAL_ADDRESS mPadAddr = 0;

STATIC
VOID
FindPad (
  IN EFI_PHYSICAL_ADDRESS   Base,
  IN EFI_IMAGE_NT_HEADERS64 *NtHeader,
  IN UINTN                  Size)
{
  EFI_IMAGE_SECTION_HEADER *S = (EFI_IMAGE_SECTION_HEADER *)((UINTN)&NtHeader->OptionalHeader + NtHeader->FileHeader.SizeOfOptionalHeader);

  mPadAddr = 0;
  for (UINT16 i = 0; i < NtHeader->FileHeader.NumberOfSections && mPadAddr == 0; i++) {
    UINT32               Used  = MAX (S[i].Misc.VirtualSize, S[i].SizeOfRawData);
    EFI_PHYSICAL_ADDRESS Start = ALIGN_VALUE (Base + S[i].VirtualAddress + Used, 16);
    EFI_PHYSICAL_ADDRESS End   = ALIGN_VALUE (Base + S[i].VirtualAddress + Used, EFI_PAGE_SIZE);

    // Only .text and .trans (winload's own MMU switching code, so identity mapped)
    if (AsciiStrnCmp ((CHAR8 *)S[i].Name, ".t", 2) != 0 || (S[i].Characteristics & EFI_IMAGE_SCN_MEM_EXECUTE) == 0 || Start + Size > End) {
      continue;
    }

    mPadAddr = Start;
    for (EFI_PHYSICAL_ADDRESS P = Start; P < Start + Size; P += 4) {
      if (*(UINT32 *)P != 0) {
        mPadAddr = 0;
        break;
      }
    }
  }
}

STATIC
BOOLEAN
IsValidString (''')
r('''      CopyMem ((VOID *)NewTransferToKernelAddr, (CONST VOID *)ShellCode, ShellCodeSize);
''', '''      // M23: text padding is executable, the PE header page may not be
      EFI_PHYSICAL_ADDRESS Image = mWinloadBase - EFI_PAGE_SIZE;     // .text is the first section, at 0x1000
      FindPad (Image, (EFI_IMAGE_NT_HEADERS64 *)(Image + ((EFI_IMAGE_DOS_HEADER *)Image)->e_lfanew), ShellCodeSize + ARM64_INSTRUCTION_LENGTH);
      EFI_PHYSICAL_ADDRESS PadAddr = mPadAddr;
      BOOLEAN              UsePad  = PadAddr != 0;

      if (UsePad) {
        NewTransferToKernelAddr = PadAddr;
      }

      CopyMem ((VOID *)NewTransferToKernelAddr, (CONST VOID *)ShellCode, ShellCodeSize);

      if (UsePad) {
        // The shell code exits by falling off its end: continue with "b TransferToKernel"
        EFI_PHYSICAL_ADDRESS Tail = NewTransferToKernelAddr + ShellCodeSize;
        ARM64_INSTRUCTION (Tail) = 0x14000000 | (UINT32)(((TransferToKernelAddr - Tail) >> 2) & 0x3FFFFFF);
        WriteBackInvalidateDataCacheRange ((VOID *)Tail, ARM64_INSTRUCTION_LENGTH);
        InvalidateInstructionCacheRange   ((VOID *)Tail, ARM64_INSTRUCTION_LENGTH);
      }
''')
p.write_text(t.replace('\n', nl), newline=''); print('Winload.c zmieniony')
# the shell code may land in .trans, the page right after .text: unprotect that page as well
p = p.with_name('MemoryAttribute.c'); t = p.read_text(newline='')
a = 'ALIGN_VALUE ((mWinloadEnd - mWinloadBase), EFI_PAGE_SIZE);'
if 'M23' not in t:
    assert t.count(a) == 1; p.write_text(t.replace(a, a[:-1] + ' + EFI_PAGE_SIZE; // M23: + .trans'), newline='')
print('MemoryAttribute.c', p.read_text().count('M23'))
