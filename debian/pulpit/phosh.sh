#!/bin/sh
# Replaces the running XFCE session by Phosh (phone shell). XFCE stays installed until Phosh is known to work. Run as root on the phone.
set -e
H=/home/m23
mkdir -p /etc/dconf/profile /etc/dconf/db/local.d
printf 'user-db:user\nsystem-db:local\n' > /etc/dconf/profile/user
cat > /etc/dconf/db/local.d/10-m23 <<'E'
[org/gnome/desktop/lockdown]
disable-lock-screen=true
[org/gnome/desktop/screensaver]
lock-enabled=false
[org/gnome/desktop/session]
idle-delay=uint32 120
[org/gnome/settings-daemon/plugins/power]
sleep-inactive-ac-type='nothing'
sleep-inactive-battery-type='nothing'
power-button-action='nothing'
[org/gnome/desktop/interface]
color-scheme='prefer-dark'
enable-animations=true
[org/gnome/desktop/a11y/applications]
screen-keyboard-enabled=true
[sm/puri/phosh]
favorites=['firefox-esr.desktop', 'org.gnome.Console.desktop', 'org.gnome.Nautilus.desktop', 'org.gnome.Settings.desktop']
E
# Lock screen only when the account has a password (set one with tools/ustaw-pin.ps1), otherwise nothing could unlock it
LOCKOPT=" --unlocked"
if [ "$(passwd -S m23 | cut -d' ' -f2)" = P ]; then
  LOCKOPT=" --locked"  # Phosh does not lock at start by itself
  sed -i 's/^disable-lock-screen=true/disable-lock-screen=false/; s/^lock-enabled=false/lock-enabled=true\nlock-delay=uint32 0/' /etc/dconf/db/local.d/10-m23
fi
command -v dconf >/dev/null || apt-get install -y --no-install-recommends dconf-cli >/dev/null; dconf update
mkdir -p /etc/phosh; cp -n /usr/share/phosh/phoc.ini /etc/phosh/phoc.ini 2>/dev/null || true
cat > /etc/phosh/phoc.ini <<'E'
[core]
xwayland=false
[output:Unknown-1]
scale = 2.5
E
cat > /usr/local/sbin/m23-gpu-env <<'E'
#!/bin/sh
# Card numbers can change between boots, so look the devices up
for c in /sys/class/drm/card[0-9]; do
  [ "$(basename $(readlink $c/device/driver))" = simple-framebuffer ] && echo "WLR_DRM_DEVICES=/dev/dri/$(basename $c)"
done > /run/m23-gpu.env
if [ -e /dev/dri/renderD128 ]; then echo WLR_RENDER_DRM_DEVICE=/dev/dri/renderD128
else echo LIBGL_ALWAYS_SOFTWARE=1; echo WLR_RENDERER_ALLOW_SOFTWARE=1; fi >> /run/m23-gpu.env
E
chmod 755 /usr/local/sbin/m23-gpu-env
usermod -aG render,video m23
mkdir -p /etc/systemd/system/phosh.service.d
cat > /etc/systemd/system/phosh.service.d/m23.conf <<'E'
[Service]
# Adreno 619 draws, simpledrm shows the picture. Without the GPU (GRUB: "bez akceleracji") gpu-env.sh falls back to the CPU
Environment=LANG=pl_PL.UTF-8 WLR_NO_HARDWARE_CURSORS=1
EnvironmentFile=-/run/m23-gpu.env
ExecStartPre=+/usr/local/sbin/m23-gpu-env
E
dpkg -s dbus-user-session >/dev/null 2>&1 || apt-get install -y --no-install-recommends dbus-user-session >/dev/null
systemctl daemon-reload
echo PHOSH_CFG_OK

# Second part: Phosh on every boot, desktop view for the PC (tools/pulpit.ps1) through wayvnc
mkdir -p /usr/local/share/applications
sed "s#^Exec=/usr/libexec/phosh\$#Exec=/usr/libexec/phosh$LOCKOPT#" /usr/share/applications/mobi.phosh.Shell.desktop > /usr/local/share/applications/mobi.phosh.Shell.desktop
for u in /usr/lib/systemd/user/*.service; do
  grep -q '^ExecStart=/usr/libexec/phosh$' "$u" || continue
  mkdir -p /etc/systemd/user/$(basename $u).d; printf "[Service]\nExecStart=\nExecStart=/usr/libexec/phosh$LOCKOPT\n" > /etc/systemd/user/$(basename $u).d/m23.conf
done
dpkg -s wayvnc >/dev/null 2>&1 || apt-get install -y --no-install-recommends wayvnc novnc websockify >/dev/null
cat > /etc/systemd/system/m23-vnc.service <<'E'
[Unit]
Description=Desktop view for the PC (localhost only)
After=phosh.service
[Service]
User=m23
Environment=XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0
ExecStart=/usr/bin/wayvnc 127.0.0.1 5900
Restart=always
RestartSec=3
E
systemctl daemon-reload
systemctl disable lightdm 2>/dev/null || true
systemctl enable phosh
echo PHOSH_NA_STALE_OK
