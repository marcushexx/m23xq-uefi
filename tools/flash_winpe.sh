#!/bin/bash
# ERASES userdata: writes the Windows PE FAT32 image there (nothing else) and verifies it. Phone must be in TWRP.
# usage: flash_winpe.sh <winpe-m23.img> --erase-userdata      Then run flash_cache.sh to install the matching kernel.
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e
IMG=$1; U=/dev/block/by-name/userdata; UB=116230434816
sum(){ cut -d' ' -f1 | tr -d '\r'; }
die(){ echo "STOP: $1"; exit 1; }
[ "$2" = --erase-userdata ] || die "brak --erase-userdata"
[ "$(adb get-state | tr -d '\r')" = recovery ] || die "telefon nie jest w TWRP"
[ "$(adb shell getprop ro.product.device | tr -d '\r')" = m23xq ] || die "to nie jest m23xq"
[ "$(adb shell readlink -f $U | tr -d '\r')" = /dev/block/sda34 ] || die "userdata nie jest sda34"
[ "$(adb shell blockdev --getsize64 $U | tr -d '\r')" = $UB ] || die "zly rozmiar userdata"
N=$(stat -c %s "$IMG"); [ $((N % 1048576)) = 0 ] && [ $N -lt $UB ] || die "zly rozmiar obrazu"
[ "$(od -An -c -j82 -N5 "$IMG" | tr -d " ")" = FAT32 ] || die "obraz nie jest FAT32"
W=$(sha256sum "$IMG" | sum)
adb shell 'sync; umount /sdcard 2>/dev/null; umount /data/media 2>/dev/null; umount /data 2>/dev/null; true'
[ "$(adb shell "mount | grep -cE ' /(data|sdcard)[ /]'" | tr -d '\r')" = 0 ] || die "/data nadal zamontowane"
adb exec-in "dd of=$U bs=1048576 2>/dev/null; sync" < "$IMG"
adb shell "sync; echo 3 > /proc/sys/vm/drop_caches"
G=$(adb shell "dd if=$U bs=1048576 count=$((N / 1048576)) 2>/dev/null | sha256sum" | sum)
[ "$G" = "$W" ] || die "suma po zapisie sie nie zgadza ($G)"
echo "ZAPIS_USERDATA_OK $W"
