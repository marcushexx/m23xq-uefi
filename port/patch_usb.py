#!/usr/bin/env python3
"""USB host port for an OS on the M23. usage: patch_usb.py <Mu-Silicium folder>
1. BDS calls M23UsbHostSetup() (M23Usb.c) after the USB controller has been started.
2. UsbConfigDxe no longer shuts USB down at ExitBootServices (same change as Mu-Silicium's a52q/a52sxq drivers by Gustave Monce)."""
import struct, sys
from pathlib import Path
mu = Path(sys.argv[1]); here = Path(__file__).parent; L = mu / 'Silicon/Silicium/SiliciumPkg/Library/BootManagerLib'
# the pins must be those of i2c@984000 (SM5714) in the phone's own device tree and not reserved for TrustZone
import re
src = (here / 'M23Usb.c').read_text(encoding='utf-8'); dts = (here.parent / 'live.dts').read_text(encoding='utf-8', errors='replace')
bus = dts[dts.index('i2c@984000 {'):]; assert bus.index('sm5714@49') < bus.index('i2c@988000')
ph = re.search(r'pinctrl-0 = <(0x[0-9a-f]+)>', bus)[1]; st = dts[dts.index(f'phandle = <{ph}>;'):]
want = [int(x) for x in re.findall(r'gpio(\d+)', re.search(r'pins = ([^;]+);', st)[1])]
have = [(int(re.search(rf'#define {n} +0x([0-9A-F]+)UL', src)[1], 16) - 0x0F100000) // 0x1000 for n in ('SDA', 'SCL')]
r = [int(x, 16) for x in re.search(r'gpio-reserved-ranges = <([^>]+)>', dts)[1].split()]; bad = {p for a, n in zip(r[::2], r[1::2]) for p in range(a, a + n)}
assert have == want and not bad & set(have), (have, want, bad); print('piny I2C', have, 'zgodne z telefonem, chronione:', sorted(bad))
(L / 'M23Usb.c').write_text((here / 'M23Usb.c').read_text(encoding='utf-8'))
def edit(name, mark, pairs):
    t = (L / name).read_text()
    if mark in t: print(name, 'juz zmieniony'); return
    for a, b in pairs: assert t.count(a) == 1, (name, t.count(a), a); t = t.replace(a, b)
    (L / name).write_text(t); print(name, 'zmieniony')
edit('BootManagerLib.inf', 'M23Usb.c', [('  KeyCallback.c\n', '  KeyCallback.c\n  M23Usb.c\n'), ('  PrintLib\n', '  PrintLib\n  CacheMaintenanceLib\n')])
edit('BootManager.c', 'M23UsbHostSetup', [
    ('  EfiEventGroupSignal (&gUsbControllerInitGuid);\n', '  EfiEventGroupSignal (&gUsbControllerInitGuid);\n\n  // Power a USB Accessory and use Host Mode\n  M23UsbHostSetup ();\n'),
    ('#include "BootManager.h"\n', '#include "BootManager.h"\n\nVOID\nM23UsbHostSetup (VOID);\n')])
D = mu / 'Binaries/m23xq/QcomPkg/Drivers/UsbConfigDxe'; b = bytearray((D / 'UsbConfigDxe.efi').read_bytes()); w = lambda o: struct.unpack_from('<I', b, o)[0]
# ExitBootServices callback at 0x16e4: str x19,[sp,#-32]!; stp x29,x30,[sp,#16]; add x29,sp,#0x10; bl <deinit>  ->  ret
assert (w(0x16e4), w(0x16e8), w(0x16ec)) == (0xF81E0FF3, 0xA9017BFD, 0x910043FD) and w(0x16f0) == 0x94000000 | (0x4740 - 0x16f0) // 4, [hex(w(0x16e4 + 4 * i)) for i in range(4)]
# it is registered for exactly this event: adrp x2,0x1000; ...; add x2,x2,#0x6e4 and the GUID at 0x12028
assert w(0x1854) == 0x911B9042 and b[0x12028:0x12038] == bytes.fromhex('55f0ab27b8b1264c8048748f37baa2df')
struct.pack_into('<I', b, 0x16e4, 0xD65F03C0); (D / 'UsbConfigDxe.patched.efi').write_bytes(b)
inf = D / 'UsbConfigDxe.inf'; inf.write_text(inf.read_text().replace('PE32|UsbConfigDxe.efi|*', 'PE32|UsbConfigDxe.patched.efi|*'))
print('UsbConfigDxe: wylaczanie USB usuniete |', 'UsbConfigDxe.patched.efi' in inf.read_text())
