echo "== $(. /etc/os-release; echo $PRETTY_NAME), $(uname -r), $(nproc) rdzeni"; free -m | sed -n 2p; df -h / | tail -1
systemctl --failed --no-legend; echo "== zapis na dysk"; dd if=/dev/zero of=/root/t bs=1M count=512 conv=fsync 2>&1 | tail -1; rm -f /root/t
echo "== blokada (optics, wlasna zawartosc)"; P=/dev/disk/by-partlabel/optics; dd if=$P of=/run/o bs=4096 count=1 status=none; dd if=/run/o of=$P bs=4096 count=1 oflag=direct 2>&1 | head -1
dmesg | grep 'm23: rejected' | tail -2; dmesg | grep 'm23: read-only' | wc -l
echo "== sumy"; for n in efs sec_efs modemst1 modemst2 fsc fsg persist recovery vbmeta abl; do echo "S $n $(sha256sum < /dev/disk/by-partlabel/$n | cut -c1-64)"; done
echo "== bledy"; journalctl -b -p err --no-pager -q | cut -c1-150 | tail -12; ip -br addr
