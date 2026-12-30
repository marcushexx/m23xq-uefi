#!/bin/bash
# Boot image for the M23's cache partition: GRUB, Windows 11 boot manager + BCD, and the Linux test system. Runs in WSL, no root.
# usage: make_w11_boot.sh <session dir> <win11.esd> <out.img>
set -e; S=$1; T=~/m23-tools; D=~/k74/debs; W=$(mktemp -d); trap 'rm -rf $W' EXIT
mkdir -p $W/w; LD_LIBRARY_PATH=$T/wim/root/usr/lib/x86_64-linux-gnu $T/wim/root/usr/bin/wimlib-imagex extract "$2" 4 /Windows/Boot/EFI/bootmgfw.efi /Windows/Boot/EFI/pl-PL /Windows/Boot/EFI/en-US /Windows/Boot/Fonts /Windows/Boot/Resources --dest-dir=$W/w >/dev/null 2>&1
export PATH=$T/root/usr/bin:$T/root/usr/sbin:$T/root/sbin:$PATH LD_LIBRARY_PATH=$T/root/usr/lib/x86_64-linux-gnu:$T/root/lib/x86_64-linux-gnu MTOOLS_SKIP_CHECK=1
mkdir -p $W/boot/grub; tr -d '\r' < $S/boot/grub-cache.cfg > $W/boot/grub/grub.cfg; (cd $W; tar cf mem.tar boot); M=$D/x-grub.deb/usr/lib/grub/arm64-efi
grub-script-check $W/boot/grub/grub.cfg 2>/dev/null && echo GRUB_CFG_OK
grub-mkimage -d $M -O arm64-efi -o $W/BOOTAA64.EFI -m $W/mem.tar -p '(memdisk)/boot/grub' memdisk tar normal configfile fat part_gpt chain linux fdt search search_label echo reboot gfxterm efi_gop all_video terminal ls cat test
cp $S/cache-linux.img $W/c.img; I="-i $W/c.img"; mcopy -o $I $W/BOOTAA64.EFI ::/EFI/BOOT/BOOTAA64.EFI
mmd $I ::/EFI/Microsoft ::/EFI/Microsoft/Boot; cp $S/boot/BCD-win11 $W/w/BCD; mcopy -s $I $W/w/* ::/EFI/Microsoft/Boot/
for f in $(cd $W/w; find . -type f); do mcopy -n $I ::/EFI/Microsoft/Boot/$f - | cmp - $W/w/$f; done; echo PLIKI_OK
fsck.vfat -n $W/c.img | tail -1; mdir -/ -b $I :: | grep -viE 'ttf'; cp $W/c.img "$3"; ls -l "$3"
