#!/bin/sh
# Runs as root inside the new system (chroot in the build VM), after debootstrap's second stage.
set -e
export DEBIAN_FRONTEND=noninteractive LC_ALL=C
sed -i 's/^# *\(pl_PL.UTF-8 UTF-8\)/\1/; s/^# *\(en_US.UTF-8 UTF-8\)/\1/' /etc/locale.gen; locale-gen; update-locale LANG=pl_PL.UTF-8
ln -sf /usr/share/zoneinfo/Europe/Warsaw /etc/localtime; echo Europe/Warsaw > /etc/timezone
id m23 2>/dev/null || useradd -m -s /bin/bash -G sudo,video,audio,input,render,netdev,dialout,plugdev m23 2>/dev/null || useradd -m -s /bin/bash -G sudo,video,audio,input m23
passwd -l root; passwd -l m23	# nobody has a password: login is the USB cable or the SSH key
for h in /root /home/m23; do mkdir -p $h/.ssh; cp /etc/m23/authorized_keys $h/.ssh/authorized_keys; chmod 700 $h/.ssh; chmod 600 $h/.ssh/authorized_keys; done
chown -R m23:m23 /home/m23/.ssh; chmod 700 /root
echo 'm23 ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/m23; chmod 440 /etc/sudoers.d/m23; visudo -cq
chmod 755 /usr/local/sbin/m23-*; depmod "$(ls /usr/lib/modules)"
systemctl enable systemd-networkd systemd-resolved systemd-timesyncd ssh m23-usb.service m23-selftest.service
systemctl mask systemd-networkd-wait-online.service sleep.target suspend.target hibernate.target hybrid-sleep.target
rm -rf /debootstrap /var/cache/apt/archives/*.deb /var/lib/apt/lists/* /etc/machine-id; touch /etc/machine-id
dpkg --audit; dpkg-query -W -f '${db:Status-Abbrev}\n' | sort | uniq -c
