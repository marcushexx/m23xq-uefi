#!/usr/bin/env python3
"""Swap the kernel and ramdisk of a stock boot.img (header v2), keeping its header fields, dtb and cmdline.

pack_boot.py --stock boot.img --info
pack_boot.py --stock boot.img --extract-dtb stock.dtb
pack_boot.py --stock boot.img --kernel m23xq-kernel --ramdisk ramdisk --out uefi-m23xq.img
"""
import argparse, hashlib, struct, sys
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("--stock", type=Path, required=True); ap.add_argument("--info", action="store_true")
ap.add_argument("--extract-dtb", type=Path); ap.add_argument("--kernel", type=Path)
ap.add_argument("--ramdisk", type=Path); ap.add_argument("--dtb", type=Path); ap.add_argument("--out", type=Path)
ap.add_argument("--max-size", type=lambda s: int(s, 0), default=100663296, help="boot partition size (default 96 MiB)")
a = ap.parse_args()

d = a.stock.read_bytes()
if d[:8] != b"ANDROID!":
    sys.exit("to nie jest boot.img")
F = ["kernel_size", "kernel_addr", "ramdisk_size", "ramdisk_addr", "second_size", "second_addr", "tags_addr", "page_size", "header_version", "os_version"]
h = dict(zip(F, struct.unpack_from("<10I", d, 8)))
if h["header_version"] != 2:
    sys.exit(f"oczekiwano header_version 2, jest {h['header_version']}")
rdtbo_size, rdtbo_off, hdr_size, dtb_size, dtb_addr = struct.unpack_from("<IQIIQ", d, 1632)
P = h["page_size"]
pages = lambda n: (n + P - 1) // P * P
pos, part = P, {}
for k, n in (("kernel", h["kernel_size"]), ("ramdisk", h["ramdisk_size"]), ("second", h["second_size"]), ("rdtbo", rdtbo_size), ("dtb", dtb_size)):
    part[k] = d[pos:pos + n]
    pos += pages(n)
if part["dtb"][:4] != b"\xd0\x0d\xfe\xed":
    print("UWAGA: sekcja dtb nie zaczyna sie od magii FDT", file=sys.stderr)
if a.info:
    for k in F:
        print(f"{k:15} {h[k]:#x}")
    print(f"{'dtb_size':15} {dtb_size:#x}\n{'dtb_addr':15} {dtb_addr:#x}\nboard           {d[48:64].rstrip(bytes(1)).decode()}\ncmdline         {d[64:576].rstrip(bytes(1)).decode()}")
if a.extract_dtb:
    a.extract_dtb.write_bytes(part["dtb"])
    print(f"zapisano {a.extract_dtb} ({dtb_size} B)")
if a.out:
    if not a.kernel:
        sys.exit("--out wymaga --kernel")
    part["kernel"] = a.kernel.read_bytes()
    if a.ramdisk:
        part["ramdisk"] = a.ramdisk.read_bytes()
    if a.dtb:
        part["dtb"] = a.dtb.read_bytes()
    part["second"] = part["rdtbo"] = b""
    sha = hashlib.sha1()
    for k in ("kernel", "ramdisk", "second", "rdtbo", "dtb"):
        sha.update(part[k]); sha.update(struct.pack("<I", len(part[k])))
    hdr = bytearray(d[:P])
    struct.pack_into("<I", hdr, 8, len(part["kernel"])); struct.pack_into("<I", hdr, 16, len(part["ramdisk"]))
    struct.pack_into("<I", hdr, 24, 0)
    hdr[576:608] = sha.digest().ljust(32, b"\0")
    struct.pack_into("<IQ", hdr, 1632, 0, 0); struct.pack_into("<I", hdr, 1648, len(part["dtb"]))
    out = bytes(hdr) + b"".join(part[k].ljust(pages(len(part[k])), b"\0") for k in ("kernel", "ramdisk", "dtb"))
    if len(out) > a.max_size:
        sys.exit(f"obraz ma {len(out)} B, a partycja boot {a.max_size} B")
    a.out.write_bytes(out)
    print(f"zapisano {a.out}: {len(out)} B, sha256 {hashlib.sha256(out).hexdigest()}")
