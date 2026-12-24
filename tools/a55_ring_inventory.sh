#!/system/bin/sh
# Read-only inventory of AMDGPU debugfs ring filenames.
# Does not open ring files or read ring contents, registers, or GPU memory.
set -eu

if [ "$(id -u)" -ne 0 ]; then
    echo "ERROR=ROOT_REQUIRED"
    echo "Run: su -c \"\$HOME/a55-ring-inventory.sh\""
    exit 2
fi

echo "MODE=READ_ONLY_DEBUGFS_DIRECTORY_INVENTORY"
found=0

for root in /sys/kernel/debug/dri /d/sys/kernel/debug/dri; do
    [ -d "$root" ] || continue
    for dev in "$root"/*; do
        [ -d "$dev" ] || continue
        echo "DEBUGFS_DEVICE=$dev"
        if [ -r "$dev/name" ]; then
            IFS= read -r name < "$dev/name" || true
            echo "DRM_NAME=$name"
        fi
        for ring in "$dev"/amdgpu_ring_*; do
            [ -f "$ring" ] || continue
            found=1
            echo "RING_FILE=$(basename "$ring")"
        done
        if [ -f "$dev/amdgpu_fence_info" ]; then
            echo "FENCE_INFO_FILE=AVAILABLE"
        else
            echo "FENCE_INFO_FILE=UNAVAILABLE"
        fi
    done
done

if [ "$found" -eq 0 ]; then
    echo "RING_FILES=NONE_VISIBLE"
    echo "NOTE=debugfs may be unmounted, restricted, or this kernel may omit CONFIG_DEBUG_FS"
else
    echo "RING_FILES=FOUND"
fi
