/*
 * Read-only AMDGPU hardware-IP inventory for Samsung Galaxy A55.
 *
 * Queries only AMDGPU_INFO_HW_IP_COUNT and AMDGPU_INFO_HW_IP_INFO for
 * GFX, COMPUTE, and DMA. It does not allocate GEM objects, create contexts,
 * map GPU memory, read registers, submit command buffers, or change state.
 *
 * ABI layout follows Linux 6.1 include/uapi/drm/amdgpu_drm.h.
 */
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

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


struct drm_get_cap_local {
    uint64_t capability;
    uint64_t value;
};

#define DRM_IOCTL_GET_CAP_LOCAL \
    _IOWR('d', 0x0c, struct drm_get_cap_local)
#define DRM_CAP_SYNCOBJ_LOCAL 0x13
#define DRM_CAP_SYNCOBJ_TIMELINE_LOCAL 0x14

static void query_drm_cap(int fd, const char *name, uint64_t cap_id) {
    struct drm_get_cap_local cap;
    memset(&cap, 0, sizeof(cap));
    cap.capability = cap_id;
    if (ioctl(fd, DRM_IOCTL_GET_CAP_LOCAL, &cap) == 0)
        printf("%s=PASS value=%" PRIu64 "\n", name, cap.value);
    else
        printf("%s=FAIL errno=%d (%s)\n", name, errno, strerror(errno));
}

struct drm_amdgpu_info_hw_ip_local {
    uint32_t hw_ip_version_major;
    uint32_t hw_ip_version_minor;
    uint64_t capabilities_flags;
    uint32_t ib_start_alignment;
    uint32_t ib_size_alignment;
    uint32_t available_rings;
};

#define DRM_COMMAND_BASE_LOCAL 0x40
#define DRM_AMDGPU_INFO_LOCAL 0x05
#define AMDGPU_INFO_HW_IP_INFO_LOCAL 0x02
#define AMDGPU_INFO_HW_IP_COUNT_LOCAL 0x03
#define AMDGPU_HW_IP_GFX_LOCAL 0
#define AMDGPU_HW_IP_COMPUTE_LOCAL 1
#define AMDGPU_HW_IP_DMA_LOCAL 2
#define DRM_IOCTL_AMDGPU_INFO_LOCAL \
    _IOW('d', DRM_COMMAND_BASE_LOCAL + DRM_AMDGPU_INFO_LOCAL, \
         struct drm_amdgpu_info_local)

static int query_u32(int fd, uint32_t query, uint32_t type,
                     uint32_t *value) {
    struct drm_amdgpu_info_local req;
    memset(&req, 0, sizeof(req));
    *value = 0;
    req.return_pointer = (uint64_t)(uintptr_t)value;
    req.return_size = sizeof(*value);
    req.query = query;
    req.arg.query_hw_ip.type = type;
    req.arg.query_hw_ip.ip_instance = 0;
    return ioctl(fd, DRM_IOCTL_AMDGPU_INFO_LOCAL, &req);
}

static const char *ip_name(uint32_t type) {
    switch (type) {
    case AMDGPU_HW_IP_GFX_LOCAL: return "GFX";
    case AMDGPU_HW_IP_COMPUTE_LOCAL: return "COMPUTE";
    case AMDGPU_HW_IP_DMA_LOCAL: return "DMA";
    default: return "UNKNOWN";
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    const uint32_t types[] = {
        AMDGPU_HW_IP_GFX_LOCAL,
        AMDGPU_HW_IP_COMPUTE_LOCAL,
        AMDGPU_HW_IP_DMA_LOCAL
    };

    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        printf("OPEN=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return 2;
    }

    printf("DEVICE=%s\n", path);
    printf("OPEN=PASS\n");

    query_drm_cap(fd, "SYNCOBJ", DRM_CAP_SYNCOBJ_LOCAL);
    query_drm_cap(fd, "SYNCOBJ_TIMELINE", DRM_CAP_SYNCOBJ_TIMELINE_LOCAL);

    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
        uint32_t type = types[i];
        uint32_t count = 0;

        if (query_u32(fd, AMDGPU_INFO_HW_IP_COUNT_LOCAL, type, &count) < 0) {
            printf("%s_COUNT=FAIL errno=%d (%s)\n",
                   ip_name(type), errno, strerror(errno));
            continue;
        }

        printf("%s_COUNT=PASS value=%u\n", ip_name(type), count);
        if (count == 0)
            continue;

        struct drm_amdgpu_info_hw_ip_local hw;
        memset(&hw, 0, sizeof(hw));

        struct drm_amdgpu_info_local req;
        memset(&req, 0, sizeof(req));
        req.return_pointer = (uint64_t)(uintptr_t)&hw;
        req.return_size = sizeof(hw);
        req.query = AMDGPU_INFO_HW_IP_INFO_LOCAL;
        req.arg.query_hw_ip.type = type;
        req.arg.query_hw_ip.ip_instance = 0;

        if (ioctl(fd, DRM_IOCTL_AMDGPU_INFO_LOCAL, &req) < 0) {
            printf("%s_INFO=FAIL errno=%d (%s)\n",
                   ip_name(type), errno, strerror(errno));
            continue;
        }

        printf("%s_INFO=PASS\n", ip_name(type));
        printf("%s_VERSION=%u.%u\n", ip_name(type),
               hw.hw_ip_version_major, hw.hw_ip_version_minor);
        printf("%s_CAPS=0x%016" PRIx64 "\n",
               ip_name(type), hw.capabilities_flags);
        printf("%s_IB_START_ALIGNMENT=%u\n",
               ip_name(type), hw.ib_start_alignment);
        printf("%s_IB_SIZE_ALIGNMENT=%u\n",
               ip_name(type), hw.ib_size_alignment);
        printf("%s_AVAILABLE_RINGS=0x%08x\n",
               ip_name(type), hw.available_rings);
    }

    close(fd);
    puts("PROBE_MODE=READ_ONLY");
    return 0;
}
