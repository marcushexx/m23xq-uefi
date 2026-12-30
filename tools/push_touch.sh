#!/bin/bash
# Phone in TWRP: copies port/m23touch/pakiet to \m23 on the FAT boot partition (cache), then writes UEFI v33 to boot. Nothing else.
set -e; export MSYS_NO_PATHCONV=1 ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices}; cd "$(dirname "$0")/.."
[ "$(adb get-state | tr -d '\r')" = recovery ] || { echo "STOP: telefon nie jest w TWRP"; exit 1; }
adb shell 'getprop ro.product.device; getprop ro.boot.bootloader' | tr -d '\r' | grep -qiE 'm23|M236' || { echo "STOP: to nie M23"; exit 1; }
C=$(adb shell readlink -f /dev/block/by-name/cache | tr -d '\r'); [ -n "$C" ] || exit 1
adb shell "umount /cache 2>/dev/null; mkdir -p /tmp/c; mount -t vfat $C /tmp/c && ls /tmp/c && [ -f /tmp/c/EFI/Microsoft/Boot/BCD ]" || { echo "STOP: cache nie jest partycja startowa Windows"; exit 1; }
trap 'adb shell "sync; umount /tmp/c" || true' EXIT
adb shell 'mkdir -p /tmp/c/m23; df -k /tmp/c | tail -1'
for f in port/m23touch/pakiet/*; do
	b=$(basename "$f"); adb push "$(cygpath -m "$PWD/$f")" "/tmp/c/m23/$b" >/dev/null
done
adb shell 'sync; umount /tmp/c'; adb shell "mount -t vfat -o ro $C /tmp/c"
for f in port/m23touch/pakiet/*; do
	b=$(basename "$f"); [ "$(adb shell sha256sum "/tmp/c/m23/$b" | cut -d' ' -f1)" = "$(sha256sum "$f" | cut -d' ' -f1)" ] || { echo "STOP: $b rozni sie"; exit 1; }
done
adb shell 'umount /tmp/c'; trap - EXIT; echo PAKIET_OK
bash tools/flash_uefi.sh uefi-m23xq-v37.img --no-reboot && echo DOTYK_WGRANY
