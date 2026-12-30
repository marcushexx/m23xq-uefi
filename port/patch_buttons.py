#!/usr/bin/env python3
"""Power key = ENTER in the M23's own ButtonsDxe (Samsung reports it as key code 0x80). usage: patch_buttons.py <Mu-Silicium folder>
Applies Mu-Silicium's Galaxy A52 (a52q) patch by Robotix22: the same function sits 0x170 bytes further in the M23's driver."""
import struct, sys
from pathlib import Path
B = Path(sys.argv[1]) / 'Binaries'; D = 'QcomPkg/Drivers/ButtonsDxe/ButtonsDxe'
o = (B / 'a52q' / (D + '.efi')).read_bytes(); p = (B / 'a52q' / (D + '.patched.efi')).read_bytes()
m = bytearray((B / 'm23xq' / (D + '.efi')).read_bytes()); S = 0x170; n = 0
for i in range(0x3660, 0x3768, 4):   # just the key-reading function; the A52 file also differs in one unrelated data word
    if o[i:i+4] != p[i:i+4]:
        x, y = (struct.unpack('<I', w)[0] for w in (m[i+S:i+S+4], o[i:i+4]))
        # one instruction is "strb wzr, [x27, #flag]"; only the flag's offset differs between the two drivers
        same = x == y or (x & 0xffc003ff == y & 0xffc003ff == 0x3900037f)
        assert same, f'inny kod przy {i+S:#x}: {x:08x} {y:08x}'
        m[i+S:i+S+4] = p[i:i+4]; n += 1
assert n == 8, n
(B / 'm23xq' / (D + '.patched.efi')).write_bytes(m)
inf = B / 'm23xq' / (D + '.inf'); t = inf.read_text()
inf.write_text(t.replace('PE32|ButtonsDxe.efi|*', 'PE32|ButtonsDxe.patched.efi|*'))
print('zmienione instrukcje:', n, '| inf:', 'ButtonsDxe.patched.efi' in inf.read_text())
