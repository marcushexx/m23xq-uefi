#!/bin/sh
# XFCE for a 6.6" 1080x2408 phone screen: autologin, large UI, on-screen keyboard. Run as root on the phone.
set -e
mkdir -p /etc/lightdm/lightdm.conf.d /etc/X11/xorg.conf.d
cat > /etc/lightdm/lightdm.conf.d/50-m23.conf <<'E'
[Seat:*]
autologin-user=m23
autologin-user-timeout=0
user-session=xfce
xserver-command=X -dpi 192 -nolisten tcp
E
cat > /etc/X11/xorg.conf.d/20-m23.conf <<'E'
# simpledrm framebuffer: software rendering until the Adreno driver is up
Section "Device"
    Identifier "simpledrm"
    Driver "modesetting"
    Option "AccelMethod" "none"
    Option "SWcursor" "true"
EndSection
Section "ServerFlags"
    Option "BlankTime" "0"
    Option "StandbyTime" "0"
    Option "SuspendTime" "0"
    Option "OffTime" "0"
EndSection
E
H=/home/m23; X=$H/.config/xfce4/xfconf/xfce-perchannel-xml; mkdir -p $X $H/.config/autostart
cat > $X/xsettings.xml <<'E'
<?xml version="1.0" encoding="UTF-8"?>
<channel name="xsettings" version="1.0">
  <property name="Net" type="empty">
    <property name="ThemeName" type="string" value="Adwaita-dark"/>
    <property name="IconThemeName" type="string" value="Papirus-Dark"/>
  </property>
  <property name="Xft" type="empty"><property name="DPI" type="int" value="192"/></property>
  <property name="Gtk" type="empty">
    <property name="FontName" type="string" value="Noto Sans 10"/>
    <property name="CursorThemeSize" type="int" value="48"/>
  </property>
  <property name="Gdk" type="empty"><property name="WindowScalingFactor" type="int" value="2"/></property>
</channel>
E
sed -i 's/name="DPI" type="int" value="192"/name="DPI" type="int" value="96"/' $X/xsettings.xml   # scale 2 already doubles the text
cat > $X/xfwm4.xml <<'E'
<?xml version="1.0" encoding="UTF-8"?>
<channel name="xfwm4" version="1.0">
  <property name="general" type="empty">
    <property name="theme" type="string" value="Default-xhdpi"/>
    <property name="use_compositing" type="bool" value="false"/>
    <property name="workspace_count" type="int" value="1"/>
  </property>
</channel>
E
cat > $X/xfce4-panel.xml <<'E'
<?xml version="1.0" encoding="UTF-8"?>
<channel name="xfce4-panel" version="1.0">
  <property name="configver" type="int" value="2"/>
  <property name="panels" type="array"><value type="int" value="1"/>
    <property name="panel-1" type="empty">
      <property name="position" type="string" value="p=8;x=540;y=2380"/>
      <property name="length" type="uint" value="100"/>
      <property name="position-locked" type="bool" value="true"/>
      <property name="size" type="uint" value="48"/>
      <property name="icon-size" type="uint" value="32"/>
      <property name="plugin-ids" type="array">
        <value type="int" value="1"/><value type="int" value="2"/><value type="int" value="3"/><value type="int" value="4"/><value type="int" value="5"/><value type="int" value="6"/>
      </property>
    </property>
  </property>
  <property name="plugins" type="empty">
    <property name="plugin-1" type="string" value="applicationsmenu"><property name="show-button-title" type="bool" value="false"/></property>
    <property name="plugin-2" type="string" value="tasklist"><property name="show-labels" type="bool" value="false"/></property>
    <property name="plugin-3" type="string" value="separator"><property name="expand" type="bool" value="true"/><property name="style" type="uint" value="0"/></property>
    <property name="plugin-4" type="string" value="systray"/>
    <property name="plugin-5" type="string" value="clock"/>
    <property name="plugin-6" type="string" value="actions"/>
  </property>
</channel>
E
printf '[Desktop Entry]\nType=Application\nName=Screen always on\nExec=xset s off -dpms\n' > $H/.config/autostart/m23-screen.desktop
chown -R m23:m23 $H/.config
# Desktop in the PC's browser, reachable only through the SSH tunnel (tools/pulpit.ps1)
cat > /etc/systemd/system/m23-vnc.service <<'E'
[Unit]
Description=Desktop view for the PC (localhost only)
After=lightdm.service
[Service]
User=m23
Environment=DISPLAY=:0 XAUTHORITY=/home/m23/.Xauthority
ExecStart=/usr/bin/x11vnc -localhost -rfbport 5900 -forever -shared -nopw -noxdamage -wait 50 -scale 1/2 -q
SuccessExitStatus=2
Restart=always
RestartSec=3
E
cat > /etc/systemd/system/m23-novnc.service <<'E'
[Unit]
Description=noVNC web page for the desktop view (localhost only)
Requires=m23-vnc.service
[Service]
User=m23
ExecStart=/usr/bin/websockify --web /usr/share/novnc 127.0.0.1:6080 127.0.0.1:5900
Restart=always
RestartSec=3
E
systemctl daemon-reload; systemctl set-default graphical.target; systemctl enable lightdm; systemctl restart lightdm
