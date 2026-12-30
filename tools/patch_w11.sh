#!/bin/bash
# Writes only the changed 1 MiB blocks of ~/w11img/w11.ntfs to userdata. Phone in TWRP. Nothing else is written.
# Every block on the phone must first match the known old (telefon.txt) or new (po.txt) state. usage: patch_w11.sh [check]
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e -o pipefail
U=/dev/block/by-name/userdata; w=$TEMP/m23/w11patch; mkdir -p "$w"; WW=$(cygpath -m "$w" | sed -E 's#^([A-Za-z]):#/mnt/\L\1#')
die(){ echo "STOP: $1"; exit 1; }; t(){ tr -d '\r'; }; b2(){ python -I -c "import hashlib,sys;d=open(sys.argv[1],'rb').read();assert len(d)==1<<20;print(hashlib.blake2b(d,digest_size=16).hexdigest())" "$(cygpath -m "$1")" | t; }
cat > "$w/blocks.sh" <<'E2'
set -e; o=$1; cd ~/w11img; cp telefon.txt po.txt "$o/"; diff telefon.txt po.txt > /tmp/w11.diff || true
grep '^>' /tmp/w11.diff | cut -d' ' -f2 > "$o/lista"; [ "$(grep -c '^<' /tmp/w11.diff)" = "$(wc -l < "$o/lista")" ]
for i in $(cat "$o/lista"); do dd if=w11.ntfs of="$o/n$i" bs=1M skip=$i count=1 status=none; done
E2
wsl.exe -d Ubuntu -- bash "$WW/blocks.sh" "$WW" 2>/dev/null || die "przygotowanie fragmentow"
L=$(t < "$w/lista"); [ -n "$L" ] && [ "$(echo "$L" | wc -l)" -le 64 ] || die "zla liczba zmian"; h(){ grep "^$2 " "$w/$1.txt" | cut -d' ' -f2 | t; }
for i in $L; do [ "$(b2 "$w/n$i")" = "$(h po $i)" ] || die "fragment $i na PC"; done; echo "do zapisania MiB:" $L
[ "$1" = check ] && { echo SPRAWDZONE_NA_PC; exit 0; }
[ "$(adb get-state | t)" = recovery ] || die "telefon nie jest w TWRP"
[ "$(adb shell getprop ro.product.device | t)" = m23xq ] || die "to nie jest m23xq"
[ "$(adb shell readlink -f $U | t)" = /dev/block/sda34 ] || die "userdata nie jest sda34"
[ "$(adb shell blockdev --getsize64 $U | t)" = 116230434816 ] || die "zly rozmiar userdata"
adb shell 'umount /sdcard 2>/dev/null; umount /data/media 2>/dev/null; umount /data 2>/dev/null; true'   # TWRP mounts the Windows partition by itself
[ "$(adb shell "mount | grep -cE 'sda34| /data '" | t)" = 0 ] || die "userdata zamontowane"
for i in $L; do adb exec-out "dd if=$U bs=1048576 skip=$i count=1 2>/dev/null" > "$w/o$i"; H=$(b2 "$w/o$i"); [ "$H" = "$(h telefon $i)" ] || [ "$H" = "$(h po $i)" ] || die "fragment $i na telefonie jest inny niz oczekiwany"; done; echo "stan telefonu znany"
for i in $L; do adb push "$w/n$i" /tmp/n$i | tail -1; adb shell "dd if=/tmp/n$i of=$U bs=1048576 seek=$i conv=notrunc 2>/dev/null; rm /tmp/n$i"; done; adb shell 'sync; echo 3 > /proc/sys/vm/drop_caches'
for i in $L; do adb exec-out "dd if=$U bs=1048576 skip=$i count=1 2>/dev/null" > "$w/v$i"; [ "$(b2 "$w/v$i")" = "$(h po $i)" ] || die "fragment $i po zapisie"; done; echo POPRAWKA_WINDOWS_OK
