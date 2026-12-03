#!/bin/sh
# The sensor session needs one CONTIGUOUS 4 MB block (order 10) for TEE shared memory. If none is free: compact, then drop caches.
free_blocks(){ awk "{s+=\$NF} END{print s+0}" /proc/buddyinfo; }
[ "$(free_blocks)" -gt 0 ] && exit 0
echo 1 > /proc/sys/vm/compact_memory; [ "$(free_blocks)" -gt 0 ] && { echo MEMORY_COMPACTED; exit 0; }
sync; echo 3 > /proc/sys/vm/drop_caches; echo 1 > /proc/sys/vm/compact_memory
echo MEMORY_FREED blocks=$(free_blocks)
