#!/bin/sh
# Experimental OnePlus 6T Gatekeeper chain (30/11/2026).
# ssd = REAL PARTITION (since 30/11 13:35; backup ssd-real-backup.bin on the computer and /var/lib/gk-chain on the phone).
# Registry on the private gkdiag-hwbinder channel, not on Waydroid's one.
set -eu
K=/opt/gk-chain; S=/run/gk-chain; R=$S/root
mkdir -p $S/scratch $R; chmod 700 $S; rm -f $S/scratch/*
mount -t tmpfs -o mode=0755,size=32m tmpfs $R
cd $R; mkdir -p stock-s stock-v apex/com.android.runtime extras proc sys scratch dev
cp -a $K/adapter $K/gk $K/bin $K/lib $R/
mount -t ext4 -o ro,noload,nosuid,nodev "$(readlink -f /dev/disk/by-partlabel/system_a)" stock-s
mount -t ext4 -o ro,noload,nosuid,nodev "$(readlink -f /dev/disk/by-partlabel/vendor_a)" stock-v
if [ -d stock-s/system/bin ]; then ln -s /stock-s/system system; Sy=stock-s/system; else ln -s /stock-s system; Sy=stock-s; fi
ln -s /stock-v vendor
mount --bind $S/scratch scratch
mkdir -p /var/lib/gk-chain/goodix-store gfstore; chmod 700 /var/lib/gk-chain/goodix-store; mount --bind /var/lib/gk-chain/goodix-store gfstore
unzip -p $Sy/apex/com.android.runtime.apex apex_payload.img > $S/scratch/runtime.img
mount -t ext4 -o loop,ro,noload,nodev $S/scratch/runtime.img apex/com.android.runtime
for a in $Sy/apex/*art*.apex $Sy/apex/*i18n*.apex; do
  [ -f "$a" ] || continue
  unzip -p "$a" apex_payload.img > $S/scratch/extra.img || continue
  mount -t ext4 -o loop,ro,noload,nodev $S/scratch/extra.img extras || continue
  [ -f extras/lib64/libandroidicu.so ] && break
  umount extras
done
[ -f extras/lib64/libandroidicu.so ]
mount --bind /proc proc; mount --bind /sys sys
mount -t tmpfs -o mode=0755,size=1m tmpfs dev
nd(){ n=$(cat "$1"); mknod "dev/$2" c "${n%:*}" "${n#*:}"; }
for x in null zero random urandom kmsg; do nd /sys/class/mem/$x/dev $x; done
chmod 666 dev/null dev/zero dev/random dev/urandom
for x in tee0 teepriv0; do nd /sys/class/tee/$x/dev $x; done
nd /sys/class/misc/binder/dev binder
nd /sys/class/misc/gkdiag-hwbinder/dev hwbinder
chgrp 1000 dev/binder dev/hwbinder; chmod 660 dev/binder dev/hwbinder
grep -q '^sg ' /proc/modules || insmod $K/sg.ko
sleep 1
for d in /sys/class/scsi_generic/sg*; do nd $d/dev ${d##*/}; done
mkdir dev/bsg; for d in /sys/class/bsg/*; do nd $d/dev "bsg/${d##*/}"; done
chown 1000:1000 "dev/bsg/0:0:0:49476"; chmod 600 "dev/bsg/0:0:0:49476"   # qseecomd (uid 1000) must open the RPMB LUN via bsg
u=$(readlink -f /sys/class/scsi_device/0:0:0:49476/device); c=''
while [ "$u" != / ] && [ -n "$u" ]; do
  case "${u##*/}" in *ufshc*|*ufs*) [ ! -d "$u/geometry_descriptor" ] || { c=$u; break; };; esac
  u=${u%/*}
done
[ -n "$c" ]
mkdir dev/block; ln -s "$c" dev/block/bootdevice
mkdir -p dev/disk/by-partlabel; sp=$(readlink -f /dev/disk/by-partlabel/ssd); n=$(cat /sys/class/block/${sp##*/}/dev); mknod dev/ssd b "${n%:*}" "${n#*:}"; chown 1000:1000 dev/ssd; chmod 600 dev/ssd; ln -s /dev/ssd dev/disk/by-partlabel/ssd
echo "GKCHAIN_SSD=REAL ${sp##*/}"
echo "GKCHAIN_ROOT_READY controller=${c##*/}"
B=/apex/com.android.runtime
exec chroot $R /bin/busybox env -i PATH=/system/bin \
 LD_PRELOAD=/adapter/thread.so:/adapter/watch.so:/adapter/observe.so:$B/lib64/bionic/libc.so \
 LD_LIBRARY_PATH=/extras/lib64:$B/lib64:/vendor/lib64:/system/lib64:$B/lib64/bionic \
 /adapter/client $B/bin/linker64 /vendor/bin/qseecomd
