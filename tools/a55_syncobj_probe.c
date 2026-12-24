/*
 * Non-GPU syncobj ABI probe for the Samsung A55 AMDGPU-compatible DRM node.
 *
 * Exercises temporary binary and timeline syncobjs through host-side DRM
 * ioctls only. It does NOT allocate GEM buffers, create GPU VMs/contexts,
 * read MMIO registers, submit command buffers, or execute shaders.
 *
 * UAPI layouts and ioctl numbers are from Linux include/uapi/drm/drm.h.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define DRM_SYNCOBJ_CREATE_SIGNALED (1u << 0)
#define DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL (1u << 0)

struct drm_syncobj_create {
    uint32_t handle;
    uint32_t flags;
};

struct drm_syncobj_destroy {
    uint32_t handle;
    uint32_t pad;
};

struct drm_syncobj_array {
    uint64_t handles;
    uint32_t count_handles;
    uint32_t pad;
};

struct drm_syncobj_wait {
    uint64_t handles;
    int64_t timeout_nsec;
    uint32_t count_handles;
    uint32_t flags;
    uint32_t first_signaled;
    uint32_t pad;
};

struct drm_syncobj_timeline_wait {
    uint64_t handles;
    uint64_t points;
    int64_t timeout_nsec;
    uint32_t count_handles;
    uint32_t flags;
    uint32_t first_signaled;
    uint32_t pad;
};

struct drm_syncobj_timeline_array {
    uint64_t handles;
    uint64_t points;
    uint32_t count_handles;
    uint32_t flags;
};

#define DRM_IOWR(nr, type) _IOWR('d', nr, type)
#define DRM_IOCTL_SYNCOBJ_CREATE DRM_IOWR(0xBF, struct drm_syncobj_create)
#define DRM_IOCTL_SYNCOBJ_DESTROY DRM_IOWR(0xC0, struct drm_syncobj_destroy)
#define DRM_IOCTL_SYNCOBJ_WAIT DRM_IOWR(0xC3, struct drm_syncobj_wait)
#define DRM_IOCTL_SYNCOBJ_SIGNAL DRM_IOWR(0xC5, struct drm_syncobj_array)
#define DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT DRM_IOWR(0xCA, struct drm_syncobj_timeline_wait)
#define DRM_IOCTL_SYNCOBJ_TIMELINE_SIGNAL DRM_IOWR(0xCD, struct drm_syncobj_timeline_array)

_Static_assert(sizeof(struct drm_syncobj_create) == 8, "syncobj_create ABI");
_Static_assert(sizeof(struct drm_syncobj_destroy) == 8, "syncobj_destroy ABI");
_Static_assert(sizeof(struct drm_syncobj_array) == 16, "syncobj_array ABI");
_Static_assert(sizeof(struct drm_syncobj_wait) == 32, "syncobj_wait ABI");
_Static_assert(sizeof(struct drm_syncobj_timeline_wait) == 40, "timeline_wait ABI");
_Static_assert(sizeof(struct drm_syncobj_timeline_array) == 24, "timeline_array ABI");

static int64_t deadline_after_ms(int64_t ms)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0)
        return -1;
    return (int64_t)ts.tv_sec * INT64_C(1000000000) +
           (int64_t)ts.tv_nsec + ms * INT64_C(1000000);
}

static int create_syncobj(int fd, uint32_t *handle)
{
    struct drm_syncobj_create args = {0};
    if (ioctl(fd, DRM_IOCTL_SYNCOBJ_CREATE, &args) < 0)
        return -1;
    *handle = args.handle;
    return 0;
}

static int destroy_syncobj(int fd, uint32_t handle)
{
    struct drm_syncobj_destroy args = {.handle = handle, .pad = 0};
    if (ioctl(fd, DRM_IOCTL_SYNCOBJ_DESTROY, &args) < 0) {
        printf("DESTROY_%u=FAIL errno=%d (%s)\n", handle, errno, strerror(errno));
        return -1;
    }
    printf("DESTROY_%u=PASS\n", handle);
    return 0;
}

static int test_binary_syncobj(int fd)
{
    uint32_t handle = 0;
    if (create_syncobj(fd, &handle) < 0) {
        printf("BINARY_CREATE=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return -1;
    }
    printf("BINARY_CREATE=PASS handle=%u\n", handle);

    uint32_t handle_ptr = handle;
    struct drm_syncobj_array signal = {
        .handles = (uint64_t)(uintptr_t)&handle_ptr,
        .count_handles = 1,
        .pad = 0,
    };
    if (ioctl(fd, DRM_IOCTL_SYNCOBJ_SIGNAL, &signal) < 0) {
        printf("BINARY_SIGNAL=FAIL errno=%d (%s)\n", errno, strerror(errno));
        destroy_syncobj(fd, handle);
        return -1;
    }
    puts("BINARY_SIGNAL=PASS");

    int64_t deadline = deadline_after_ms(3000);
    if (deadline < 0) {
        printf("CLOCK=FAIL errno=%d (%s)\n", errno, strerror(errno));
        destroy_syncobj(fd, handle);
        return -1;
    }
    struct drm_syncobj_wait wait = {
        .handles = (uint64_t)(uintptr_t)&handle_ptr,
        .timeout_nsec = deadline,
        .count_handles = 1,
        .flags = DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL,
        .first_signaled = 0,
        .pad = 0,
    };
    if (ioctl(fd, DRM_IOCTL_SYNCOBJ_WAIT, &wait) < 0) {
        printf("BINARY_WAIT=FAIL errno=%d (%s)\n", errno, strerror(errno));
        destroy_syncobj(fd, handle);
        return -1;
    }
    puts("BINARY_WAIT=PASS");
    return destroy_syncobj(fd, handle);
}

static int test_timeline_syncobj(int fd)
{
    uint32_t handle = 0;
    if (create_syncobj(fd, &handle) < 0) {
        printf("TIMELINE_CREATE=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return -1;
    }
    printf("TIMELINE_CREATE=PASS handle=%u\n", handle);

    uint32_t handle_value = handle;
    uint64_t point_value = 1;
    struct drm_syncobj_timeline_array signal = {
        .handles = (uint64_t)(uintptr_t)&handle_value,
        .points = (uint64_t)(uintptr_t)&point_value,
        .count_handles = 1,
        .flags = 0,
    };
    if (ioctl(fd, DRM_IOCTL_SYNCOBJ_TIMELINE_SIGNAL, &signal) < 0) {
        printf("TIMELINE_SIGNAL=FAIL errno=%d (%s)\n", errno, strerror(errno));
        destroy_syncobj(fd, handle);
        return -1;
    }
    puts("TIMELINE_SIGNAL=PASS point=1");

    int64_t deadline = deadline_after_ms(3000);
    if (deadline < 0) {
        printf("CLOCK=FAIL errno=%d (%s)\n", errno, strerror(errno));
        destroy_syncobj(fd, handle);
        return -1;
    }
    struct drm_syncobj_timeline_wait wait = {
        .handles = (uint64_t)(uintptr_t)&handle_value,
        .points = (uint64_t)(uintptr_t)&point_value,
        .timeout_nsec = deadline,
        .count_handles = 1,
        .flags = DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL,
        .first_signaled = 0,
        .pad = 0,
    };
    if (ioctl(fd, DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT, &wait) < 0) {
        printf("TIMELINE_WAIT=FAIL errno=%d (%s)\n", errno, strerror(errno));
        destroy_syncobj(fd, handle);
        return -1;
    }
    puts("TIMELINE_WAIT=PASS point=1");
    return destroy_syncobj(fd, handle);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        printf("OPEN=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return 2;
    }

    printf("DEVICE=%s\nOPEN=PASS\nMODE=HOST_SYNC_ONLY\n", path);
    int binary = test_binary_syncobj(fd);
    int timeline = test_timeline_syncobj(fd);
    close(fd);

    printf("BINARY_SYNC=%s\nTIMELINE_SYNC=%s\n",
           binary == 0 ? "PASS" : "FAIL",
           timeline == 0 ? "PASS" : "FAIL");
    puts("GPU_SUBMISSION=NOT_TESTED");
    return (binary == 0 && timeline == 0) ? 0 : 1;
}
