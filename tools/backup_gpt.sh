#!/bin/bash
# Read-only: save the partition tables (first and last 1 MiB of every internal disk) to backup/gpt. Phone in TWRP.
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e; mkdir -p backup/gpt
[ "$(adb shell getprop ro.product.device | tr -d '\r')" = m23xq ] || { echo "STOP: to nie jest m23xq"; exit 1; }
DISKS=$(adb shell 'cd /sys/block; ls -d sd?' | tr -d '\r'); [ -n "$DISKS" ]
for d in $DISKS; do B=$(adb shell blockdev --getsize64 /dev/block/$d </dev/null | tr -d '\r'); M=$((B / 1048576))
  adb exec-out "dd if=/dev/block/$d bs=1048576 count=1 2>/dev/null" </dev/null > backup/gpt/$d-start.bin
  adb exec-out "dd if=/dev/block/$d bs=1048576 skip=$((M - 1)) 2>/dev/null" </dev/null > backup/gpt/$d-end.bin
  python -I - backup/gpt $d $B <<'E'
import sys,struct,zlib
p,d,B=sys.argv[1:]; a=open(f'{p}/{d}-start.bin','rb').read(); z=open(f'{p}/{d}-end.bin','rb').read()
s=next((s for s in(4096,512) if a[s:s+8]==b'EFI PART'),0)
if not s: print(d,B,'bez GPT'); sys.exit(0)
h=bytearray(a[s:s+92]); c=struct.unpack_from('<I',h,16)[0]; h[16:20]=bytes(4)
n,e=struct.unpack_from('<II',h,80); t=a[2*s:2*s+n*e]
ok=zlib.crc32(h)==c and zlib.crc32(t)==struct.unpack_from('<I',h,88)[0] and z[-s:][:8]==b'EFI PART'
print(d,B,'partycji',sum(t[i*e:i*e+16]!=bytes(16) for i in range(n)),'GPT_OK' if ok else 'GPT_BLAD'); sys.exit(not ok)
E
done; echo GPT_KOPIA_OK
