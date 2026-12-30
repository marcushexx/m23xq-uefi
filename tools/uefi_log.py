#!/usr/bin/env python3
"""Pull /proc/last_kmsg over adb (TWRP, read only) and cut out what our UEFI wrote after the bootloader handed over."""
import re, subprocess, sys
from pathlib import Path

if len(sys.argv) > 1:
    raw = Path(sys.argv[1]).read_bytes()
else:
    raw = subprocess.run(["adb", "exec-out", "cat /proc/last_kmsg"], capture_output=True, timeout=60).stdout
if len(raw) < 1000:
    sys.exit("BLAD: brak last_kmsg (czy telefon jest w TWRP?)")
# Our text sits between ABL's last line and the banner of the next cold/warm XBL start.
parts = re.findall(rb"UEFI End(.*?)(?=\*\* XBL\(|\Z)", raw, re.S)
runs = []
for p in parts:
    t = re.sub(rb"[^\x09\x0a\x20-\x7e]", b"", p).decode()
    if t.strip() and not re.search(r"Linux version [0-6]\.", t):
        runs.append(t.strip())
print(f"last_kmsg: {len(raw)} B, przekazan sterowania: {len(parts)}, logow UEFI: {len(runs)}")
if runs:
    out = Path("uefi-log.txt")
    out.write_text("\n\n===== kolejny start =====\n\n".join(runs), encoding="utf-8")
    print(f"zapisano {out}\n--- koniec ostatniego logu ---")
    print("\n".join(runs[-1].splitlines()[-60:]))
