#!/usr/bin/env python3
"""Used blocks of a sparse image, in 1 MiB steps. usage: sparse_send.py <img> list | sparse_send.py <img> stream"""
import os, sys
M = 1 << 20; f = os.open(sys.argv[1], os.O_RDONLY); size = os.fstat(f).st_size
def ranges():
    r = []; p = 0
    while p < size:
        try: a = os.lseek(f, p, os.SEEK_DATA)
        except OSError: break
        p = os.lseek(f, a, os.SEEK_HOLE); a //= M; b = (p + M - 1) // M
        if r and a <= r[-1][1] + 1: r[-1][1] = max(b, r[-1][1])      # join small gaps
        else: r.append([a, b])
    for a, b in r:
        while a < min(b, size // M): n = min(2048, min(b, size // M) - a); yield a, n; a += n
if sys.argv[2] == 'list':
    for a, n in ranges(): print(a, n)
    print('TAIL', size % M)
else:                                        # stream: every range, then the last incomplete MiB
    for a, n in [(a * M, n * M) for a, n in ranges()] + [(size // M * M, size % M)]:
        while n: d = os.pread(f, min(n, 4 * M), a); sys.stdout.buffer.write(d); a += len(d); n -= len(d)
