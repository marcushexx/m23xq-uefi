#!/bin/bash
# Write the 200 MiB FAT test image to the M23's cache partition (nothing else), verify it, and reboot. Phone must be in TWRP.
# usage: flash_cache.sh <fat image>      Undo: flash_cache.sh backup/cache.img
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e
IMG=$1; C=/dev/block/by-name/cache; SIZE=209715200
sum(){ cut -d' ' -f1 | tr -d '\r'; }
die(){ echo "STOP: $1"; exit 1; }
[ "$(adb get-state | tr -d '\r')" = recovery ] || die "telefon nie jest w TWRP"
[ "$(adb shell getprop ro.product.device | tr -d '\r')" = m23xq ] || die "to nie jest m23xq"
[ "$(stat -c %s "$IMG")" = $SIZE ] || die "zly rozmiar obrazu"
[ "$(adb shell blockdev --getsize64 $C | tr -d '\r')" = $SIZE ] || die "zly rozmiar partycji cache"
[ "$(sha256sum backup/cache.img | sum)" = "$(awk '$2=="cache.img"{print $1}' backup/sha256.txt)" ] || die "kopia cache jest uszkodzona"
W=$(sha256sum "$IMG" | sum)
adb push "$IMG" /tmp/cache-new.img | tail -1
[ "$(adb shell sha256sum /tmp/cache-new.img | sum)" = "$W" ] || die "blad przesylania"
adb shell "umount /cache 2>/dev/null; true"
[ "$(adb shell "mount | grep -c ' /cache '" | tr -d '\r')" = 0 ] || die "cache nadal zamontowane"
adb shell "dd if=/tmp/cache-new.img of=$C bs=1048576 2>/dev/null && sync && echo 3 > /proc/sys/vm/drop_caches; rm -f /tmp/cache-new.img"
[ "$(adb shell sha256sum $C | sum)" = "$W" ] || die "suma po zapisie sie nie zgadza"
echo "ZAPIS_CACHE_OK $W"
[ -z "$NOREBOOT" ] || exit 0
for t in 1 2 3 4; do
  timeout 20 adb shell twrp reboot system >/dev/null 2>&1 || true
  for i in 1 2 3 4 5; do sleep 2; [ "$(timeout 4 adb get-state 2>/dev/null | tr -d '\r')" = recovery ] || { echo "RESTART (proba $t)"; exit 0; }; done
done
die "TWRP nie wykonalo restartu"
