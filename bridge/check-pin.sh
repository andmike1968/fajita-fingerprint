#!/bin/sh
# Usage: echo PIN | sudo /opt/gk-chain/check-pin.sh — ONE check of the fingerprint PIN with Gatekeeper (legacy, user 0). Exit 0 = correct PIN.
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
P=$(systemctl show -p MainPID --value gk-chain); [ "$P" -gt 0 ] || { echo "gk-chain service not running."; exit 2; }
R=/run/gk-chain/root; B=/apex/com.android.runtime
cleanup(){ rm -f /run/gk-chain/scratch/h.bin; nsenter -t $P -m rm -f $R/scratch/gkcheckpin; }
trap cleanup EXIT
/opt/gk-chain/handle-read.sh > /run/gk-chain/scratch/h.bin; chmod 600 /run/gk-chain/scratch/h.bin
nsenter -t $P -m sh -c "cp /opt/gk-chain/enroll/gkcheckpin $R/scratch/gkcheckpin; chmod 755 $R/scratch/gkcheckpin"
out=$(nsenter -t $P -m chroot $R /bin/busybox env -i PATH=/system/bin LD_PRELOAD=/gk/propfake.so:$B/lib64/bionic/libc.so \
 LD_LIBRARY_PATH=$B/lib64:/system/lib64:/vendor/lib64:$B/lib64/bionic $B/bin/linker64 /scratch/gkcheckpin 2>/dev/null || true)
echo "$out" | grep -E "^(GK_VERIFY|PIN_)" || true
echo "$out" | grep -q "^PIN_OK"
