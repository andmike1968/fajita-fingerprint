#!/bin/sh
# Usage: sudo /opt/gk-chain/user-pin.sh exists|create|change|verify <uid>
# Fingerprint PIN of Linux user <uid> (same number used as the Gatekeeper user). PINs read from stdin, never stored.
# Encrypted handle: /var/lib/gk-chain/pin-handle-uid<uid>.cred
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
op=${1:-}; uid=${2:-}
case "$uid" in ''|*[!0-9]*) echo "ERROR uid"; exit 2;; esac
C=/var/lib/gk-chain/pin-handle-uid$uid.cred
case "$op" in
 exists) [ -s $C ] && { echo PIN_PRESENT; exit 0; } || { echo PIN_MISSING; exit 1; };;
 create) [ ! -e $C ] || { echo "PIN_ALREADY_PRESENT"; exit 4; };;
 change|verify) [ -s $C ] || { echo "PIN_MISSING"; exit 4; };;
 *) echo "ERROR operation"; exit 2;;
esac
P=$(systemctl show -p MainPID --value gk-chain); [ "$P" -gt 0 ] || { echo "gk-chain service not running."; exit 2; }
R=/run/gk-chain/root; B=/apex/com.android.runtime; S=/run/gk-chain/scratch
exec 8>/run/gk-pin.lock; flock -w 20 8 || { echo BUSY; exit 20; }
cleanup(){ rm -f $S/h.bin $S/hnew.bin; nsenter -t $P -m rm -f $R/scratch/gkpinmgr; }
trap cleanup EXIT
rm -f $S/hnew.bin
[ "$op" = create ] || { systemd-creds decrypt --name=gk-pin-handle-uid$uid $C - > $S/h.bin; chmod 600 $S/h.bin; }
nsenter -t $P -m sh -c "cp /opt/gk-chain/enroll/gkpinmgr $R/scratch/gkpinmgr; chmod 755 $R/scratch/gkpinmgr"
rc=0; nsenter -t $P -m chroot $R /bin/busybox env -i PATH=/system/bin LD_PRELOAD=/gk/propfake.so:$B/lib64/bionic/libc.so \
 LD_LIBRARY_PATH=$B/lib64:/system/lib64:/vendor/lib64:$B/lib64/bionic $B/bin/linker64 /scratch/gkpinmgr $op $uid 2>/dev/null || rc=$?
if [ $rc = 0 ] && [ "$op" != verify ]; then
 [ -s $S/hnew.bin ] || { echo "ERROR new handle missing"; exit 6; }
 [ ! -e $C ] || cp -a $C /var/lib/gk-chain/pin-handle-uid$uid.cred.precedente
 systemd-creds encrypt --with-key=host --name=gk-pin-handle-uid$uid $S/hnew.bin $C.nuovo && chmod 600 $C.nuovo && mv $C.nuovo $C
 echo SAVED
fi
exit $rc
