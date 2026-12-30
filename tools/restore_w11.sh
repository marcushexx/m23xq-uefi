#!/bin/bash
# Puts the clean Windows 11 image back on userdata, writing only the MiB blocks that differ, then verifies the whole image. Phone in TWRP.
# Everything Windows has changed there since the last write is lost. Nothing else is written. usage: restore_w11.sh --reset-userdata | pc
export ANDROID_SERIAL=${M23_SERIAL:?set M23_SERIAL to the serial from adb devices} MSYS_NO_PATHCONV=1; set -e -o pipefail
U=/dev/block/by-name/userdata; w=$TEMP/m23/w11res; mkdir -p "$w"; WW=$(cygpath -m "$w" | sed -E 's#^([A-Za-z]):#/mnt/\L\1#')
die(){ echo "STOP: $1"; exit 1; }; t(){ tr -d '\r'; }; P=$(pwd -W | sed -E 's#^([A-Za-z]):#/mnt/\L\1#')
cat > "$w/pc.py" <<'E'
import sys,hashlib,os
from concurrent.futures import ThreadPoolExecutor
m=sys.argv[1]; f=os.path.expanduser('~/w11img/w11.ntfs'); M=1<<20; T=110845; fd=os.open(f,os.O_RDONLY)
if m=='sum':
    L=[a+i for a,n in (map(int,l.split()) for l in open(sys.argv[2]) if l.strip()) for i in range(n)]
    with ThreadPoolExecutor(6) as p: H=list(p.map(lambda i:hashlib.sha256(os.pread(fd,M,i*M)).hexdigest(),L))
    open(sys.argv[3],'w',newline='\n').write(''.join(f'{i} {h}\n' for i,h in zip(L,H)))
else:
    for l in open(sys.argv[2]):
        a,n=map(int,l.split())
        for i in range(n): sys.stdout.buffer.write(os.pread(fd,M,(a+i)*M))
    sys.stdout.buffer.write(os.pread(fd,251*4096,T*M))
E
wsl.exe -d Ubuntu -- bash -c "python3 '$P/tools/sparse_send.py' ~/w11img/w11.ntfs list 2>/dev/null | grep -v TAIL" 2>/dev/null > "$w/ext.txt"; [ -s "$w/ext.txt" ] || die "pusta lista"
wsl.exe -d Ubuntu -- python3 "$WW/pc.py" sum "$WW/ext.txt" "$WW/pc.txt" 2>/dev/null; echo "fragmenty obrazu: $(wc -l < "$w/pc.txt")"
[ "$1" = pc ] && exit 0
[ "$1" = --reset-userdata ] || die "brak --reset-userdata"
[ "$(adb get-state | t)" = recovery ] && [ "$(adb shell getprop ro.product.device | t)" = m23xq ] || die "to nie M23 w TWRP"
[ "$(adb shell readlink -f $U | t)" = /dev/block/sda34 ] && [ "$(adb shell blockdev --getsize64 $U | t)" = 116230434816 ] || die "zla partycja userdata"
adb shell 'umount /sdcard 2>/dev/null; umount /data/media 2>/dev/null; umount /data 2>/dev/null; true'
[ "$(adb shell "mount | grep -cE 'sda34| /data '" | t)" = 0 ] || die "userdata zamontowane"
cat > "$w/ph.sh" <<'E'
#!/sbin/sh
# sha256 of every listed MiB, four readers at once
part(){ while read i h; do [ $((i % 4)) = $1 ] || continue; s=$(dd if=/dev/block/by-name/userdata bs=1048576 skip=$i count=1 2>/dev/null | sha256sum); [ "${s%% *}" = "$h" ] || echo $i; done < /tmp/pc.txt > /tmp/d$1; echo ok > /tmp/k$1; }
rm -f /tmp/k? /tmp/d?; for p in 0 1 2 3; do part $p & done; wait; sort -n /tmp/d? > /tmp/diff.txt; echo KONIEC > /tmp/diff.ok
E
adb push "$w/pc.txt" /tmp/pc.txt | tail -1; adb push "$w/ph.sh" /tmp/ph.sh | tail -1; adb shell 'chmod 755 /tmp/ph.sh; rm -f /tmp/diff.ok; (nohup /tmp/ph.sh >/dev/null 2>&1 &)'
while ! adb shell cat /tmp/diff.ok 2>/dev/null | grep -q KONIEC; do sleep 3; done
[ "$(adb shell 'ls /tmp/k? | wc -l' | t)" = 4 ] || die "porownanie"; adb shell cat /tmp/diff.txt | t | sed 's/$/ 1/' > "$w/wr.txt"; echo "rozne fragmenty: $(wc -l < "$w/wr.txt") $(date +%T)"
adb push "$TEMP/m23/busybox-arm64" /tmp/busybox | tail -1; adb push "$TEMP/m23/w11w.sh" /tmp/w11w.sh | tail -1; adb push "$w/wr.txt" /tmp/ext.txt | tail -1; adb shell 'chmod 755 /tmp/busybox /tmp/w11w.sh; rm -f /tmp/w.log'
wsl.exe -d Ubuntu -- python3 "$WW/pc.py" stream "$WW/wr.txt" 2>/dev/null | adb exec-in "/tmp/w11w.sh write"
while ! adb shell cat /tmp/w.log 2>/dev/null | grep -q KONIEC; do sleep 2; done; [ "$(adb shell cat /tmp/w.log | t)" = KONIEC ] || die "blad zapisu"; echo "zapisane $(date +%T)"
bash tools/flash_w11.sh --erase-userdata verify
