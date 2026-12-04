#!/bin/sh
# Usage: sudo /opt/gk-chain/enroll-finger.sh — enrolls a NEW finger: fingerprint PIN + green circle above Phosh.
# Direct Gatekeeper + qseecom-supplicant (no Android services). Normal maximum backlight, no panel HBM.
# ONE attempt per run, no automatic retries. The screen stays with Phosh. GK_UID selects the Gatekeeper user.
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
# Graphical session owner (the user who sees the circle).
WU=${GK_SESSION_USER:-$(for s in /run/user/*/wayland-0; do stat -c %U "$s"; break; done)}; WUID=$(id -u "$WU")
K=/opt/gk-chain/enroll; L=/var/lib/gk-chain/enroll-finger.log
systemctl is-active -q qseecom-supplicant || { echo "qseecom-supplicant service not running."; exit 1; }
S=/run/gk-pin
exec 9>/run/gk-fp.lock; flock -w 20 9 || { echo "Sensor busy (unlock in progress?): try again shortly."; exit 1; }
[ ! -d /sys/module/gf_powered ] || { echo "Sensor already powered: stopping."; exit 1; }
[ "$(cat /sys/class/drm/card0-DSI-1/dpms)" = On ] || { echo "Screen off: turn it on and try again."; exit 1; }
T0=$(date '+%F %T'); touch /run/gk-enroll.start
m=/sys/module/qcom_scm/parameters/gf_capture_mode
fw=/sys/module/firmware_class/parameters/path; orig=$(cat $fw); pw=; ov=
BL=$(ls -d /sys/class/backlight/*dsi* | head -1)/brightness; BL0=$(cat $BL)
cleanup(){ set +e; echo $BL0 > $BL; [ -z "$ov" ] || kill $ov 2>/dev/null; rm -f $S/h.bin $S/gk-uid; echo 2 > $m; [ -z "$pw" ] || rmmod gf_powered; printf '%s\n' "$orig" > $fw
 journalctl -k --since "$T0" --no-pager -o cat | grep -E "GF_OPTICAL_MODE|GF_SEND|scm call|VISUAL_" > /var/lib/gk-chain/enroll-finger-kernel.log
 echo "SENSOR OFF"; }
trap cleanup EXIT
trap 'exit 130' INT TERM
echo "Preparing: do not press keys until the PIN prompt appears."
U=${GK_UID:-0}; case "$U" in *[!0-9]*) echo "ERROR uid"; exit 1;; esac
C=/var/lib/gk-chain/pin-handle-uid$U.cred; [ -s $C ] || { echo "PIN_MISSING: create the PIN first."; exit 1; }
mkdir -p -m 700 $S; systemd-creds decrypt --name=gk-pin-handle-uid$U $C - > $S/h.bin; chmod 600 $S/h.bin; echo $U > $S/gk-uid
printf '%s\n' $K/firmware > $fw; insmod $K/gf_powered.ko window_ms=180000; pw=1; echo 1 > $m
su "$WU" -s /bin/sh -c "XDG_RUNTIME_DIR=/run/user/$WUID WAYLAND_DISPLAY=wayland-0 exec python3 -u /usr/local/share/gk-chain/circle_overlay.py 175" > /run/gk-overlay.log 2>&1 & ov=$!
i=0; until grep -q CIRCLE_SHOWN /run/gk-overlay.log; do i=$((i+1)); [ $i -lt 50 ] || { echo CIRCLE_NOT_SHOWN; cat /run/gk-overlay.log; exit 1; }; sleep 0.1; done
echo 1023 > $BL
set +e
timeout -k 2 172 /opt/gk-chain/direct/enrollfp 2>/dev/null | tee /run/gk-enroll.out
grep -vE '^(PIN|Fingerprint PIN)' /run/gk-enroll.out > $L; rm -f /run/gk-enroll.out
set -e
find /var/lib/gk-chain/goodix-store -type f -newer /run/gk-enroll.start -exec ls -l {} \; >> $L 2>/dev/null || true
if grep -q '^ENROLL_SAVED' $L; then echo "RESULT: finger enrolled and saved."; else echo "RESULT: enrollment not completed."; fi
