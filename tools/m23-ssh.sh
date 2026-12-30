#!/bin/bash
# ssh to the M23 over the USB cable. usage: m23-ssh.sh [ssh options --] command...   With NET=1 the phone gets internet through this PC while it runs.
cd "$(dirname "$0")/.."
exec ssh -i debian/m23_ssh_key -o UserKnownHostsFile=debian/known_hosts -o BatchMode=yes -o ConnectTimeout=8 -o ServerAliveInterval=15 ${NET:+-R 127.0.0.1:1080} root@172.16.42.1 "$@"
