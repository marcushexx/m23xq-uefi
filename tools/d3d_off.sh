#!/bin/bash
# Switches off the Direct3D library on the M23's Windows disk without touching the file system: in the one 4 KB page that holds the names
# "OpenAdapter10*" the first letters become "X", so Windows finds no start function and refuses the library cleanly.
# usage: d3d_off.sh find | write      find only reads. Phone in TWRP.
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e -o pipefail
U=/dev/block/by-name/userdata; D=port/m23d3d-v3-stale/pakiet/m23d3d.dll; w=$TEMP/m23/d3doff; mkdir -p "$w"; die(){ echo "STOP: $1"; exit 1; }; t(){ tr -d '\r'; }
python -I - "$D" "$(cygpath -m "$w")" <<'P'
import sys,re,hashlib
d=open(sys.argv[1],'rb').read(); h=[m.start() for m in re.finditer(rb'(?<=\0)OpenAdapter10(_2)?\0',d)]; p=h[0]//4096
assert len(h)==2 and h[1]//4096==p
o=d[p*4096:p*4096+4096]; n=bytearray(o)
for x in h: n[x%4096]=ord('X')
assert sum(a!=b for a,b in zip(o,n))==2
open(sys.argv[2]+'/old','wb').write(o); open(sys.argv[2]+'/new','wb').write(n)
P
[ "$(adb get-state | t)" = recovery ] || die "telefon nie jest w TWRP"
[ "$(adb shell getprop ro.product.device | t)" = m23xq ] || die "to nie jest m23xq"
[ "$(adb shell readlink -f $U | t)" = /dev/block/sda34 ] || die "userdata nie jest sda34"
[ "$(adb shell blockdev --getsize64 $U | t)" = 116230434816 ] || die "zly rozmiar userdata"
s(){ sha256sum < "$w/$1" | cut -d' ' -f1; }; at(){ adb shell "dd if=$U bs=4096 skip=$1 count=1 2>/dev/null | sha256sum" | t | cut -d' ' -f1; }
if [ "$1" = find ]; then
  for f in "$TEMP/m23/sf" "$w/old"; do adb push "$(cygpath -m "$f")" /tmp/ >/dev/null; done
  adb shell 'chmod 755 /tmp/sf; for i in 0 28 56 84; do /tmp/sf /dev/block/by-name/userdata /tmp/old $i $((i+28)) > /tmp/sf$i.txt & done; wait; cat /tmp/sf0.txt /tmp/sf28.txt /tmp/sf56.txt /tmp/sf84.txt' | t > "$w/found.txt"
  [ "$(grep -c KONIEC "$w/found.txt")" = 4 ] || die "przeszukiwanie przerwane"
  grep -E '^[0-9]+$' "$w/found.txt" | sed 's/^0*//' > "$w/lista" || die "nie ma tej biblioteki na dysku"
  echo "ZNALEZIONO $(wc -l < "$w/lista")"; cat "$w/lista"; exit 0
fi
[ "$1" = write ] || die "find albo write"
n=$(wc -l < "$w/lista"); [ "$n" -ge 1 ] && [ "$n" -le 6 ] || die "liczba miejsc $n"
adb shell 'umount /sdcard 2>/dev/null; umount /data/media 2>/dev/null; umount /data 2>/dev/null; true'
[ "$(adb shell "mount | grep -cE 'sda34| /data '" | t)" = 0 ] || die "userdata zamontowane"
for o in $(cat "$w/lista"); do [ $((o % 4096)) = 0 ] || die "polozenie $o"; h=$(at $((o / 4096))); [ "$h" = "$(s old)" ] || [ "$h" = "$(s new)" ] || die "strona $o jest inna"; done
adb push "$(cygpath -m "$w/new")" /tmp/new >/dev/null; [ "$(adb shell sha256sum /tmp/new | t | cut -d' ' -f1)" = "$(s new)" ] || die "kopia"
for o in $(cat "$w/lista"); do adb shell "dd if=/tmp/new of=$U bs=4096 seek=$((o / 4096)) count=1 conv=notrunc 2>/dev/null"; done
adb shell 'sync; echo 3 > /proc/sys/vm/drop_caches'
for o in $(cat "$w/lista"); do [ "$(at $((o / 4096)))" = "$(s new)" ] || die "odczyt po zapisie $o"; done; echo D3D_WYLACZONE_OK "$n"
