/*
 * Minimal, bounded AMDGPU GTT GEM lifecycle probe for Samsung Galaxy A55.
 *
 * Performs exactly one 4 KiB GTT buffer-object create followed by GEM_CLOSE.
 * It does not mmap the object, bind a GPU VA, create a context, submit work,
 * touch registers, or write to the filesystem. The object is always closed
 * after a successful create, including when later reporting fails.
 *
 * UAPI layouts/ioctl numbers are from Linux DRM UAPI:
 * include/uapi/drm/drm.h and include/uapi/drm/amdgpu_drm.h.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct drm_gem_close_local {
    uint32_t handle;
    uint32_t pad;
};

union drm_amdgpu_gem_create_local {
    struct {
        uint64_t bo_size;
        uint64_t alignment;
        uint64_t domains;
        uint64_t domain_flags;
    } in;
    struct {
        uint32_t handle;
        uint32_t pad;
    } out;
};

#define DRM_IOCTL_GEM_CLOSE_LOCAL \
    _IOW('d', 0x09, struct drm_gem_close_local)
#define DRM_COMMAND_BASE_LOCAL 0x40
#define DRM_AMDGPU_GEM_CREATE_LOCAL 0x00
#define DRM_IOCTL_AMDGPU_GEM_CREATE_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + DRM_AMDGPU_GEM_CREATE_LOCAL, \
          union drm_amdgpu_gem_create_local)

/* AMDGPU_GEM_DOMAIN_GTT from the Linux AMDGPU UAPI. */
#define AMDGPU_GEM_DOMAIN_GTT_LOCAL (1ULL << 1)
#define PROBE_BO_SIZE 4096ULL
#define PROBE_ALIGNMENT 4096ULL

_Static_assert(sizeof(struct drm_gem_close_local) == 8, "gem_close ABI");
_Static_assert(sizeof(union drm_amdgpu_gem_create_local) == 32,
               "amdgpu_gem_create ABI");

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        printf("OPEN=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return 2;
    }

    printf("DEVICE=%s\nOPEN=PASS\n", path);
    union drm_amdgpu_gem_create_local create;
    memset(&create, 0, sizeof(create));
    create.in.bo_size = PROBE_BO_SIZE;
    create.in.alignment = PROBE_ALIGNMENT;
    create.in.domains = AMDGPU_GEM_DOMAIN_GTT_LOCAL;
    create.in.domain_flags = 0;

    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_CREATE_LOCAL, &create) < 0) {
        printf("GTT_GEM_CREATE=FAIL errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        puts("GEM_CLOSE=NOT_NEEDED");
        puts("GPU_VA_BIND=NOT_TESTED");
        puts("GPU_SUBMISSION=NOT_TESTED");
        return 1;
    }

    const uint32_t handle = create.out.handle;
    printf("GTT_GEM_CREATE=PASS handle=%u size=%" PRIu64
           " alignment=%" PRIu64 "\n",
           handle, (uint64_t)PROBE_BO_SIZE, (uint64_t)PROBE_ALIGNMENT);

    struct drm_gem_close_local close_args = {.handle = handle, .pad = 0};
    int close_rc = ioctl(fd, DRM_IOCTL_GEM_CLOSE_LOCAL, &close_args);
    if (close_rc < 0)
        printf("GEM_CLOSE=FAIL errno=%d (%s) handle=%u\n",
               errno, strerror(errno), handle);
    else
        puts("GEM_CLOSE=PASS");

    close(fd);
    puts("MODE=ONE_4K_GTT_OBJECT_CREATE_AND_CLOSE");
    puts("GPU_VA_BIND=NOT_TESTED");
    puts("GPU_SUBMISSION=NOT_TESTED");
    return close_rc == 0 ? 0 : 1;
}
