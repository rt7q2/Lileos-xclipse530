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

echo "=== RELEVANT KERNEL LOGS (LAST 120 MATCHES) ==="
if command -v dmesg >/dev/null 2>&1; then
    dmesg 2>&1 | grep -Ei 'sgpu|amdgpu|ring test|ib test|scheduler|sched.*(fail|error)|compute.*(ring|queue)|gfx.*(ring|queue)|pio.*(map|queue)|failed.*(ring|queue|mec|gfx)' | tail -n 120 || true
else
    echo "DMESG=UNAVAILABLE"
fi
echo "MODE_END=READ_ONLY"
