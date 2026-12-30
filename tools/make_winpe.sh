#!/bin/bash
# Build a bootable Windows PE (ARM64) FAT32 image for the M23's userdata partition. Runs in WSL, no root.
# usage: make_winpe.sh <extracted ADK arm64 dir> <out.img> [BCD to use instead of the stock one]
set -e; A=$1; OUT=$2; T=~/m23-tools; W=$(mktemp -d)
export PATH=$T/root/usr/bin:$T/root/usr/sbin:$T/root/sbin:$PATH LD_LIBRARY_PATH=$T/root/usr/lib/x86_64-linux-gnu MTOOLS_SKIP_CHECK=1
truncate -s 1G $W/w.img; mkfs.vfat -F 32 -S 4096 -s 1 -n M23WIN $W/w.img >/dev/null
mkdir -p $W/f/EFI/BOOT $W/f/EFI/Microsoft/Boot $W/f/boot $W/f/sources
cp "$A/Media/EFI/Boot/bootaa64.efi" $W/f/EFI/BOOT/BOOTAA64.EFI; cp -r "$A/Media/EFI/Boot/en-us" $W/f/EFI/BOOT/
cp "${3:-$A/Media/EFI/Microsoft/Boot/BCD}" $W/f/EFI/Microsoft/Boot/BCD; cp -r "$A/Media/EFI/Microsoft/Boot/Fonts" $W/f/EFI/Microsoft/Boot/
cp "$A/Media/Boot/boot.sdi" $W/f/boot/; cp "$A/en-us/winpe.wim" $W/f/sources/boot.wim; cp "$A/Media/bootmgr.efi" $W/f/
mcopy -s -i $W/w.img $W/f/* ::/; fsck.vfat -n $W/w.img | tail -1
mcopy -n -i $W/w.img ::/sources/boot.wim - | cmp - "$A/en-us/winpe.wim" && echo WIM_OK
strings -el $W/f/EFI/Microsoft/Boot/BCD | grep -iE 'wim|sdi|winload|\.efi' | sort -u
mdir -i $W/w.img -/ -b :: | grep -viE 'ttf|mui'; cp $W/w.img "$OUT"; rm -rf $W; echo OBRAZ_OK
