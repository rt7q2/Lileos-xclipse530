#!/system/bin/sh
# Read-only capture of DRM sysfs identity, debugfs mount state, and relevant SGPU logs.
# Does not mount filesystems, read registers, or submit GPU work.
set -u

if [ "$(id -u)" -ne 0 ]; then
    echo "ERROR=ROOT_REQUIRED"
    exit 2
fi

echo "MODE=READ_ONLY_SGPU_STATUS"
echo "=== DEBUGFS MOUNTS ==="
grep -w debugfs /proc/mounts 2>/dev/null || echo "DEBUGFS_MOUNT=NOT_LISTED"

echo "=== DRM SYSFS ==="
found=0
for node in /sys/class/drm/renderD* /sys/class/drm/card[0-9]*; do
    [ -e "$node" ] || continue
    found=1
    echo "NODE=$node"
    [ -r "$node/dev" ] && { IFS= read -r v < "$node/dev"; echo "DEV=$v"; }
    [ -r "$node/uevent" ] && { echo "UEVENT_BEGIN"; cat "$node/uevent"; echo "UEVENT_END"; }
    [ -L "$node/device/driver" ] && echo "DRIVER=$(basename "$(readlink "$node/device/driver")")"
    [ -r "$node/device/uevent" ] && { echo "DEVICE_UEVENT_BEGIN"; cat "$node/device/uevent"; echo "DEVICE_UEVENT_END"; }
done
[ "$found" -eq 1 ] || echo "DRM_SYSFS_NODES=NONE_VISIBLE"

echo "=== TARGETED RING / IB FAILURE LOGS (NO TAIL TRUNCATION) ==="
if command -v dmesg >/dev/null 2>&1; then
    dmesg 2>&1 | grep -Ei 'IB test failed|ring .*test failed|ring test on .*succeeded|ib test on .*succeeded|failed to (init|map|resume).*?(ring|queue|MEC|GFX)|queue.*(failed|error)|scheduler.*(failed|error)|sched.*(failed|error)' || echo "TARGETED_RING_LOGS=NO_MATCH"
else
    echo "DMESG=UNAVAILABLE"
fi
echo "=== BOOT / UPTIME ==="
cat /proc/uptime 2>/dev/null || true
echo "=== ANDROID KERNEL LOG BUFFER (TARGETED) ==="
if command -v logcat >/dev/null 2>&1; then
    logcat -b kernel -d 2>&1 | grep -Ei 'IB test failed|ring .*test failed|ring test on .*succeeded|ib test on .*succeeded|failed to (init|map|resume).*?(ring|queue|MEC|GFX)|queue.*(failed|error)|scheduler.*(failed|error)|sched.*(failed|error)' || echo "LOGCAT_KERNEL_TARGETED=NO_MATCH_OR_UNAVAILABLE"
else
    echo "LOGCAT=UNAVAILABLE"
fi
echo "=== PERSISTENT KERNEL LOGS ==="
if [ -d /sys/fs/pstore ]; then
    found_pstore=0
    for f in /sys/fs/pstore/*; do
        [ -f "$f" ] || continue
        found_pstore=1
        echo "PSTORE_FILE=$(basename "$f")"
        grep -Ei 'IB test failed|ring .*test failed|ring test on .*succeeded|ib test on .*succeeded|failed to (init|map|resume).*?(ring|queue|MEC|GFX)|queue.*(failed|error)|scheduler.*(failed|error)|sched.*(failed|error)' "$f" 2>/dev/null || true
    done
    [ "$found_pstore" -eq 1 ] || echo "PSTORE_FILES=NONE"
else
    echo "PSTORE=NOT_PRESENT"
fi
if [ -r /proc/last_kmsg ]; then
    echo "LAST_KMSG_TARGETED_BEGIN"
    grep -Ei 'IB test failed|ring .*test failed|ring test on .*succeeded|ib test on .*succeeded|failed to (init|map|resume).*?(ring|queue|MEC|GFX)|queue.*(failed|error)|scheduler.*(failed|error)|sched.*(failed|error)' /proc/last_kmsg || true
    echo "LAST_KMSG_TARGETED_END"
else
    echo "LAST_KMSG=NOT_READABLE_OR_NOT_PRESENT"
fi
echo "=== DEBUGFS CONFIG (IF EXPOSED) ==="
if [ -r /proc/config.gz ] && command -v zcat >/dev/null 2>&1; then
    zcat /proc/config.gz 2>/dev/null | grep -E '^CONFIG_DEBUG_FS=' || echo "CONFIG_DEBUG_FS=NOT_EXPOSED"
else
    echo "KERNEL_CONFIG=NOT_EXPOSED"
fi
echo "MODE_END=READ_ONLY"
