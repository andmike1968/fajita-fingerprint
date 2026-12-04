#!/bin/sh
# Usage: sudo /opt/gk-chain/user-pin.sh exists|create|change|verify <uid>
# Fingerprint PIN of Linux user <uid> (same number used as the Gatekeeper user). PINs read from stdin, never stored.
# Talks DIRECTLY to Gatekeeper in keymaster64 (no Android services). Encrypted handle: /var/lib/gk-chain/pin-handle-uid<uid>.cred
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
op=${1:-}; uid=${2:-}
case "$uid" in ''|*[!0-9]*) echo "ERROR uid"; exit 2;; esac
C=/var/lib/gk-chain/pin-handle-uid$uid.cred
case "$op" in
 exists) [ -s $C ] && { echo PIN_PRESENT; exit 0; } || { echo PIN_MISSING; exit 1; };;
 create) [ ! -e $C ] || { echo "PIN_ALREADY_PRESENT"; exit 4; }; g=create;;
 change) [ -s $C ] || { echo "PIN_MISSING"; exit 4; }; g=change;;
 verify) [ -s $C ] || { echo "PIN_MISSING"; exit 4; }; g=verify;;
 *) echo "ERROR operation"; exit 2;;
esac
systemctl is-active -q qseecom-supplicant || { echo "qseecom-supplicant service not running."; exit 2; }
S=/run/gk-pin; mkdir -p -m 700 $S
exec 8>/run/gk-pin.lock; flock -w 20 8 || { echo BUSY; exit 20; }
cleanup(){ rm -f $S/h.bin $S/hnew.bin; }
trap cleanup EXIT
rm -f $S/hnew.bin
[ "$op" = create ] || { systemd-creds decrypt --name=gk-pin-handle-uid$uid $C - > $S/h.bin; chmod 600 $S/h.bin; }
rc=0; /opt/gk-chain/direct/gkpin $g $uid || rc=$?
if [ $rc = 0 ] && [ "$op" != verify ]; then
 [ -s $S/hnew.bin ] || { echo "ERROR new handle missing"; exit 6; }
 [ ! -e $C ] || cp -a $C /var/lib/gk-chain/pin-handle-uid$uid.cred.previous
 systemd-creds encrypt --with-key=host --name=gk-pin-handle-uid$uid $S/hnew.bin $C.new && chmod 600 $C.new && mv $C.new $C
 echo SAVED
fi
exit $rc
