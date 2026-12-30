#!/bin/bash
# Installs boot/m23xq.dtb on the running phone's cache partition; the previous one stays as m23xq-old.dtb. TWRP + flash_cache.sh is the way back.
cd "$(dirname "$0")/.."; H=$(sha256sum < boot/m23xq.dtb | cut -c1-64)
bash tools/m23-ssh.sh "set -e; umask 022; cat > /root/new.dtb; [ \$(sha256sum < /root/new.dtb | cut -c1-64) = $H ]; mkdir -p /mnt/b; mount -t vfat /dev/disk/by-label/M23BOOT /mnt/b; cp /mnt/b/m23xq.dtb /mnt/b/m23xq-old.dtb; cp /root/new.dtb /mnt/b/m23xq.dtb; sync; umount /mnt/b; echo 3 > /proc/sys/vm/drop_caches; mount -t vfat -o ro /dev/disk/by-label/M23BOOT /mnt/b; r=\$(sha256sum < /mnt/b/m23xq.dtb | cut -c1-64); umount /mnt/b; [ \$r = $H ] && echo DTB_OK" < boot/m23xq.dtb
