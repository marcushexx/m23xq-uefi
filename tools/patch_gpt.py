#!/usr/bin/env python3
"""Five changes in the M23's sda partition table, for Windows: userdata becomes "basic data"; modem gets read-only + hidden + no drive letter.
sda gets its own disk identifier:
Samsung gave all six disks (sda-sdf) the same one, and Windows keeps disks with a duplicate identifier offline. Ten partitions share one "unique" identifier, for which Windows (partmgr) also takes the whole disk offline: each gets its own, derived from its name.
cache holds the Windows boot files and becomes an "EFI system partition": without one, Windows setup stops with c0000452.
No partition moves. Input: first and last 1 MiB of sda. usage: patch_gpt.py <start.bin> <end.bin> <new-start.bin> <new-end.bin>"""
import struct, sys, uuid, zlib
S, M = 4096, 1 << 20; st, en = (bytearray(open(p, 'rb').read()) for p in sys.argv[1:3]); assert len(st) == len(en) == M
BASIC = uuid.UUID('ebd0a0a2-b9e5-4433-87c0-68b6b72699c7').bytes_le; crc = lambda b: zlib.crc32(b) & 0xffffffff
def table(d, h, base):                       # h: offset of the header in d, base: offset in d of LBA 0
    H = d[h:h + 92]; assert H[:8] == b'EFI PART'; z = bytearray(H); z[16:20] = bytes(4); assert crc(z) == struct.unpack_from('<I', H, 16)[0], 'header crc'
    lba, n, sz, c = struct.unpack_from('<QIII', H, 72); o = base + lba * S; assert sz == 128 and o >= 0 and o + n * sz <= M and crc(d[o:o + n * sz]) == c, 'table crc'; return o, n
def patch(d, h, base):
    o, n = table(d, h, base)
    for i, name, a, b in ((34, 'userdata', 2755072, 31131642), (24, 'modem', 102400, 144383), (30, 'cache', None, None)):
        e = o + 128 * (i - 1); assert d[e + 56:e + 128].decode('utf-16le').rstrip('\0') == name; x, y = struct.unpack_from('<QQ', d, e + 32); assert (x, y) == (a, b) or (a is None and y - x + 1 == 51200)
        if name == 'userdata': d[e:e + 16] = BASIC
        elif name == 'cache': d[e:e + 16] = uuid.UUID('c12a7328-f81f-11d2-ba4b-00a0c93ec93b').bytes_le
        else: struct.pack_into('<Q', d, e + 48, struct.unpack_from('<Q', d, e + 48)[0] | 0xD << 60)
    dup = uuid.UUID('0fc63daf-8483-4772-8e79-3d69d8477de4').bytes_le; k = 0
    for i in range(n):
        e = o + 128 * i
        if d[e:e + 16] != bytes(16) and d[e + 16:e + 32] == dup:
            d[e + 16:e + 32] = uuid.uuid5(uuid.UUID('bd8d2530-4027-4a01-a8f6-f8d45b231f9b'), '%d:' % (i + 1) + d[e + 56:e + 128].decode('utf-16le').rstrip('\0')).bytes_le; k += 1
    assert k == 10, k
    d[h + 56:h + 72] = uuid.UUID('bd8d2530-4027-4a01-a8f6-f8d45b231f9b').bytes_le
    struct.pack_into('<I', d, h + 88, crc(d[o:o + n * 128])); d[h + 16:h + 20] = bytes(4); struct.pack_into('<I', d, h + 16, crc(d[h:h + 92])); table(d, h, base)
o1, o2 = bytes(st), bytes(en); last = struct.unpack_from('<Q', st, S + 32)[0]
patch(st, S, 0); patch(en, M - S, M - (last + 1) * S)
for n, a, b in (('start', o1, st), ('end', o2, en)): print(n, 'zmienione bajty', sum(x != y for x, y in zip(a, b)))
for p, d in zip(sys.argv[3:5], (st, en)): open(p, 'wb').write(d)
print('GPT_PATCH_OK dysk', (last + 1) * S)
