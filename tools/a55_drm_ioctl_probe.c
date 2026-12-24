/*
 * Read-only DRM / AMDGPU UAPI probe for Samsung Galaxy A55 (SM-A556E).
 *
 * Uses only query ioctls:
 *   DRM_IOCTL_VERSION
 *   DRM_IOCTL_GET_CAP(DRM_CAP_PRIME)
 *   DRM_IOCTL_AMDGPU_INFO(AMDGPU_INFO_DEV_INFO)
 *
 * It does NOT allocate GEM objects, map GPU memory, create contexts,
 * submit command buffers, read registers, or change device state.
 *
 * ABI definitions follow the Linux kernel UAPI:
 * include/uapi/drm/drm.h and include/uapi/drm/amdgpu_drm.h.
 */
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct drm_version_local {
    int version_major;
    int version_minor;
    int version_patchlevel;
    size_t name_len;
    char *name;
    size_t date_len;
    char *date;
    size_t desc_len;
    char *desc;
};

struct drm_get_cap_local {
    uint64_t capability;
    uint64_t value;
};

struct drm_amdgpu_info_local {
    uint64_t return_pointer;
    uint32_t return_size;
    uint32_t query;
    union {
        struct { uint32_t id, pad; } mode_crtc;
        struct { uint32_t type, ip_instance; } query_hw_ip;
        uint8_t raw[16];
    } arg;
};

#define DRM_IOCTL_VERSION_LOCAL \
    _IOWR('d', 0x00, struct drm_version_local)
#define DRM_IOCTL_GET_CAP_LOCAL \
    _IOWR('d', 0x0c, struct drm_get_cap_local)
#define DRM_CAP_PRIME_LOCAL 0x5
#define DRM_COMMAND_BASE_LOCAL 0x40
#define DRM_AMDGPU_INFO_LOCAL 0x05
#define AMDGPU_INFO_DEV_INFO_LOCAL 0x16
#define DRM_IOCTL_AMDGPU_INFO_LOCAL \
    _IOW('d', DRM_COMMAND_BASE_LOCAL + DRM_AMDGPU_INFO_LOCAL, \
         struct drm_amdgpu_info_local)

static void print_error(const char *what) {
    printf("%s=FAIL errno=%d (%s)\n", what, errno, strerror(errno));
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        print_error("OPEN_RENDER_NODE");
        return 2;
    }

    printf("DEVICE=%s\n", path);
    printf("OPEN_RENDER_NODE=PASS\n");

    char name[128] = {0}, date[64] = {0}, desc[256] = {0};
    struct drm_version_local ver;
    memset(&ver, 0, sizeof(ver));
    ver.name_len = sizeof(name) - 1;
    ver.name = name;
    ver.date_len = sizeof(date) - 1;
    ver.date = date;
    ver.desc_len = sizeof(desc) - 1;
    ver.desc = desc;

    if (ioctl(fd, DRM_IOCTL_VERSION_LOCAL, &ver) == 0) {
        printf("DRM_IOCTL_VERSION=PASS\n");
        printf("DRIVER_NAME=%s\n", name);
        printf("DRIVER_VERSION=%d.%d.%d\n",
               ver.version_major, ver.version_minor, ver.version_patchlevel);
        printf("DRIVER_DATE=%s\n", date);
        printf("DRIVER_DESC=%s\n", desc);
    } else {
        print_error("DRM_IOCTL_VERSION");
    }

    struct drm_get_cap_local cap;
    memset(&cap, 0, sizeof(cap));
    cap.capability = DRM_CAP_PRIME_LOCAL;
    if (ioctl(fd, DRM_IOCTL_GET_CAP_LOCAL, &cap) == 0) {
        printf("DRM_CAP_PRIME=PASS value=0x%" PRIx64 "\n", cap.value);
        printf("PRIME_IMPORT=%s\n", (cap.value & 1) ? "yes" : "no");
        printf("PRIME_EXPORT=%s\n", (cap.value & 2) ? "yes" : "no");
    } else {
        print_error("DRM_CAP_PRIME");
    }

    /*
     * The kernel writes at most return_size bytes. The first fields of
     * drm_amdgpu_info_device are stable across the target 6.1 UAPI.
     */
    union {
        uint64_t align;
        uint8_t bytes[256];
    } result;
    memset(&result, 0, sizeof(result));

    struct drm_amdgpu_info_local info;
    memset(&info, 0, sizeof(info));
    info.return_pointer = (uint64_t)(uintptr_t)result.bytes;
    info.return_size = sizeof(result.bytes);
    info.query = AMDGPU_INFO_DEV_INFO_LOCAL;

    if (ioctl(fd, DRM_IOCTL_AMDGPU_INFO_LOCAL, &info) == 0) {
        uint32_t fields[8];
        memcpy(fields, result.bytes, sizeof(fields));
        uint64_t max_sclk = 0, max_mclk = 0;
        memcpy(&max_sclk, result.bytes + 32, sizeof(max_sclk));
        memcpy(&max_mclk, result.bytes + 40, sizeof(max_mclk));
        uint32_t cu_count = 0;
        memcpy(&cu_count, result.bytes + 48, sizeof(cu_count));

        printf("AMDGPU_INFO_DEV_INFO=PASS\n");
        printf("DEVICE_ID=0x%04x\n", fields[0]);
        printf("CHIP_REV=%u\n", fields[1]);
        printf("EXTERNAL_REV=%u\n", fields[2]);
        printf("PCI_REV=%u\n", fields[3]);
        printf("AMDGPU_FAMILY_ID=%u\n", fields[4]);
        printf("SHADER_ENGINES=%u\n", fields[5]);
        printf("SHADER_ARRAYS_PER_ENGINE=%u\n", fields[6]);
        printf("GPU_COUNTER_FREQ_KHZ=%u\n", fields[7]);
        printf("MAX_ENGINE_CLOCK_KHZ=%" PRIu64 "\n", max_sclk);
        printf("MAX_MEMORY_CLOCK_KHZ=%" PRIu64 "\n", max_mclk);
        printf("ACTIVE_CU_COUNT=%u\n", cu_count);
    } else {
        print_error("AMDGPU_INFO_DEV_INFO");
    }

    close(fd);
    puts("PROBE_MODE=READ_ONLY");
    return 0;
}
