#!/bin/bash
# Reboots the phone into Debian, waits for SSH and sets its clock (it has no working RTC yet).
cd "$(dirname "$0")/.."; S="timeout 8 bash tools/m23-ssh.sh"; B=/proc/sys/kernel/random/boot_id
OLD=$($S "cat $B"); $S 'sync; systemctl reboot'; sleep 14
for i in $(seq 1 18); do N=$($S "cat $B" 2>/dev/null); [ -n "$N" ] && [ "$N" != "$OLD" ] && { $S "date -s @$(date +%s)"; exit 0; }; sleep 2; done
echo "telefon nie wrocil na USB"; exit 1
