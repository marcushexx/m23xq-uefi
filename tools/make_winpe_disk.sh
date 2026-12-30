#!/bin/bash
# Lock all disks (SanPolicy 3) and put boot/startnet.cmd (disk report) into a copy of a working Windows PE image. Runs in WSL, no root.
# usage: make_winpe_disk.sh <winpe image> <startnet.cmd> <out.img>
set -e; T=~/m23-tools; W=$(mktemp -d); trap 'rm -rf $W' EXIT
export PATH=$T/wim/root/usr/bin:$T/root/usr/bin:$T/root/usr/sbin:$T/root/sbin:$PATH MTOOLS_SKIP_CHECK=1
export LD_LIBRARY_PATH=$T/wim/root/usr/lib/x86_64-linux-gnu:$T/root/usr/lib/x86_64-linux-gnu
cp "$1" $W/w.img; mcopy -n -i $W/w.img ::/sources/boot.wim $W/b.wim; wimlib-imagex info $W/b.wim | grep -E 'Image Count|Boot Index'
sed 's/\r$//; s/$/\r/' "$2" > $W/startnet.cmd
echo "add $W/startnet.cmd /Windows/System32/startnet.cmd" | wimlib-imagex update $W/b.wim 1 | tail -1
H=/Windows/System32/config/SYSTEM; wimlib-imagex extract $W/b.wim 1 $H --to-stdout > $W/old; python3 "$(dirname "$0")/set_sanpolicy.py" $W/old $W/SYSTEM
cmp -l $W/old $W/SYSTEM | wc -l; echo "add $W/SYSTEM $H" | wimlib-imagex update $W/b.wim 1 | tail -1
wimlib-imagex extract $W/b.wim 1 $H --to-stdout | cmp - $W/SYSTEM && echo SANPOLICY_OK
wimlib-imagex verify $W/b.wim | tail -1; wimlib-imagex info $W/b.wim | grep -E 'Image Count|Boot Index'
wimlib-imagex extract $W/b.wim 1 /Windows/System32/startnet.cmd --to-stdout | cmp - $W/startnet.cmd && echo STARTNET_OK
wimlib-imagex dir $W/b.wim 1 | grep -ciE '/System32/(pnputil|ping|wpeinit)\.exe$'
mdel -i $W/w.img ::/sources/boot.wim; mcopy -i $W/w.img $W/b.wim ::/sources/boot.wim; mcopy -n -i $W/w.img ::/sources/boot.wim - | cmp - $W/b.wim && echo WIM_OK
fsck.vfat -n $W/w.img | tail -1; cp $W/w.img "$3"; echo OBRAZ_OK
