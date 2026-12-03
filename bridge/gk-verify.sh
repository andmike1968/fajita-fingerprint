#!/bin/sh
# Usage: sudo /opt/gk-chain/gk-verify.sh [seconds] — ONE fingerprint verification (up to 3 touches), green circle above Phosh, template study after a match.
# Exit: 0 recognized, 1 not recognized, 2 no finger, other = error.
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
# Graphical session owner (the user who sees the circle).
WU=${GK_SESSION_USER:-$(for s in /run/user/*/wayland-0; do stat -c %U "$s"; break; done)}; WUID=$(id -u "$WU")
T=${1:-30}; LOG=/var/lib/gk-chain/gk-verify.log
[ ! -d /sys/module/gf_powered ] || { echo "Sensor already powered: stopping."; exit 20; }
fw=/sys/module/firmware_class/parameters/path; orig=$(cat $fw); pw=; ov=
cleanup(){ set +e; [ -z "$ov" ] || kill $ov 2>/dev/null; echo 2 > /sys/module/qcom_scm/parameters/gf_capture_mode; [ -z "$pw" ] || rmmod gf_powered; printf '%s\n' "$orig" > $fw; }
trap cleanup EXIT
trap 'exit 130' INT TERM
/opt/gk-chain/sensor-memory.sh || true
printf '%s\n' /opt/gk-chain/enroll/firmware > $fw; insmod /opt/gk-chain/enroll/gf_powered.ko window_ms=$(( (T+20)*1000 )); pw=1
echo 2 > /sys/module/qcom_scm/parameters/gf_capture_mode
D=/sys/class/drm/card0-DSI-1/dpms; t0=$(date +%s%N)
if [ "$(cat $D)" != On ]; then
 su "$WU" -s /bin/sh -c "DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$WUID/bus gdbus call --session --dest org.gnome.Mutter.DisplayConfig --object-path /org/gnome/Mutter/DisplayConfig --method org.freedesktop.DBus.Properties.Set org.gnome.Mutter.DisplayConfig PowerSaveMode '<0>'" >/dev/null 2>&1 || true
 i=0; until [ "$(cat $D)" = On ] || [ $i -ge 60 ]; do sleep 0.05; i=$((i+1)); done
 [ "$(cat $D)" = On ] || { echo SCREEN_NOT_ON; exit 22; }
 echo "SCREEN_ON_AFTER_MS $(( ($(date +%s%N)-t0)/1000000 ))"
fi
su "$WU" -s /bin/sh -c "XDG_RUNTIME_DIR=/run/user/$WUID WAYLAND_DISPLAY=wayland-0 exec python3 -u /usr/local/share/gk-chain/circle_overlay.py $((T+15))" > /run/gk-overlay.log 2>&1 & ov=$!
i=0; until grep -q CIRCLE_SHOWN /run/gk-overlay.log; do i=$((i+1)); [ $i -lt 50 ] || { echo CIRCLE_NOT_SHOWN; cat /run/gk-overlay.log; exit 21; }; sleep 0.1; done
rc=0; timeout -k 2 $((T+12)) /opt/gk-chain/enroll/gkverify "$T" > $LOG 2>&1 || rc=$?
grep -E "SCREEN|READY_AFTER_MS|MATCH|STUDY|RESULT|ERROR|FAIL" $LOG || true
exit $rc
