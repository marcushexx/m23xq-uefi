#!/bin/bash
# Changes the M23's sda partition table for Windows (see patch_gpt.py), or restores the backup. Writes only the first 24 KiB and the last 20 KiB of sda,
# i.e. the table itself; both must lie outside every partition. Phone in TWRP.
# usage: flash_gpt.sh windows | restore
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e; D=/dev/block/sda; B=backup/gpt; W=$TEMP/m23/gpt; mkdir -p "$W"
die(){ echo "STOP: $1"; exit 1; }; t(){ tr -d '\r'; }; M=1048576; SZ=127515230208
[ "$(adb get-state | t)" = recovery ] && [ "$(adb shell getprop ro.product.device | t)" = m23xq ] || die "to nie M23 w TWRP"
[ "$(adb shell blockdev --getsize64 $D | t)" = $SZ ] || die "zly rozmiar sda"
rd(){ adb exec-out "dd if=$D bs=4096 count=256 2>/dev/null" > "$W/$1-s.bin"; adb exec-out "dd if=$D bs=4096 skip=$((SZ / 4096 - 256)) count=256 2>/dev/null" > "$W/$1-e.bin"; [ "$(stat -c %s "$W/$1-s.bin")$(stat -c %s "$W/$1-e.bin")" = $M$M ] || die odczyt; }
w=$(cygpath -m "$W"); python -I tools/patch_gpt.py $B/sda-start.bin $B/sda-end.bin "$w/win-s.bin" "$w/win-e.bin"
rd now
g(){ python -I - "$1" "$2" "$3" "$4" <<'E'
import sys; a,b,c,d=(open(p,'rb').read() for p in sys.argv[1:]); sys.exit(0 if a[:24576]==c[:24576] and b[-20480:]==d[-20480:] else 1)
E
}
if [ "$1" = windows ]; then NS=$w/win-s.bin; NE=$w/win-e.bin; else [ "$1" = restore ] || die uzycie; NS=$B/sda-start.bin; NE=$B/sda-end.bin; fi
g "$w/now-s.bin" "$w/now-e.bin" $NS $NE && { echo "tablica juz jest taka"; exit 0; }
V=$B/win-v1        # first Windows version (29.12.2026): without the disk identifier; win-v2: with it, but with the duplicate partition identifiers; win-v3: before cache became the EFI system partition
g "$w/now-s.bin" "$w/now-e.bin" $B/sda-start.bin $B/sda-end.bin || g "$w/now-s.bin" "$w/now-e.bin" $V-start.bin $V-end.bin || g "$w/now-s.bin" "$w/now-e.bin" $B/win-v2-start.bin $B/win-v2-end.bin || g "$w/now-s.bin" "$w/now-e.bin" $B/win-v3-start.bin $B/win-v3-end.bin || g "$w/now-s.bin" "$w/now-e.bin" "$w/win-s.bin" "$w/win-e.bin" || die "tablica na telefonie jest inna niz oczekiwana, nic nie zapisano"
head -c 24576 $NS > "$W/ws.bin"; tail -c 20480 $NE > "$W/we.bin"; adb push "$W/ws.bin" /tmp/ws.bin | tail -1; adb push "$W/we.bin" /tmp/we.bin | tail -1
[ "$(adb shell 'cat /tmp/ws.bin /tmp/we.bin | sha256sum' | cut -d' ' -f1)" = "$(cat "$W/ws.bin" "$W/we.bin" | sha256sum | cut -d' ' -f1)" ] || die przesylanie
adb shell "dd if=/tmp/we.bin of=$D bs=4096 seek=$((SZ / 4096 - 5)) conv=notrunc 2>/dev/null; sync; dd if=/tmp/ws.bin of=$D bs=4096 conv=notrunc 2>/dev/null; sync; echo 3 > /proc/sys/vm/drop_caches"
rd after; g "$w/after-s.bin" "$w/after-e.bin" $NS $NE || die "odczyt po zapisie sie nie zgadza - NIE RESTARTOWAC"
echo "TABLICA_OK $1"
