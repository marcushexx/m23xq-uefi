#!/usr/bin/env python3
"""Mu-Silicium: read the keys every 20 ms while "[Volume Up] Boot Manager" is shown. usage: patch_bootmenu.py <Mu-Silicium folder>

BDS reads the keyboard once a second and the phone's button driver reports a key only while being read, so short presses got lost.
"""
import sys
from pathlib import Path
L = Path(sys.argv[1]) / 'Silicon/Silicium/SiliciumPkg/Library/BootManagerLib'
MARK = 'PollBootManagerKeys'

def edit(name, pairs):
    p = L / name; t = p.read_text()
    if MARK in t: print(name, 'juz zmieniony'); return
    for a, b in pairs:
        assert t.count(a) == 1, (name, t.count(a), a)
        t = t.replace(a, b)
    p.write_text(t); print(name, 'zmieniony')

edit('KeyCallback.c', [('BOOLEAN\nEnterBootManager ()\n', '''// Read the keys for the given time. Volume Down works as well, in case Volume Up is not seen.
VOID
PollBootManagerKeys (IN UINTN Milliseconds)
{
  EFI_INPUT_KEY Key;

  for (UINTN i = 0; i < Milliseconds / 20 && !mEnterBootManager; i++) {
    while (gST->ConIn != NULL && !EFI_ERROR (gST->ConIn->ReadKeyStroke (gST->ConIn, &Key))) {
      DEBUG ((EFI_D_ERROR, "%a: Scan Code 0x%x, Char 0x%x\\n", __FUNCTION__, Key.ScanCode, Key.UnicodeChar));

      if (Key.ScanCode == SCAN_UP || Key.ScanCode == SCAN_DOWN) {
        mEnterBootManager = TRUE;
      }
    }

    gBS->Stall (20000);
  }
}

BOOLEAN
EnterBootManager ()
''')])
h = (L / 'BootManager.h').read_text()
anchor = next(a for a in ('BOOLEAN\nEnterBootManager ();', 'BOOLEAN\nEnterBootManager (VOID);') if a in h)
edit('BootManager.h', [(anchor, 'VOID\nPollBootManagerKeys (IN UINTN Milliseconds);\n\n' + anchor)])
edit('BootManager.c', [('''    AsciiPrintXY (XPos, YPos, &Color, NULL, ComboMessage);
  }
''', '''    AsciiPrintXY (XPos, YPos, &Color, NULL, ComboMessage);
  }

  // Watch the Keys for most of this Second
  if (TimeoutRemain != 0) {
    PollBootManagerKeys (900);
  }
''')])
