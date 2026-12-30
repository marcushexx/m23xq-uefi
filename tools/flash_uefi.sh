#!/bin/bash
# Write a UEFI image to the M23's boot partition (nothing else), verify it, and reboot. Phone must be in TWRP.
# usage: tools/flash_uefi.sh uefi-m23xq-vN.img [--no-reboot]
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e
trap 'echo "PRZERWANO w linii $LINENO"' ERR
F=$1; B=/dev/block/by-name/boot; sum(){ cut -d' ' -f1 | tr -d '\r'; }
[ "$(head -c 8 "$F")" = 'ANDROID!' ]; N=$(stat -c %s "$F"); [ "$N" -lt 100663296 ]
[ "$(adb get-state | tr -d '\r')" = recovery ]; [ "$(adb shell getprop ro.product.device | tr -d '\r')" = m23xq ]
[ "$(sha256sum backup/boot.img | sum)" = 7115bc77e1646b2fba9473717db48b48f6cb3e52c344197e22c5c17057acc957 ]
[ "$(sha256sum backup/recovery.img | sum)" = "$(adb shell 'sha256sum /dev/block/by-name/recovery' | sum)" ]
echo "kopia boot i recovery OK"
IMG=$(sha256sum "$F" | sum); adb push "$F" /tmp/uefi.img; [ "$(adb shell 'sha256sum /tmp/uefi.img' | sum)" = "$IMG" ]
adb shell "dd if=/tmp/uefi.img of=$B bs=1048576 2>/dev/null && sync && echo 3 > /proc/sys/vm/drop_caches"
[ "$(adb shell "head -c $N $B | sha256sum" | sum)" = "$IMG" ]; echo "ZAPIS_OK $IMG"
[ "$2" = --no-reboot ] || { timeout 20 adb shell twrp reboot system || true; echo RESTART; }
