/*
 * Bounded AMDGPU context + GPUVM mapping lifecycle probe for Galaxy A55.
 *
 * Creates one 4 KiB GTT BO, allocates and frees one DRM context, maps then
 * unmaps the BO in the process GPU virtual address space, and closes the BO.
 * It does NOT submit commands, execute shaders, mmap memory, read registers,
 * or write persistent files.
 *
 * The VA is selected from the A55 read-only preflight range:
 *   VA offset 0x08000000, alignment 4096.
 * This is an ABI/lifecycle probe, not a rendering test.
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

struct drm_gem_close_local { uint32_t handle, pad; };

union drm_amdgpu_gem_create_local {
    struct { uint64_t bo_size, alignment, domains, domain_flags; } in;
    struct { uint32_t handle, pad; } out;
};

struct drm_amdgpu_ctx_in_local {
    uint32_t op, flags, ctx_id;
    int32_t priority;
};
union drm_amdgpu_ctx_local {
    struct drm_amdgpu_ctx_in_local in;
    union { struct { uint32_t ctx_id, pad; } alloc; uint8_t raw[16]; } out;
};

struct drm_amdgpu_gem_va_local {
    uint32_t handle, pad, operation, flags;
    uint64_t va_address, offset_in_bo, map_size;
};

#define DRM_COMMAND_BASE_LOCAL 0x40
#define DRM_IOCTL_GEM_CLOSE_LOCAL \
    _IOW('d', 0x09, struct drm_gem_close_local)
#define DRM_IOCTL_AMDGPU_GEM_CREATE_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x00, union drm_amdgpu_gem_create_local)
#define DRM_IOCTL_AMDGPU_CTX_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x02, union drm_amdgpu_ctx_local)
#define DRM_IOCTL_AMDGPU_GEM_VA_LOCAL \
    _IOW('d', DRM_COMMAND_BASE_LOCAL + 0x08, struct drm_amdgpu_gem_va_local)

#define AMDGPU_GEM_DOMAIN_GTT_LOCAL (1ULL << 1)
#define AMDGPU_CTX_OP_ALLOC_CTX_LOCAL 1
#define AMDGPU_CTX_OP_FREE_CTX_LOCAL 2
#define AMDGPU_VA_OP_MAP_LOCAL 1
#define AMDGPU_VA_OP_UNMAP_LOCAL 2
#define AMDGPU_VM_PAGE_READABLE_LOCAL (1U << 1)
#define AMDGPU_VM_PAGE_WRITEABLE_LOCAL (1U << 2)
#define BO_SIZE 4096ULL
#define BO_ALIGN 4096ULL
#define A55_TEST_VA UINT64_C(0x08010000)

_Static_assert(sizeof(struct drm_gem_close_local) == 8, "GEM close ABI");
_Static_assert(sizeof(union drm_amdgpu_gem_create_local) == 32, "GEM create ABI");
_Static_assert(sizeof(union drm_amdgpu_ctx_local) == 16, "context ABI");
_Static_assert(sizeof(struct drm_amdgpu_gem_va_local) == 40, "GEM VA ABI");

static int close_bo(int fd, uint32_t handle)
{
    struct drm_gem_close_local c = { .handle = handle, .pad = 0 };
    return ioctl(fd, DRM_IOCTL_GEM_CLOSE_LOCAL, &c);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        printf("OPEN=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return 2;
    }
    puts("OPEN=PASS");

    union drm_amdgpu_gem_create_local gem;
    memset(&gem, 0, sizeof(gem));
    gem.in.bo_size = BO_SIZE;
    gem.in.alignment = BO_ALIGN;
    gem.in.domains = AMDGPU_GEM_DOMAIN_GTT_LOCAL;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_CREATE_LOCAL, &gem) < 0) {
        printf("GTT_GEM_CREATE=FAIL errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        return 3;
    }
    uint32_t handle = gem.out.handle;
    printf("GTT_GEM_CREATE=PASS handle=%u size=%" PRIu64 "\n",
           handle, (uint64_t)BO_SIZE);

    int result = 0;
    uint32_t ctx_id = 0;
    union drm_amdgpu_ctx_local ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.in.op = AMDGPU_CTX_OP_ALLOC_CTX_LOCAL;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_CTX_LOCAL, &ctx) < 0) {
        printf("CTX_CREATE=FAIL errno=%d (%s)\n", errno, strerror(errno));
        result = 4;
        goto cleanup;
    }
    ctx_id = ctx.out.alloc.ctx_id;
    printf("CTX_CREATE=PASS id=%u\n", ctx_id);

    struct drm_amdgpu_gem_va_local va = {
        .handle = handle,
        .operation = AMDGPU_VA_OP_MAP_LOCAL,
        .flags = AMDGPU_VM_PAGE_READABLE_LOCAL | AMDGPU_VM_PAGE_WRITEABLE_LOCAL,
        .va_address = A55_TEST_VA,
        .offset_in_bo = 0,
        .map_size = BO_SIZE
    };
    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_VA_LOCAL, &va) < 0) {
        printf("GPU_VA_MAP=FAIL errno=%d (%s)\n", errno, strerror(errno));
        result = 5;
    } else {
        printf("GPU_VA_MAP=PASS va=0x%" PRIx64 " size=%" PRIu64 "\n",
               (uint64_t)A55_TEST_VA, (uint64_t)BO_SIZE);
        va.operation = AMDGPU_VA_OP_UNMAP_LOCAL;
        va.flags = 0;
        if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_VA_LOCAL, &va) < 0) {
            printf("GPU_VA_UNMAP=FAIL errno=%d (%s)\n", errno, strerror(errno));
            result = 6;
        } else {
            puts("GPU_VA_UNMAP=PASS");
        }
    }

    if (ctx_id) {
        memset(&ctx, 0, sizeof(ctx));
        ctx.in.op = AMDGPU_CTX_OP_FREE_CTX_LOCAL;
        ctx.in.ctx_id = ctx_id;
        if (ioctl(fd, DRM_IOCTL_AMDGPU_CTX_LOCAL, &ctx) < 0) {
            printf("CTX_DESTROY=FAIL errno=%d (%s) id=%u\n",
                   errno, strerror(errno), ctx_id);
            if (!result) result = 7;
        } else {
            puts("CTX_DESTROY=PASS");
        }
    }

cleanup:
    if (close_bo(fd, handle) < 0) {
        printf("GEM_CLOSE=FAIL errno=%d (%s) handle=%u\n",
               errno, strerror(errno), handle);
        if (!result) result = 8;
    } else {
        puts("GEM_CLOSE=PASS");
    }
    close(fd);
    puts("GPU_SUBMISSION=NOT_TESTED");
    puts("SHADER_EXECUTION=NOT_TESTED");
    puts("MODE=ONE_4K_GTT_BO_CONTEXT_AND_GPUVA_LIFECYCLE");
    return result;
}
