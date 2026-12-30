#!/bin/bash
# Build the FAT image (GRUB + kernel + dtb + RAM test system) for the M23's 200 MiB cache partition. Runs in WSL, no root.
# usage: make_boot_fat.sh <session dir> <kernel Image> <dtb> <out.img>
set -e
S=$1 IMG=$2 DTB=$3 OUT=$4; T=~/m23-tools; D=~/k74/debs; W=$(mktemp -d)
export PATH=$T/root/usr/bin:$T/root/usr/sbin:$T/root/sbin:$PATH LD_LIBRARY_PATH=$T/root/usr/lib/x86_64-linux-gnu:$T/root/lib/x86_64-linux-gnu
for p in grub2-common dosfstools mtools libdevmapper1.02.1; do
  [ -e $D/host-$p ] || { (cd $D; apt-get download -qq $p; dpkg -x $(ls ${p}_*.deb | tail -1) $T/root; touch host-$p); }
done
mkdir -p $W/i/{bin,dev,proc,sys}; cp $D/x-bb.deb/usr/bin/busybox $W/i/bin/; tr -d '\r' < $S/boot/init > $W/i/init; chmod 755 $W/i/init $W/i/bin/busybox
sh -n $W/i/init
(cd $W/i; find . | cpio -o -H newc -R 0:0 --quiet | gzip -9) > $W/initramfs.gz
tr -d '\r' < $S/boot/grub-cache.cfg > $W/grub.cfg
M=$D/x-grub.deb/usr/lib/grub/arm64-efi
(cd $W; mkdir -p boot/grub; cp grub.cfg boot/grub/; tar cf mem.tar boot)
grub-mkimage -d $M -O arm64-efi -o $W/BOOTAA64.EFI -m $W/mem.tar -p '(memdisk)/boot/grub' memdisk tar normal configfile fat part_gpt chain linux fdt search search_label echo reboot gfxterm efi_gop all_video terminal ls cat test
truncate -s 209715200 $W/fat.img; mkfs.vfat -F 16 -S 4096 -s 1 -n M23BOOT $W/fat.img > /dev/null
export MTOOLS_SKIP_CHECK=1
mmd -i $W/fat.img ::/EFI ::/EFI/BOOT; mcopy -i $W/fat.img $W/BOOTAA64.EFI ::/EFI/BOOT/; mcopy -i $W/fat.img $IMG ::/Image; mcopy -i $W/fat.img $DTB ::/m23xq.dtb; mcopy -i $W/fat.img $S/boot/m23xq-nogpu.dtb ::/; mcopy -i $W/fat.img $W/initramfs.gz ::/
fsck.vfat -n $W/fat.img | tail -2; mdir -i $W/fat.img -/ -b ::
mcopy -i $W/fat.img ::/Image - | cmp - $IMG && echo "Image zgodny"
cp $W/BOOTAA64.EFI $S/boot/BOOTAA64.EFI; cp $W/fat.img "$OUT"; ls -l "$OUT"; rm -rf $W
