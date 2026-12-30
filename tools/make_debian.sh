#!/bin/bash
# Build the Debian root image for the M23 in an emulator that runs the phone's own kernel. No root needed. Runs in WSL.
# usage: make_debian.sh <session dir> build|test
S=$1; D=~/deb13; I=~/k74/linux-7.4/arch/arm64/boot/Image; IMG=$D/debian-m23.img
. $D/env.sh
Q(){ timeout 1500 qemu-system-aarch64 -M virt,gic-version=3 -cpu cortex-a76 -accel tcg,thread=multi -smp 8 -m 2500 -nographic -nic none -no-reboot -kernel $I "$@"; }
drv(){ echo "-drive if=none,id=$1,file=$2,format=raw$3 -device virtio-blk-device,drive=$1,serial=$1,logical_block_size=${4:-512},physical_block_size=${4:-512}"; }
if [ "$2" = build ]; then
  set -e
  W=$(mktemp -d); mkdir -p $W/i/{bin,dev,proc,sys} $W/o/root $W/o/usr/lib
  cp ~/k74/debs/x-bb.deb/usr/bin/busybox $W/i/bin/; tr -d '\r' < $S/debian/vm-init > $W/i/init; chmod 755 $W/i/init $W/i/bin/busybox
  (cd $W/i; find . | cpio -o -H newc -R 0:0 --quiet | gzip -1) > $W/initrd.gz
  cp -r $S/debian/overlay/. $W/o/; cp $S/debian/configure.sh $W/o/root/; find $W/o -type f -exec sed -i 's/\r$//' {} +
  cp -r ~/k74/mod/lib/modules $W/o/usr/lib/; rm -f $W/o/usr/lib/modules/*/build
  find $W/o -type d -exec chmod 755 {} +; find $W/o -type f -exec chmod 644 {} +; chmod 755 $W/o/usr/local/sbin/*
  (cd $W/o; tar --numeric-owner --owner=0 --group=0 -cf $W/overlay.tar $(ls -A))
  rm -f $IMG; truncate -s 3G $IMG; mke2fs -q -t ext4 -b 4096 -L M23ROOT -E lazy_itable_init=0,resize=33554432 $IMG
  Q $(drv root $IMG "" 4096) $(drv stage1 $D/stage1.tar ,readonly=on) $(drv overlay $W/overlay.tar ,readonly=on) -initrd $W/initrd.gz -append "rdinit=/init console=ttyAMA0 loglevel=4 panic=5" < /dev/null > $D/vm.log 2>&1 || true
  rm -rf $W; tr -d '\r' < $D/vm.log | grep -aE '^VM |rror|warning:' | tail -25; tail -4 $D/vm.log
else
  cp --sparse=always $IMG $D/test.img; truncate -s 6G $D/test.img
  Q $(drv root $D/test.img "" 4096) -append "root=/dev/vda rw console=ttyAMA0 loglevel=4 panic=5 m23.selftest" < /dev/null > $D/test.log 2>&1
  tr -d '\r' < $D/test.log | grep -aE '^ST |^(root|m23) |panic|FAILED|rejected|rror' | head -50
  e2fsck -fn $D/test.img 2>&1 | tail -2; rm -f $D/test.img
fi
