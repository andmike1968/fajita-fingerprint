#!/bin/sh
# Usage: sudo /opt/gk-chain/remove-finger.sh [fid] — without fid, lists the templates stored in the sensor; with fid, deletes it. No touch, no PIN.
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
L=/var/lib/gk-chain/remove-finger.log
exec 9>/run/gk-fp.lock; flock -w 20 9 || { echo "Sensor busy: try again shortly."; exit 20; }
[ ! -d /sys/module/gf_powered ] || { echo "Sensor already powered: stopping."; exit 20; }
fw=/sys/module/firmware_class/parameters/path; orig=$(cat $fw); pw=
cleanup(){ set +e; [ -z "$pw" ] || rmmod gf_powered; printf '%s\n' "$orig" > $fw; }
trap cleanup EXIT
trap 'exit 130' INT TERM
/opt/gk-chain/sensor-memory.sh || true
printf '%s\n' /opt/gk-chain/enroll/firmware > $fw; insmod /opt/gk-chain/enroll/gf_powered.ko window_ms=30000; pw=1
rc=0; timeout -k 2 40 /opt/gk-chain/enroll/gkremove ${1:-} > $L 2>&1 || rc=$?
grep -E "LIST|REMOVE|RESULT|ERROR|FAIL" $L || true
exit $rc
