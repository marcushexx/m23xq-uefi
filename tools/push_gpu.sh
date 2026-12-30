#!/bin/bash
# Phone in TWRP: copies the GPU probe and the TWRP shortcut to \m23 on the FAT boot partition (cache). Does not touch boot or Windows.
set -e; export MSYS_NO_PATHCONV=1 ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices}; cd "$(dirname "$0")/.."
[ "$(adb get-state | tr -d '\r')" = recovery ] || { echo "STOP: telefon nie jest w TWRP"; exit 1; }
adb shell 'getprop ro.product.device; getprop ro.boot.bootloader' | tr -d '\r' | grep -qiE 'm23|M236' || { echo "STOP: to nie M23"; exit 1; }
C=$(adb shell readlink -f /dev/block/by-name/cache | tr -d '\r'); [ -n "$C" ] || exit 1
adb shell "umount /cache 2>/dev/null; mkdir -p /tmp/c; mount -t vfat $C /tmp/c && ls /tmp/c && [ -f /tmp/c/EFI/Microsoft/Boot/BCD ]" || { echo "STOP: cache nie jest partycja startowa Windows"; exit 1; }
trap 'adb shell "sync; umount /tmp/c" || true' EXIT
adb shell 'mkdir -p /tmp/c/m23; df -k /tmp/c | tail -1'
[ -f port/m23d3d/pakiet/m23d3d.dll ] && F=$(adb shell "df -k /tmp/c | tail -1" | awk '{print $4}') && { [ "$F" -gt 20000 ] || { echo "STOP: za malo miejsca na cache ($F KB)"; exit 1; }; }
for f in port/m23gpu/pakiet/* port/m23twrp/pakiet/* port/m23gpu2/pakiet/* port/m23gpu3/pakiet/* port/m23gpu4/pakiet/* port/m23gpu5/pakiet/* port/m23gpu7/pakiet/* port/m23wddm/pakiet/* port/m23cpu/pakiet/* port/m23bl/pakiet/* port/m23d3d/pakiet/* firmware/a619_gmu.bin firmware/a630_sqe.fw firmware/a615_zap.mdt firmware/a615_zap.b02; do
	b=$(basename "$f"); adb push "$(cygpath -m "$PWD/$f")" "/tmp/c/m23/$b" >/dev/null
done
adb shell 'sync; umount /tmp/c'; adb shell "mount -t vfat -o ro $C /tmp/c"
for f in port/m23gpu/pakiet/* port/m23twrp/pakiet/* port/m23gpu2/pakiet/* port/m23gpu3/pakiet/* port/m23gpu4/pakiet/* port/m23gpu5/pakiet/* port/m23gpu7/pakiet/* port/m23wddm/pakiet/* port/m23cpu/pakiet/* port/m23bl/pakiet/* port/m23d3d/pakiet/* firmware/a619_gmu.bin firmware/a630_sqe.fw firmware/a615_zap.mdt firmware/a615_zap.b02; do
	b=$(basename "$f"); [ "$(adb shell sha256sum "/tmp/c/m23/$b" | cut -d' ' -f1)" = "$(sha256sum "$f" | cut -d' ' -f1)" ] || { echo "STOP: $b rozni sie"; exit 1; }
done
adb shell 'umount /tmp/c'; trap - EXIT; echo PAKIET_OK
