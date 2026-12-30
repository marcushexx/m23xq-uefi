#!/bin/sh
# Touch comfort for XFCE: on-screen keyboard behind a floating icon, single tap opens. Run as root on the phone.
set -e
command -v gsettings >/dev/null || apt-get install -y --no-install-recommends libglib2.0-bin >/dev/null
H=/home/m23; X=$H/.config/xfce4/xfconf/xfce-perchannel-xml
printf '[Desktop Entry]\nType=Application\nName=Klawiatura ekranowa\nExec=onboard\n' > $H/.config/autostart/m23-onboard.desktop
cat > $X/thunar.xml <<'E'
<?xml version="1.0" encoding="UTF-8"?>
<channel name="thunar" version="1.0"><property name="misc-single-click" type="bool" value="true"/></channel>
E
chown -R m23:m23 $H/.config
runuser -u m23 -- env HOME=$H dbus-run-session sh -c '
gsettings set org.onboard start-minimized true
gsettings set org.onboard use-system-defaults false
gsettings set org.onboard.icon-palette in-use true
gsettings set org.onboard.window docking-enabled true
gsettings set org.onboard.icon-palette.portrait x 880; gsettings set org.onboard.icon-palette.portrait y 2060
gsettings set org.onboard.icon-palette.portrait width 160; gsettings set org.onboard.icon-palette.portrait height 160
gsettings set org.onboard.window.portrait dock-height 700'
sed -i 's/<property name="desktop-icons" type="empty">/&/' $X/xfce4-desktop.xml 2>/dev/null || true
D="$(pgrep -u m23 -x xfce4-session | head -1)"; A=$(tr '\0' '\n' < /proc/$D/environ | grep ^DBUS_SESSION_BUS_ADDRESS=)
runuser -u m23 -- env HOME=$H DISPLAY=:0 "$A" xfconf-query -c xfce4-desktop -p /desktop-icons/single-click -n -t bool -s true
runuser -u m23 -- env HOME=$H DISPLAY=:0 "$A" xfconf-query -c thunar -p /misc-single-click -n -t bool -s true
echo DOTYK_OK
