#!/bin/bash
# ERASES userdata: streams the used blocks of the Windows 11 NTFS image there and verifies them. Phone in TWRP. Nothing else is written.
# usage: flash_w11.sh --erase-userdata [verify]
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e -o pipefail
U=/dev/block/by-name/userdata; UB=116230434816
die(){ echo "STOP: $1"; exit 1; }; t(){ tr -d '\r'; }
[ "$1" = --erase-userdata ] || die "brak --erase-userdata"
[ "$(adb get-state | t)" = recovery ] || die "telefon nie jest w TWRP"
[ "$(adb shell getprop ro.product.device | t)" = m23xq ] || die "to nie jest m23xq"
[ "$(adb shell readlink -f $U | t)" = /dev/block/sda34 ] || die "userdata nie jest sda34"
[ "$(adb shell blockdev --getsize64 $U | t)" = $UB ] || die "zly rozmiar userdata"
P=$(pwd -W | sed -E 's#^([A-Za-z]):#/mnt/\L\1#'); X=${TEMP}/m23/w11ext.txt
W(){ wsl.exe -d Ubuntu -- bash -c "$1" 2>/dev/null; }
W "python3 '$P/tools/sparse_send.py' ~/w11img/w11.ntfs list | grep -v TAIL" > "$X"; echo "zakresy: $(wc -l < "$X")"; [ -s "$X" ] || die "pusta lista"
adb push "$X" /tmp/ext.txt | tail -1; adb push "$TEMP/m23/busybox-arm64" /tmp/busybox | tail -1; adb shell chmod 755 /tmp/busybox; adb shell "/tmp/busybox dd --help 2>&1" | grep -q fullblock || die "busybox"
S="python3 '$P/tools/sparse_send.py' ~/w11img/w11.ntfs stream"
adb shell 'umount /sdcard 2>/dev/null; umount /data/media 2>/dev/null; umount /data 2>/dev/null; true'
[ "$(adb shell "mount | grep -cE ' /(data|sdcard)[ /]'" | t)" = 0 ] || die "/data nadal zamontowane"
cat > "$TEMP/m23/w11w.sh" <<'E2'
#!/sbin/sh
# argument 1: write (data on stdin) | sum
U=/dev/block/by-name/userdata; B=1048576; T=110845                       # whole MiB in the partition; the rest is the tail
if [ "$1" = write ]; then
  rm -f /tmp/w.log; exec 3< /tmp/ext.txt
  while read a n <&3; do /tmp/busybox dd of=$U bs=$B seek=$a count=$n iflag=fullblock conv=notrunc 2>/dev/null || echo "ZLE $a" >> /tmp/w.log; done
  /tmp/busybox dd of=$U bs=4096 seek=$((T * 256)) count=251 iflag=fullblock conv=notrunc 2>/dev/null || echo ZLE_TAIL >> /tmp/w.log
  sync; echo KONIEC >> /tmp/w.log
else
  exec 3< /tmp/ext.txt
  { while read a n <&3; do dd if=$U bs=$B skip=$a count=$n 2>/dev/null; done; dd if=$U bs=4096 skip=$((T * 256)) count=251 2>/dev/null; } | sha256sum > /tmp/sum.txt; echo KONIEC >> /tmp/sum.txt
fi
E2
[ $((110845 * 1048576 + 251 * 4096)) = $UB ] || die "rozmiar koncowki"
adb push "$TEMP/m23/w11w.sh" /tmp/w11w.sh | tail -1; adb shell chmod 755 /tmp/w11w.sh
W "$S | sha256sum" | cut -d' ' -f1 | t > "$TEMP/m23/w11.sum" & H=$!
if [ "$2" != verify ]; then
  echo "start zapisu $(date +%T)"; W "$S" | adb exec-in "/tmp/w11w.sh write"
  while ! adb shell cat /tmp/w.log 2>/dev/null | grep -q KONIEC; do sleep 2; done
  [ "$(adb shell cat /tmp/w.log | t)" = KONIEC ] || die "blad zapisu"
  echo "zapisane $(date +%T)"
fi
wait $H; adb shell 'echo 3 > /proc/sys/vm/drop_caches; rm -f /tmp/sum.txt; (nohup /tmp/w11w.sh sum >/dev/null 2>&1 &)'
while ! adb shell cat /tmp/sum.txt 2>/dev/null | grep -q KONIEC; do sleep 3; done
G=$(adb shell head -1 /tmp/sum.txt | cut -d' ' -f1 | t); echo "obraz $(cat "$TEMP/m23/w11.sum") telefon $G $(date +%T)"
[ -n "$G" ] && [ "$G" = "$(cat "$TEMP/m23/w11.sum")" ] && echo ZAPIS_WINDOWS_OK || die "suma sie nie zgadza"
