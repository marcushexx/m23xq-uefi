#!/bin/bash
# M23 in TWRP + cable. Reads the phone's own GPU security file (a615_zap.*) from the apnhlos partition into firmware/. Writes nothing to the phone.
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e
V="$TEMP/m23work/apnhlos"; mkdir -p "$V"; W=$(cygpath -m "$V" | sed -E 's#^([A-Za-z]):#/mnt/\L\1#')
D=/dev/block/by-name/apnhlos; N=$(adb shell "blockdev --getsize64 $D" | tr -d '\r'); echo "apnhlos $N"
[ "$N" -gt 1000000 ] && [ "$N" -lt 400000000 ]
adb exec-out "cat $D" > "$V/a.img"; [ "$(stat -c %s "$V/a.img")" = "$N" ] || { echo "STOP: niepelna kopia"; exit 1; }
[ "$(adb shell "sha256sum $D" | cut -d' ' -f1)" = "$(sha256sum < "$V/a.img" | cut -d' ' -f1)" ] || { echo "STOP: suma"; exit 1; }
wsl.exe -d Ubuntu -- bash -c "cd '$W' && mkdir -p x && 7z e -y -ox a.img -r 'a615_zap.*' 'A615_ZAP.*' >/dev/null; ls -l x; 7z l a.img | grep -i zap" </dev/null 2>&1 | tr -d '\0'
ls "$V"/x/*.[mM][dD][tT] >/dev/null || { echo "STOP: brak a615_zap"; exit 1; }
for f in "$V"/x/*; do cp "$f" "firmware/$(basename "$f" | tr A-Z a-z)"; done
rm -f "$V/a.img"; ls -l firmware; echo ZAP_OK
