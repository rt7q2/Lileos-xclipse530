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
echo "=== DEBUGFS CONFIG (IF EXPOSED) ==="
if [ -r /proc/config.gz ] && command -v zcat >/dev/null 2>&1; then
    zcat /proc/config.gz 2>/dev/null | grep -E '^CONFIG_DEBUG_FS=' || echo "CONFIG_DEBUG_FS=NOT_EXPOSED"
else
    echo "KERNEL_CONFIG=NOT_EXPOSED"
fi
echo "MODE_END=READ_ONLY"
