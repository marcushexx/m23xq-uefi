#!/bin/bash
# Installs GRUB, the kernel and the device trees on the running phone's cache partition and reads them back. TWRP + flash_cache.sh is the way back.
set -e; cd "$(dirname "$0")/.."
S=$(cd boot; sha256sum BOOTAA64.EFI Image m23xq.dtb m23xq-nogpu.dtb | tr -d '*')
tar -C boot -cf - BOOTAA64.EFI Image m23xq.dtb m23xq-nogpu.dtb | bash tools/m23-ssh.sh "set -e; rm -rf /root/bt; mkdir -p /root/bt /mnt/b; cd /root/bt; tar xf - --no-same-owner; echo '$S' > S; sha256sum -c --quiet S
mount -t vfat /dev/disk/by-label/M23BOOT /mnt/b; cp BOOTAA64.EFI /mnt/b/EFI/BOOT/BOOTAA64.EFI; cp Image m23xq.dtb m23xq-nogpu.dtb /mnt/b/; sync; umount /mnt/b; echo 3 > /proc/sys/vm/drop_caches
mount -t vfat -o ro /dev/disk/by-label/M23BOOT /mnt/b; cp /mnt/b/EFI/BOOT/BOOTAA64.EFI /mnt/b/Image /mnt/b/m23xq.dtb /mnt/b/m23xq-nogpu.dtb .; umount /mnt/b; sha256sum -c --quiet S && echo BOOT_OK"
