#!/bin/sh
# Usage: sudo /opt/gk-chain/enroll-finger.sh — enrolls a NEW finger: fingerprint PIN + green circle above Phosh.
# ONE attempt per run, no automatic retries. The screen stays with Phosh. GK_UID selects the Gatekeeper user.
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
# Graphical session owner (the user who sees the circle).
WU=${GK_SESSION_USER:-$(for s in /run/user/*/wayland-0; do stat -c %U "$s"; break; done)}; WUID=$(id -u "$WU")
K=/opt/gk-chain/enroll; L=/var/lib/gk-chain/enroll-finger.log
P=$(systemctl show -p MainPID --value gk-chain); [ "$P" -gt 0 ] || { echo "gk-chain service not running."; exit 1; }
exec 9>/run/gk-fp.lock; flock -w 20 9 || { echo "Sensor busy (unlock in progress?): try again shortly."; exit 1; }
[ ! -d /sys/module/gf_powered ] || { echo "Sensor already powered: stopping."; exit 1; }
[ "$(cat /sys/class/drm/card0-DSI-1/dpms)" = On ] || { echo "Screen off: turn it on and try again."; exit 1; }
T0=$(date '+%F %T'); touch /run/gk-enroll.start
R=/run/gk-chain/root; B=/apex/com.android.runtime; m=/sys/module/qcom_scm/parameters/gf_capture_mode
fw=/sys/module/firmware_class/parameters/path; orig=$(cat $fw); pw=; ov=
cleanup(){ set +e; [ -z "$ov" ] || kill $ov 2>/dev/null; rm -f /run/gk-chain/scratch/h.bin; echo 2 > $m; [ -z "$pw" ] || rmmod gf_powered; printf '%s\n' "$orig" > $fw
 nsenter -t $P -m sh -c "rm -rf $R/dev/input; rm -f $R/scratch/enrollfp $R/gfparams.bin $R/scratch/gk-uid"
 journalctl -k --since "$T0" --no-pager -o cat | grep -E "GF_OPTICAL_MODE|GF_SEND|scm call|VISUAL_" > /var/lib/gk-chain/enroll-finger-kernel.log
 echo "SENSOR OFF"; }
trap cleanup EXIT
trap 'exit 130' INT TERM
echo "Preparing: do not press keys until the PIN prompt appears."
U=${GK_UID:-0}; case "$U" in *[!0-9]*) echo "ERROR uid"; exit 1;; esac
C=/var/lib/gk-chain/pin-handle-uid$U.cred; [ -s $C ] || { echo "PIN_MISSING: create the PIN first."; exit 1; }
systemd-creds decrypt --name=gk-pin-handle-uid$U $C - > /run/gk-chain/scratch/h.bin; chmod 600 /run/gk-chain/scratch/h.bin
nsenter -t $P -m sh -c "mkdir -p $R/dev/input; for d in /sys/class/input/event*; do n=\$(cat \$d/dev); mknod $R/dev/input/\${d##*/} c \${n%:*} \${n#*:}; done; cp $K/enrollfp $R/scratch/enrollfp; chmod 755 $R/scratch/enrollfp; cp $K/params.bin $R/gfparams.bin; echo $U > $R/scratch/gk-uid"
printf '%s\n' $K/firmware > $fw; insmod $K/gf_powered.ko window_ms=180000; pw=1; echo 1 > $m
su "$WU" -s /bin/sh -c "XDG_RUNTIME_DIR=/run/user/$WUID WAYLAND_DISPLAY=wayland-0 exec python3 -u /usr/local/share/gk-chain/circle_overlay.py 175" > /run/gk-overlay.log 2>&1 & ov=$!
i=0; until grep -q CIRCLE_SHOWN /run/gk-overlay.log; do i=$((i+1)); [ $i -lt 50 ] || { echo CIRCLE_NOT_SHOWN; cat /run/gk-overlay.log; exit 1; }; sleep 0.1; done
set +e
timeout -k 2 172 nsenter -t $P -m chroot $R /bin/busybox env -i PATH=/system/bin LD_PRELOAD=/gk/propfake.so:$B/lib64/bionic/libc.so \
 LD_LIBRARY_PATH=$B/lib64:/system/lib64:/vendor/lib64:$B/lib64/bionic $B/bin/linker64 /scratch/enrollfp 2>/dev/null | tee /run/gk-enroll.out
grep -vE '^(PIN|Fingerprint PIN)' /run/gk-enroll.out > $L; rm -f /run/gk-enroll.out
set -e
find /var/lib/gk-chain/goodix-store -type f -newer /run/gk-enroll.start -exec ls -l {} \; >> $L 2>/dev/null || true
if grep -q '^ENROLL_SAVED' $L; then echo "RESULT: finger enrolled and saved."; else echo "RESULT: enrollment not completed."; fi
