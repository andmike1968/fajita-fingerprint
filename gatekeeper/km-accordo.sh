#!/bin/sh
# Run by gk-chain.service (ExecStartPost), in the same mount namespace as the chain.
# Waits for the chain to be ready, starts the original Keymaster and performs the HMAC agreement once.
# ExecStartPost has its own mount namespace: re-enter the one of the chain's main process.
if [ -z "${GKCHAIN_IN_NS:-}" ]; then
  for i in $(seq 1 30); do [ -n "${MAINPID:-}" ] && [ "$MAINPID" -gt 0 ] && break; sleep 1; MAINPID=$(systemctl show -p MainPID --value gk-chain); done
  export GKCHAIN_IN_NS=1; exec nsenter -t "$MAINPID" -m "$0" "$@"
fi
R=/run/gk-chain/root; B=/apex/com.android.runtime; BL=$B/lib64/bionic/libc.so
for i in $(seq 1 80); do
  journalctl _SYSTEMD_INVOCATION_ID="$INVOCATION_ID" -o cat --no-pager 2>/dev/null | grep -q '^CHAIN_RUNNING$' && break
  sleep 1
done
journalctl _SYSTEMD_INVOCATION_ID="$INVOCATION_ID" -o cat --no-pager | grep -q '^CHAIN_RUNNING$' || { echo "KM_AGREEMENT: chain not ready"; exit 1; }
mkdir -p $R/km; cp /opt/gk-chain/km/* $R/km/; chmod 755 $R/km/*
chroot $R /bin/busybox env -i PATH=/system/bin LD_PRELOAD=/km/kmprop.so:$BL \
 LD_LIBRARY_PATH=/km:/extras/lib64:$B/lib64:/vendor/lib64:/system/lib64:$B/lib64/bionic \
 $B/bin/linker64 /vendor/bin/hw/android.hardware.keymaster@4.0-service-qti >/run/gk-chain/scratch/km.log 2>&1 &
sleep 4
kill -0 $! 2>/dev/null || { echo "KM_AGREEMENT: Keymaster service did not start"; grep -vE "linker|WARNING" /run/gk-chain/scratch/km.log | tail -15; exit 1; }
chroot $R /bin/busybox timeout 40 /bin/busybox env -i PATH=/system/bin LD_PRELOAD=/gk/propfake.so:$BL \
 LD_LIBRARY_PATH=$B/lib64:/system/lib64:/vendor/lib64:$B/lib64/bionic $B/bin/linker64 /km/kmprobe > /run/gk-chain/scratch/kmprobe.log 2>&1
grep -E '^(KM_|GET_PARAMS|COMPUTE)' /run/gk-chain/scratch/kmprobe.log
if grep -q '^COMPUTE_SHARED_HMAC transport_ok=1 error=0' /run/gk-chain/scratch/kmprobe.log; then echo KM_AGREEMENT_OK; exit 0; fi
echo "KM_AGREEMENT: agreement failed"; exit 1
