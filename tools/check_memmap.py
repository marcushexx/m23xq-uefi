#!/usr/bin/env python3
"""Check a Mu-Silicium MemoryMapLib.c against the M23's reserved memory.

check_memmap.py MemoryMapLib.c [--toml m23xq.toml] [--dts live.dts]
--dts: decompiled /sys/firmware/fdt from the phone; its fixed reserved-memory nodes are checked too.
"""
import argparse, re, sys, tomllib
from pathlib import Path

# Live FDT of an SM-M236B (M236BXXSEEZB1). It differs from the kernel source: larger ADSP and TZ regions.
KNOWN = [("hyp", 0x80000000, 0x600000), ("xbl_aop", 0x80700000, 0x160000), ("cmd_db", 0x80860000, 0x20000),
         ("sec_apps", 0x808FF000, 0x1000), ("smem", 0x80900000, 0x200000), ("cdsp_sec", 0x80B00000, 0x1E00000),
         ("pil", 0x84800000, 0x16800000), ("hdm", 0x9FB00000, 0x1000), ("cont_splash", 0xA0000000, 0x2300000),
         ("dfps", 0xA2300000, 0x100000), ("fastuh", 0xB0200000, 0x200000), ("tima", 0xB0C00000, 0x100000),
         ("kaslr", 0xB0FFF000, 0x1000), ("sec_debug", 0xB1000000, 0x900000), ("ss_plog", 0xB1900000, 0x200000),
         ("ramoops", 0xB1B00000, 0x100000), ("uh_heap", 0xB2000000, 0xE00000), ("removed", 0xC0000000, 0x5E00000), ("sec_rdx", 0x100000000, 0xAD00000), ("modem_shared", 0xD0000000, 0x6000000)]
DDR = 0x80000000

ap = argparse.ArgumentParser()
ap.add_argument("map", type=Path); ap.add_argument("--toml", type=Path); ap.add_argument("--dts", type=Path)
a = ap.parse_args()
bad = []

row = re.compile(r'^\s*\{"([^"]+)",\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+),\s*\w+,\s*\w+,\s*\w+,\s*(\w+)', re.M)
regs = [(n, int(b, 16), int(l, 16), t) for n, b, l, t in row.findall(a.map.read_text(encoding="utf-8"))]
ddr = sorted((r for r in regs if r[1] >= DDR), key=lambda r: r[1])
if not ddr:
    sys.exit("BLAD: nie znaleziono regionow DDR")

for n, b, l, _ in regs:
    if b % 4096 or l % 4096 or not l:
        bad.append(f"{n}: adres lub rozmiar nie jest wielokrotnoscia 4 KiB")
for p, q in zip(ddr, ddr[1:]):
    if p[1] + p[2] > q[1]:
        bad.append(f"nakladaja sie: {p[0]} (do {p[1]+p[2]:#x}) i {q[0]} (od {q[1]:#x})")
for need in ("DXE Heap", "Display Reserved", "UEFI FD", "UEFI Stack", "Info Blk"):
    if need not in {r[0] for r in regs}:
        bad.append(f"brak wymaganego regionu: {need}")

def covered(name, base, size):
    pos, end = base, base + size
    for n, b, l, t in ddr:
        if b < end and b + l > base:
            if t != "Reserv":
                bad.append(f"{name} {base:#x}+{size:#x}: lezy w '{n}' typu {t}, a musi byc Reserv")
            if b > pos:
                break
            pos = max(pos, b + l)
    if pos < end:
        bad.append(f"{name} {base:#x}+{size:#x}: luka od {pos:#x} - RamManagerDxe odda ja jako wolny RAM")

for k in KNOWN:
    covered(*k)
checked = len(KNOWN)

if a.dts:
    text = a.dts.read_text(encoding="utf-8", errors="replace")
    m = re.search(r"^\treserved-memory\s*\{(.*?)^\t\};", text, re.S | re.M)
    if not m:
        bad.append("w --dts nie ma wezla reserved-memory")
    else:
        found = 0
        for name, body in re.findall(r"^\t\t([\w,@.-]+)\s*\{(.*?)^\t\t\};", m.group(1), re.S | re.M):
            r = re.search(r"^\s*reg = <([^>]+)>", body, re.M)
            if not r:
                continue
            c = [int(x, 0) for x in r.group(1).split()]
            if len(c) % 4:
                bad.append(f"{name}: nieoczekiwany format reg")
                continue
            for i in range(0, len(c), 4):
                base, size = c[i] << 32 | c[i+1], c[i+2] << 32 | c[i+3]
                if size:
                    covered(f"[dts] {name}", base, size)
                    found += 1
        checked += found
        if not found:
            bad.append("w --dts nie znaleziono zadnego stalego regionu")

if a.toml:
    fd = tomllib.loads(a.toml.read_text(encoding="utf-8"))["uefi_fd"]
    r = next((r for r in regs if r[0] == "UEFI FD"), None)
    if r and (r[1], r[2]) != (fd["base"], fd["size"]):
        bad.append("UEFI FD w mapie i w .toml maja rozne adresy")

for n, b, l, t in ddr:
    print(f"{b:#011x}-{b+l:#011x} {l/1048576:9.3f} MiB {t:7} {n}")
bad = list(dict.fromkeys(bad))
print("\n" + ("\n".join("BLAD: " + x for x in bad) if bad else f"OK: brak nakladek, {checked} zastrzezonych regionow chronionych"))
sys.exit(bool(bad))
