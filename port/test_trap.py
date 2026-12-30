#!/usr/bin/env python3
"""Run the diagnostic code against the real ntoskrnl.exe image in qemu (bare metal, EL1). usage: test_trap.py <trap.bin> <ntoskrnl.exe> <qemu>"""
import re, sys, struct, subprocess, tempfile, os
from pathlib import Path
MODE = sys.argv[4]  # page | block: how the kernel image is mapped
trap, pe, qemu = Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).read_bytes(), sys.argv[3]
u = lambda b, o, s='<I': struct.unpack_from(s, b, o)[0]
h = u(pe, 60); so = h + 24 + u(pe, h + 20, '<H'); img = bytearray(0x103d000); img[:0x1000] = pe[:0x1000]
for i in range(u(pe, h + 6, '<H')):
    vs, va, rs, rp = struct.unpack_from('<IIII', pe, so + 40 * i + 8); n = min(rs, vs); img[va:va + n] = pe[rp:rp + n]
orig = bytes(img); PD, PN = u(orig, h + 160), u(orig, h + 164); fns = [u(orig, PD + 8 * i) for i in range(PN // 8)]
BC = [x for x in (0x252850, 0x272000) if u(orig, x) == 0xd503237f and u(orig, x + 0x18) == 0xd11643ff]; assert len(BC) == 1; BC = BC[0]
INIT, IEND, TEND = (0xa09000, 0xa8b816, 0x5a9bc8) if BC == 0x252850 else (0xa4a000, 0xaccf70, 0x5d865c); print('KeBugCheck2', hex(BC))
ok = lambda r, a, b: a <= r < b and u(orig, r) == 0xd503237f and not BC <= r < BC + 0xb0
init = [r for r in fns if ok(r, INIT, IEND)]; text = [r for r in fns if ok(r, 0x200000, TEND)]
t1, t2 = init[5], text[7]
for r in (t1, t2): img[r + 4:r + 8] = struct.pack('<I', 0xd65f03c0)          # make the two test functions return at once
mark = [0x1111111111111111 * i for i in range(1, 11)]
img[0x300400:0x300410] = struct.pack('<4I', 0xd518201f, 0xd518204b, 0xd5033fdf, 0xd63f0120)  # msr ttbr0,xzr; msr tcr,x11; isb; blr x9
ROOT = 0xd121e0; NV = 0xfffff80012000000 + 0x301000; NODES = []     # fake device tree: (name, service, state, child, sibling, parent)
def node(i, name, svc, state, child, sib, par):
    o = 0x301000 + 0x400 * i; a = lambda x: 0 if x is None else NV + 0x400 * x; n8 = name.encode('utf-16le'); s8 = svc.encode('utf-16le')
    img[o:o + 0x400] = bytes(0x400); struct.pack_into('<4Q', img, o, a(sib), a(child), a(par), 0)
    struct.pack_into('<HHxxxxQHHxxxxQ', img, o + 0x28, len(n8), len(n8), NV + 0x400 * i + 0x200 if n8 else 0, len(s8), len(s8), NV + 0x400 * i + 0x300 if s8 else 0)
    img[o + 0x200:o + 0x200 + len(n8)] = n8; img[o + 0x300:o + 0x300 + len(s8)] = s8
    w6 = [0xc0000001 + i, 0x20000 + i, i, 0, 10 + i, 0xc0000034]; struct.pack_into('<I', img, o + 0x12c, state); struct.pack_into('<6I', img, o + 0x188, *w6)
    NODES.append(name[:26].encode().ljust(26, b'\0') + svc[:10].encode().ljust(10, b'\0') + struct.pack('<7I', state, *w6))
if BC == 0x272000:
    node(0, 'HTREE\\ROOT\\0', '', 0x30a, 1, None, None); node(1, 'ACPI_HAL\\PNP0C08\\0', 'ACPI', 0x30a, 2, 4, 0)
    node(2, 'ACPI\\QCOM24A5\\0', 'storufs', 0x30a, 3, None, 1); node(3, 'SCSI\\Disk&Ven_SAMSUNG&Prod_KM2V8001CM\\0', 'disk', 0x302, None, None, 2)
    node(4, '', 'averyverylongservice', 0x311, None, None, 0); img[ROOT:ROOT + 8] = struct.pack('<Q', NV)
ARC = []; LINKS = []
if BC == 0x272000:                                     # P1 string, the loader's disks, and stand-ins for the two symbolic link calls
    KB = 0xfffff80012000000; P1 = KB + 0x304000; nm = '\\ArcName\\multi(0)disk(0)rdisk(0)partition(34)'.encode('utf-16le')
    struct.pack_into('<HHxxxxQ', img, 0x304000, len(nm), len(nm) + 2, P1 + 0x100); img[0x304100:0x304100 + len(nm)] = nm
    H = 0xd42680; e = [0x305000, 0x305200]
    for i, o in enumerate(e):
        img[o:o + 0x200] = bytes(range(256)) * 2; struct.pack_into('<QQ', img, o, KB + (e[i + 1] if i + 1 < len(e) else H), KB + (e[i - 1] if i else H))
        s = b'multi(0)disk(0)rdisk(%d)' % i; struct.pack_into('<Q', img, o + 0x18, KB + o + 0x100); img[o + 0x100:o + 0x101 + len(s)] = s + b'\0'
        ARC.append(bytes(img[o + 0x10:o + 0x50]) + s.ljust(64, b'\0'))
    struct.pack_into('<QQ', img, H, KB + e[0], KB + e[-1])
    tgt = [r'\Device\Harddisk0\Partition34', '', r'\Device\Harddisk0\DR0', '']; st = [0, 0xc0000024, 0, 0xc0000034]
    for i, s in enumerate(tgt): img[0x306000 + 256 * i:0x306100 + 256 * i] = struct.pack('<II', st[i], 2 * len(s)) + s.encode('utf-16le').ljust(248, b'\0')
    pad = lambda s, c: s.encode().ljust(60, b'\0') + struct.pack('<I', c); z64 = bytes(64)
    LINKS = [pad(tgt[0], 0), pad('', st[1]), z64, pad(tgt[2], 0), pad('', st[3]), z64]; img[0x307000:0x308000] = bytes(0x1000)
    stub = f'''.arch armv8.2-a
open: adr x9,. + (0x307000-0x201010)
 ldr w10,[x9]
 ldr x11,[x2,#16]
 ldr w12,[x2]
 cmp w12,#0x30
 b.ne bad
 ldr w12,[x2,#24]
 cmp w12,#0x240
 b.ne bad
 ldrh w12,[x11]
 add x13,x9,#0x10
 str w12,[x13,w10,uxtw #2]
 ldr x11,[x11,#8]
 ldrh w12,[x11,#2]
 add x13,x9,#0x20
 str w12,[x13,w10,uxtw #2]
 add w11,w10,#1
 str w11,[x9]
 mov x11,#0x123
 str x11,[x0]
 msr ttbr0_el1,xzr
 mrs x11,tcr_el1
 orr x11,x11,#0x80
 msr tcr_el1,x11
 isb
 tlbi vmalle1
 dsb sy
 isb
 adr x9,. + (0x306000-0x201074)
 add x9,x9,x10,lsl #8
 ldr w0,[x9]
 ret
bad: mov w0,#0xc0000001
 ret
 .org 0x230
query: cmp x0,#0x123
 b.ne bad
 adr x9,. + (0x307000-0x201248)
 ldr w10,[x9]
 sub w10,w10,#1
 adr x9,. + (0x306000-0x201254)
 add x9,x9,x10,lsl #8
 ldr w10,[x9,#4]
 ldrh w11,[x1,#2]
 cmp w10,w11
 b.hi bad
 strh w10,[x1]
 ldr x11,[x1,#8]
 add x9,x9,#8
1: cbz w10,2f
 ldrh w12,[x9],#2
 strh w12,[x11],#2
 sub w10,w10,#2
 b 1b
2: mov w0,#0
 ret
'''
    adr = lambda a: f'movz x9,#{a >> 48 & 0xffff},lsl #48\n movk x9,#{a >> 32 & 0xffff},lsl #32\n movk x9,#{a >> 16 & 0xffff},lsl #16\n movk x9,#{a & 0xffff}'
    stub = re.sub(r'adr x9,. \+ \((0x\w+)-0x\w+\)', lambda m: adr(KB + int(m[1], 16)), stub)
    w0 = Path(tempfile.mkdtemp()); (w0/'s.S').write_text(stub); tc0 = os.path.expanduser('~/m23-tools/root/usr'); e0 = dict(os.environ, LD_LIBRARY_PATH=tc0 + '/lib/x86_64-linux-gnu')
    for c in (['as', '-o', w0/'s.o', w0/'s.S'], ['objcopy', '-O', 'binary', w0/'s.o', w0/'s.bin']): subprocess.run([tc0 + '/bin/aarch64-linux-gnu-' + c[0], *map(str, c[1:])], env=e0, check=True)
    sb = (w0/'s.bin').read_bytes(); img[0x201010:0x201010 + len(sb)] = sb
CODE, P1 = (0x7b, P1) if BC == 0x272000 else (0x7e, 0x1001)
K, L, S, T = 0x50000000, 0x4ff00000, 0x4fe00000, 0x4e000000
KV, REC, RING = 0xfffff80012000000, 0xB1B80000, 0xB1B90000
# TTBR0: identity, 1 GB blocks (the first one device); TTBR1: kernel at KV with 4 KB pages, or 2 MB blocks
tb = bytearray(0x20000); put = lambda pg, i, v: struct.pack_into('<Q', tb, pg * 0x1000 + 8 * i, v); A = 0x700 | 1
put(0, 0, T + 0x1000 | 3)
for i in range(4): put(1, i, i << 30 | A | (0 if i else 4))
put(2, KV >> 39 & 511, T + 0x3000 | 3); put(3, KV >> 30 & 511, T + 0x4000 | 3)
for b in range(9):
    i = (KV >> 21 & 511) + b
    if MODE == 'block': put(4, i, K + (b << 21) | A)
    else:
        put(4, i, T + (5 + b) * 0x1000 | 3)
        for q in range(512): put(5 + b, q, K + (b << 21) + (q << 12) | A | 2)
w = Path(tempfile.mkdtemp()); s = w / 't.S'
s.write_text(f'''.arch armv8.2-a
.macro mv r,v
 movz \\r,#((\\v)&0xffff)
 movk \\r,#((\\v)>>16),lsl #16
.endm
 mv x0,{S}
 mov sp,x0
 ldr x0,=0xff04
 msr mair_el1,x0
 movz x0,#0x04ff
 msr mair_el1,x0
 ldr x0,=0x5b5103510
 msr tcr_el1,x0
 mv x0,{T}
 msr ttbr0_el1,x0
 mv x0,{T + 0x2000}
 msr ttbr1_el1,x0
 dsb sy
 isb
 mrs x0,sctlr_el1
 orr x0,x0,#1
 orr x0,x0,#4
 orr x0,x0,#0x1000
 msr sctlr_el1,x0
 isb
 mv x0,{L}
 .incbin "{sys.argv[1]}"
 mv x21,{L + 0x2000}
 stp x0,x1,[x21,#64]
 mrs x5,daif
 str x5,[x21,#80]
 ldr x19,={KV + t1}
 ldr x20,={KV + t2}
 mov x0,#0x11
 mov x1,#0x22
 mov x2,#0x33
 mov x3,#0x44
 blr x19
 blr x20
 blr x20
 mv x21,{L + 0x2000}
 stp x0,x1,[x21]
 stp x2,x3,[x21,#16]
 mov x4,sp
 str x4,[x21,#32]
 mov w4,#0x600d
 str w4,[x21,#40]
 ldr x9,={KV + BC}
 ldr x10,={KV + 0x300000}
 mov sp,x10
 adr x10,1f
 mrs x11,tcr_el1
 orr x11,x11,#0x80
 mov x0,#{CODE}
 ldr x1,={P1}
 mov x2,#0x1002
 mov x3,#0x1003
 mov x4,#0x1004
 ldr x12,={KV + 0x300400}   // drops TTBR0 (as in the kernel) and calls KeBugCheck2
 br x12
1: wfi
 b 1b
 .ltorg
''')
lb = bytearray(0x1000); struct.pack_into('<Q', lb, 16, L + 0x100); struct.pack_into('<Q', lb, 0x130, KV); struct.pack_into('<I', lb, 0x140, 0x103d000)
tc = os.path.expanduser('~/m23-tools/root/usr'); e = dict(os.environ, LD_LIBRARY_PATH=tc + '/lib/x86_64-linux-gnu')
for c in (['as', '-o', w/'t.o', s], ['objcopy', '-O', 'binary', w/'t.o', w/'t.bin']): subprocess.run([tc + '/bin/aarch64-linux-gnu-' + c[0], *map(str, c[1:])], env=e, check=True)
(w/'k.bin').write_bytes(img); (w/'l.bin').write_bytes(lb); (w/'tb.bin').write_bytes(tb)
cmd = f'sleep 6\npmemsave {K} {0x103d000} "{w}/k.out"\npmemsave {L} {0x3000} "{w}/l.out"\npmemsave {REC} {0x26000} "{w}/r.out"\ninfo registers\nquit\n'
q = subprocess.Popen(qemu.split() + ['-M', 'virt', '-cpu', 'cortex-a76', '-m', '2560', '-nic', 'none', '-display', 'none', '-serial', 'none', '-monitor', 'stdio'] + sum([['-device', f'loader,file={w}/{f},addr={a},force-raw=on'] for f, a in (('t.bin', 0x48000000), ('k.bin', K), ('l.bin', L), ('tb.bin', T))], []) + ['-device', 'loader,addr=0x48000000,cpu-num=0'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
import time; time.sleep(8); out, _ = q.communicate(cmd.split('\n', 1)[1], timeout=20)
if not (w/'l.out').exists(): sys.exit(out[-1500:])
k, l = (w/'k.out').read_bytes(), (w/'l.out').read_bytes()
print('regs', [hex(x) for x in struct.unpack_from('<5Q', l, 0x2000)], 'done', hex(u(l, 0x2028)))
if u(l, 0x2028) != 0x600d: print(out[-1500:])
touched = {i // 0x1000 for i in range(0, len(k), 4) if k[i:i+4] != img[i:i+4]} - {0x307, 0x2ff}  # stand-in data, stack below 0x300000
print('zmienione strony jadra', sorted(map(hex, touched))); 
errata = {i // 0x1000 for i in range(0x200000, TEND, 4) if u(orig, i) & ~31 in (0xd5381020, 0xd51bd2a0, 0xd53bd2a0) or u(orig, i) & 0xfffff000 == 0xd53bd000}
print('miejsca poprawek', sorted(map(hex, errata))); assert BC // 0x1000 in touched and touched <= errata | {BC // 0x1000}
n = [i for i in range(BC & ~0xfff, (BC & ~0xfff) + 0x1000, 4) if k[i:i+4] != img[i:i+4]]; print('pulapka', hex(n[0]), '-', hex(n[-1] + 4)); assert n[0] >= BC and n[-1] < BC + 0xc60, (hex(n[0]), hex(n[-1]))
print('x0/x1 dla jadra', [hex(x) for x in struct.unpack_from('<2Q', l, 0x2040)], 'daif', hex(struct.unpack_from('<Q', l, 0x2050)[0])); assert struct.unpack_from('<Q', l, 0x2040)[0] == L
z = (w/'r.out').read_bytes(); q = struct.unpack_from('<16Q', z); print('etap', hex(q[2]), 'kernel', hex(q[9])); assert q[2] == 2 and q[9] == KV
c = [z[0x10000 + 0x400 * i:0x10400 + 0x400 * i] for i in range(3)]; b = struct.unpack_from('<76Q', c[0])
print('bugcheck', c[0][:8], [hex(x) for x in b[2:7]], 'baza', hex(b[11] - BC)); assert c[0] == c[1] == c[2] and c[0][:8] == b'M23BUGCK' and b[1] == b[0] ^ (1 << 64) - 1
assert b[2:7] == (CODE, P1, 0x1002, 0x1003, 0x1004) and b[11] == KV + BC and struct.pack('<64Q', *b[12:76]) == img[0x300000:0x300200]
d = z[0x20000:0x22000]; assert d == z[0x22000:0x24000] == z[0x24000:0x26000]
print('urzadzenia', len(NODES), [d[64 * i:64 * i + 26].rstrip(b'\0') for i in range(len(NODES))]); exp = b''.join(NODES).ljust(0x1800, b'\0') + (nm[::2].ljust(64, b'\0') + b''.join(LINKS) + bytes(64) + b''.join(ARC) if LINKS else b'')
if LINKS:
    print('szuka', d[0x1800:0x1840].rstrip(b'\0')); [print(' link', hex(u(d, 0x187c + 64 * i)), d[0x1840 + 64 * i:0x187c + 64 * i].rstrip(b'\0')) for i in range(6)]
    print('dlugosci nazw', struct.unpack_from('<4I', k, 0x307010)); assert struct.unpack_from('<4I', k, 0x307010) == (len(nm), 58, len(nm) - 26, 42)
assert d == exp.ljust(0x2000, b'\0'); print('TEST_OK')
