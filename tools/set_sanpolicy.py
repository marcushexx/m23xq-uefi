#!/usr/bin/env python3
"""Set partmgr SanPolicy to 3 (every disk stays offline and read-only) in an offline SYSTEM hive. Changes one DWORD in place."""
import struct, sys
d = bytearray(open(sys.argv[1], 'rb').read()); B = 0x1000
u = lambda o, f: struct.unpack_from('<' + f, d, o)
def subs(nk):
    n, l = u(nk + 0x18, 'I')[0], u(nk + 0x20, 'I')[0]
    def li(o):
        s, c = bytes(d[o + 4:o + 6]), u(o + 6, 'H')[0]
        for i in range(c):
            if s in (b'lf', b'lh'): yield B + u(o + 8 + 8 * i, 'I')[0]
            elif s == b'li': yield B + u(o + 8 + 4 * i, 'I')[0]
            else: yield from li(B + u(o + 8 + 4 * i, 'I')[0])
    if n: yield from li(B + l)
def name(k): return bytes(d[k + 0x50:k + 0x50 + u(k + 0x4c, 'H')[0]]).decode('latin1')
assert d[:4] == b'regf' and u(4, 'I') == u(8, 'I'), 'hive not clean'
k = B + u(0x24, 'I')[0]
for s in r'ControlSet001\Services\partmgr\Parameters'.split('\\'): k = [c for c in subs(k) if name(c).lower() == s.lower()][0]
for i in range(u(k + 0x28, 'I')[0]):
    v = B + u(B + u(k + 0x2c, 'I')[0] + 4 + 4 * i, 'I')[0]; nl, sz, off, ty = u(v + 6, 'HIII')
    if bytes(d[v + 0x18:v + 0x18 + nl]) == b'SanPolicy':
        assert ty == 4 and sz == 0x80000004; print('SanPolicy', off, '->', 3)
        struct.pack_into('<I', d, v + 0xc, 3); open(sys.argv[2], 'wb').write(d); sys.exit(0)
sys.exit('SanPolicy not found')
