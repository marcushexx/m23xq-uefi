#!/bin/bash
# M23 in TWRP + cable. Takes a630_sqe.fw from the phone's own vendor partition (read only), then copies all GPU tests to \m23 on cache.
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e
if [ ! -s firmware/a630_sqe.fw ]; then
  V="$TEMP/m23work/vendor"; mkdir -p "$V"; W=$(cygpath -m "$V" | sed -E 's#^([A-Za-z]):#/mnt/\L\1#')
  adb exec-out 'cat /dev/block/mapper/vendor' > "$V/vendor.img"
  [ "$(stat -c %s "$V/vendor.img")" = "$(adb shell blockdev --getsize64 /dev/block/mapper/vendor | tr -d '\r')" ] || { echo "STOP: niepelna kopia vendor"; exit 1; }
  wsl.exe -d Ubuntu -- bash -c "cd '$W' && dump.erofs --cat --path=/firmware/a630_sqe.fw vendor.img > a630_sqe.fw; dump.erofs --ls --path=/firmware vendor.img | grep -E 'a6[0-9]+_|_zap'" </dev/null 2>&1 | tr -d '\0'
  S=$(stat -c %s "$V/a630_sqe.fw"); [ "$S" -ge 4096 ] && [ "$S" -le 81920 ] && [ $((S%4)) = 0 ] || { echo "STOP: zly rozmiar SQE $S"; exit 1; }
  cp "$V/a630_sqe.fw" firmware/; rm -f "$V/vendor.img" "$V/a630_sqe.fw"
fi
od -An -tx4 -N16 firmware/a630_sqe.fw; ls -l firmware/a630_sqe.fw
bash tools/push_gpu.sh
