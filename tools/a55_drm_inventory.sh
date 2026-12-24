#!/system/bin/sh
# Read-only Galaxy A55 SGPU/DRM inventory. No ioctls, writes, chmod, or module changes.
set +e
section() { printf '\n===== %s =====\n' "$1"; }
section "IDENTITY"
getprop ro.product.model
getprop ro.build.fingerprint
uname -a
id
section "DRM SYSFS"
for n in /sys/class/drm/card0 /sys/class/drm/renderD128 /sys/class/drm/card1 /sys/class/drm/renderD129; do
  echo "-- $n"
  ls -ld "$n" 2>&1
  [ -e "$n/dev" ] && { printf 'dev='; cat "$n/dev"; }
  [ -e "$n/uevent" ] && cat "$n/uevent"
  [ -L "$n/device/driver" ] && readlink -f "$n/device/driver"
  [ -L "$n/device" ] && readlink -f "$n/device"
done
section "DEVICE NODES"
for n in /dev/dri /dev/dri/* /dev/char/*; do
  [ -e "$n" ] || [ -L "$n" ] || continue
  ls -lZ "$n" 2>&1
done
section "SYSFS DEV LINKS"
for mm in $(for n in /sys/class/drm/card0/dev /sys/class/drm/renderD128/dev /sys/class/drm/card1/dev /sys/class/drm/renderD129/dev; do [ -r "$n" ] && cat "$n"; done); do
  echo "-- major:minor $mm"
  ls -l "/sys/dev/char/$mm" "/dev/char/$mm" 2>&1
done
section "SGPU DEVICE"
GPU=/sys/devices/platform/10e00000.sgpu
ls -ld "$GPU" "$GPU/drm" "$GPU/devfreq" 2>&1
for f in "$GPU/uevent" "$GPU/of_node/compatible" "$GPU/firmware_version" "$GPU/devfreq/cur_freq" "$GPU/devfreq/min_freq" "$GPU/devfreq/max_freq" "$GPU/devfreq/governor"; do
  if [ -r "$f" ]; then echo "-- $f"; cat "$f"; fi
done
section "MOUNT AND SECURITY CONTEXT"
grep -E ' /dev | /sys | / ' /proc/mounts 2>/dev/null
getenforce 2>&1
ls -ldZ /dev /dev/dri /sys/class/drm 2>&1
section "SGPU MODULE"
grep -w sgpu /proc/modules 2>/dev/null
ls -la /sys/module/sgpu/parameters 2>&1
section "END"
echo "READ_ONLY=1"
