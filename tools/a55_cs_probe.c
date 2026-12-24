/*
 * One-shot, bounded AMDGPU CS probe for Samsung Galaxy A55 / Xclipse 530.
 *
 * It creates one 4 KiB CPU-mappable GTT BO, one context and one BO list,
 * maps the BO executable/readable/writable, then submits exactly two IBs:
 *   1) one GFX CS that writes four fixed words into the same BO;
 *   2) one COMPUTE CS that writes four different fixed words into the BO.
 *
 * Both IBs use the PACKET3_WRITE_DATA memory-write form used by Samsung's
 * own gfx_v10_0_ring_test_ib() for both GFX and COMPUTE rings. No shader,
 * draw, dispatch, register write, or guessed packet is involved.
 *
 * Each IB is exactly 32 bytes (the A55 reports 32-byte IB alignment). The
 * user BO is the only BO in the residency list; each write target is inside
 * that same mapped BO. Each submission has a 10-second absolute monotonic
 * fence deadline. On a timeout after a successful CS ioctl, GPU resources
 * are deliberately left to DRM file-close cleanup rather than being unmapped
 * while a job might still be in flight.
 *
 * IMPORTANT: This is a real GPU submission, unlike the earlier lifecycle
 * probes. It does not execute shaders and does not prove RADV/Vulkan support.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

struct drm_gem_close_local {
    uint32_t handle;
    uint32_t pad;
};

struct drm_amdgpu_info_local {
    uint64_t return_pointer;
    uint32_t return_size;
    uint32_t query;
    union {
        struct { uint32_t type, ip_instance; } query_hw_ip;
        uint8_t raw[16];
    } arg;
};

struct drm_amdgpu_info_device_prefix_local {
    uint32_t device_id;
    uint32_t chip_rev;
    uint32_t external_rev;
    uint32_t pci_rev;
    uint32_t family;
};

struct drm_amdgpu_info_hw_ip_local {
    uint32_t hw_ip_version_major;
    uint32_t hw_ip_version_minor;
    uint64_t capabilities_flags;
    uint32_t ib_start_alignment;
    uint32_t ib_size_alignment;
    uint32_t available_rings;
    uint32_t ip_discovery_version;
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

union drm_amdgpu_gem_mmap_local {
    struct { uint32_t handle, pad; } in;
    struct { uint64_t addr_ptr; } out;
};

struct drm_amdgpu_ctx_in_local {
    uint32_t op, flags, ctx_id;
    int32_t priority;
};

union drm_amdgpu_ctx_local {
    struct drm_amdgpu_ctx_in_local in;
    union {
        struct { uint32_t ctx_id, pad; } alloc;
        uint8_t raw[16];
    } out;
};

struct drm_amdgpu_bo_list_entry_local {
    uint32_t bo_handle;
    uint32_t bo_priority;
};

struct drm_amdgpu_bo_list_in_local {
    uint32_t operation;
    uint32_t list_handle;
    uint32_t bo_number;
    uint32_t bo_info_size;
    uint64_t bo_info_ptr;
};

union drm_amdgpu_bo_list_local {
    struct drm_amdgpu_bo_list_in_local in;
    struct { uint32_t list_handle, pad; } out;
};

struct drm_amdgpu_gem_va_local {
    uint32_t handle, pad, operation, flags;
    uint64_t va_address;
    uint64_t offset_in_bo;
    uint64_t map_size;
};

struct drm_amdgpu_cs_chunk_local {
    uint32_t chunk_id;
    uint32_t length_dw;
    uint64_t chunk_data;
};

struct drm_amdgpu_cs_chunk_ib_local {
    uint32_t pad;
    uint32_t flags;
    uint64_t va_start;
    uint32_t ib_bytes;
    uint32_t ip_type;
    uint32_t ip_instance;
    uint32_t ring;
};

struct drm_amdgpu_cs_in_local {
    uint32_t ctx_id;
    uint32_t bo_list_handle;
    uint32_t num_chunks;
    uint32_t flags;
    uint64_t chunks;
};

union drm_amdgpu_cs_local {
    struct drm_amdgpu_cs_in_local in;
    struct { uint64_t handle; } out;
};

struct drm_amdgpu_wait_cs_in_local {
    uint64_t handle;
    uint64_t timeout;
    uint32_t ip_type;
    uint32_t ip_instance;
    uint32_t ring;
    uint32_t ctx_id;
};

union drm_amdgpu_wait_cs_local {
    struct drm_amdgpu_wait_cs_in_local in;
    struct { uint64_t status; } out;
};

#define DRM_COMMAND_BASE_LOCAL 0x40
#define DRM_IOCTL_AMDGPU_INFO_LOCAL \
    _IOW('d', DRM_COMMAND_BASE_LOCAL + 0x05, struct drm_amdgpu_info_local)
#define DRM_IOCTL_GEM_CLOSE_LOCAL \
    _IOW('d', 0x09, struct drm_gem_close_local)
#define DRM_IOCTL_AMDGPU_GEM_CREATE_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x00, union drm_amdgpu_gem_create_local)
#define DRM_IOCTL_AMDGPU_GEM_MMAP_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x01, union drm_amdgpu_gem_mmap_local)
#define DRM_IOCTL_AMDGPU_CTX_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x02, union drm_amdgpu_ctx_local)
#define DRM_IOCTL_AMDGPU_BO_LIST_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x03, union drm_amdgpu_bo_list_local)
#define DRM_IOCTL_AMDGPU_CS_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x04, union drm_amdgpu_cs_local)
#define DRM_IOCTL_AMDGPU_GEM_VA_LOCAL \
    _IOW('d', DRM_COMMAND_BASE_LOCAL + 0x08, struct drm_amdgpu_gem_va_local)
#define DRM_IOCTL_AMDGPU_WAIT_CS_LOCAL \
    _IOWR('d', DRM_COMMAND_BASE_LOCAL + 0x09, union drm_amdgpu_wait_cs_local)

#define AMDGPU_INFO_HW_IP_INFO_LOCAL 0x02U
#define AMDGPU_INFO_HW_IP_COUNT_LOCAL 0x03U
#define AMDGPU_INFO_DEV_INFO_LOCAL 0x16U
#define AMDGPU_HW_IP_GFX_LOCAL 0U
#define AMDGPU_HW_IP_COMPUTE_LOCAL 1U
#define AMDGPU_GEM_DOMAIN_GTT_LOCAL (1ULL << 1)
#define AMDGPU_GEM_CREATE_CPU_GTT_USWC_LOCAL (1ULL << 2)
#define AMDGPU_CTX_OP_ALLOC_CTX_LOCAL 1U
#define AMDGPU_CTX_OP_FREE_CTX_LOCAL 2U
#define AMDGPU_CTX_PRIORITY_NORMAL_LOCAL 0
#define AMDGPU_BO_LIST_OP_CREATE_LOCAL 0U
#define AMDGPU_BO_LIST_OP_DESTROY_LOCAL 1U
#define AMDGPU_VA_OP_MAP_LOCAL 1U
#define AMDGPU_VA_OP_UNMAP_LOCAL 2U
#define AMDGPU_VM_PAGE_READABLE_LOCAL (1U << 1)
#define AMDGPU_VM_PAGE_WRITEABLE_LOCAL (1U << 2)
#define AMDGPU_VM_PAGE_EXECUTABLE_LOCAL (1U << 3)
#define AMDGPU_CHUNK_ID_IB_LOCAL 0x01U
#define AMDGPU_HW_IP_GFX_LOCAL 0U
#define AMDGPU_HW_IP_COMPUTE_LOCAL 1U

#define PACKET3_LOCAL(op, count) \
    (0xC0000000U | (((uint32_t)(count) & 0x3fffU) << 16) | \
     (((uint32_t)(op) & 0xffU) << 8))
#define PACKET3_WRITE_DATA_LOCAL 0x37U
#define WRITE_DATA_DST_SEL_LOCAL(x) ((uint32_t)(x) << 8)
#define WRITE_DATA_DST_SEL_MEMORY_ASYNC_LOCAL 5U
#define WR_CONFIRM_LOCAL (1U << 20)

#define BO_SIZE 4096ULL
#define BO_ALIGNMENT 4096ULL
#define TEST_VA UINT64_C(0x08010000)
#define GFX_IB_OFFSET 0x100U
#define COMPUTE_IB_OFFSET 0x140U
#define GFX_TARGET_OFFSET 0x200U
#define COMPUTE_TARGET_OFFSET 0x240U
#define IB_BYTES 32U
#define WAIT_BUDGET_NS UINT64_C(10000000000)

_Static_assert(sizeof(struct drm_amdgpu_info_local) == 32, "AMDGPU info ABI");
_Static_assert(sizeof(struct drm_amdgpu_info_device_prefix_local) == 20, "DEV_INFO prefix ABI");
_Static_assert(sizeof(struct drm_amdgpu_info_hw_ip_local) == 32, "HW_IP_INFO prefix ABI");
_Static_assert(sizeof(struct drm_gem_close_local) == 8, "GEM close ABI");
_Static_assert(sizeof(union drm_amdgpu_gem_create_local) == 32, "GEM create ABI");
_Static_assert(sizeof(union drm_amdgpu_gem_mmap_local) == 8, "GEM mmap ABI");
_Static_assert(sizeof(union drm_amdgpu_ctx_local) == 16, "context ABI");
_Static_assert(sizeof(union drm_amdgpu_bo_list_local) == 24, "BO list ABI");
_Static_assert(sizeof(struct drm_amdgpu_gem_va_local) == 40, "GEM VA ABI");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_local) == 16, "CS chunk ABI");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_ib_local) == 32, "IB chunk ABI");
_Static_assert(sizeof(union drm_amdgpu_cs_local) == 24, "CS ABI");
_Static_assert(sizeof(union drm_amdgpu_wait_cs_local) == 32, "WAIT_CS ABI");
_Static_assert(PACKET3_LOCAL(PACKET3_WRITE_DATA_LOCAL, 6) == 0xC0063700U,
               "WRITE_DATA packet header");
_Static_assert((WRITE_DATA_DST_SEL_LOCAL(WRITE_DATA_DST_SEL_MEMORY_ASYNC_LOCAL) |
                WR_CONFIRM_LOCAL) == 0x00100500U,
               "WRITE_DATA control word");

static int ioctl_error(const char *name)
{
    printf("%s=FAIL errno=%d (%s)\n", name, errno, strerror(errno));
    return -1;
}

static uint64_t monotonic_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static int query_hw_ip_count(int fd, uint32_t type, uint32_t *count)
{
    struct drm_amdgpu_info_local req;
    memset(&req, 0, sizeof(req));
    *count = 0;
    req.return_pointer = (uint64_t)(uintptr_t)count;
    req.return_size = sizeof(*count);
    req.query = AMDGPU_INFO_HW_IP_COUNT_LOCAL;
    req.arg.query_hw_ip.type = type;
    req.arg.query_hw_ip.ip_instance = 0;
    return ioctl(fd, DRM_IOCTL_AMDGPU_INFO_LOCAL, &req);
}

static int query_hw_ip_info(int fd, uint32_t type,
                            struct drm_amdgpu_info_hw_ip_local *info)
{
    struct drm_amdgpu_info_local req;
    memset(&req, 0, sizeof(req));
    memset(info, 0, sizeof(*info));
    req.return_pointer = (uint64_t)(uintptr_t)info;
    req.return_size = sizeof(*info);
    req.query = AMDGPU_INFO_HW_IP_INFO_LOCAL;
    req.arg.query_hw_ip.type = type;
    req.arg.query_hw_ip.ip_instance = 0;
    return ioctl(fd, DRM_IOCTL_AMDGPU_INFO_LOCAL, &req);
}

/* Abort before allocating or submitting unless this is the audited A55 ASIC. */
static int verify_target_device(int fd)
{
    struct drm_amdgpu_info_local req;
    struct drm_amdgpu_info_device_prefix_local dev;
    memset(&req, 0, sizeof(req));
    memset(&dev, 0, sizeof(dev));
    req.return_pointer = (uint64_t)(uintptr_t)&dev;
    req.return_size = sizeof(dev);
    req.query = AMDGPU_INFO_DEV_INFO_LOCAL;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_INFO_LOCAL, &req) < 0)
        return ioctl_error("TARGET_DEV_INFO");

    printf("TARGET_DEVICE_ID=0x%04x CHIP_REV=0x%08x EXTERNAL_REV=%u FAMILY=%u\n",
           dev.device_id, dev.chip_rev, dev.external_rev, dev.family);
    if (dev.device_id != 0x73a0U ||
        dev.chip_rev != 0x01300100U ||
        dev.external_rev != 10U ||
        dev.family != 147U) {
        puts("TARGET_IDENTITY=FAIL reason=NOT_AUDITED_A55_MGFX1_MID");
        return -1;
    }
    puts("TARGET_IDENTITY=PASS");

    const uint32_t types[2] = {
        AMDGPU_HW_IP_GFX_LOCAL, AMDGPU_HW_IP_COMPUTE_LOCAL
    };
    const uint32_t expected_masks[2] = { 0x0fU, 0x07U };
    const char *names[2] = { "GFX", "COMPUTE" };

    for (unsigned i = 0; i < 2; ++i) {
        uint32_t count = 0;
        struct drm_amdgpu_info_hw_ip_local info;
        if (query_hw_ip_count(fd, types[i], &count) < 0) {
            char name[64];
            snprintf(name, sizeof(name), "%s_IP_COUNT", names[i]);
            ioctl_error(name);
            return -1;
        }
        if (count != 1) {
            printf("%s_IP_COUNT=FAIL expected=1 got=%u\n", names[i], count);
            return -1;
        }
        if (query_hw_ip_info(fd, types[i], &info) < 0) {
            char name[64];
            snprintf(name, sizeof(name), "%s_IP_INFO", names[i]);
            ioctl_error(name);
            return -1;
        }
        printf("%s_IP=%u.%u RINGS=0x%08x IB_ALIGN=%u/%u\n",
               names[i], info.hw_ip_version_major,
               info.hw_ip_version_minor, info.available_rings,
               info.ib_start_alignment, info.ib_size_alignment);
        if (info.hw_ip_version_major != 10U ||
            info.hw_ip_version_minor != 0U ||
            info.ib_start_alignment != 32U ||
            info.ib_size_alignment != 32U ||
            info.available_rings != expected_masks[i]) {
            printf("%s_PREFLIGHT=FAIL reason=IP_PROFILE_MISMATCH\n", names[i]);
            return -1;
        }
        printf("%s_PREFLIGHT=PASS\n", names[i]);
    }
    puts("TARGET_PREFLIGHT=PASS");
    return 0;
}

static int create_context(int fd, uint32_t *ctx_id)
{
    union drm_amdgpu_ctx_local ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.in.op = AMDGPU_CTX_OP_ALLOC_CTX_LOCAL;
    ctx.in.priority = AMDGPU_CTX_PRIORITY_NORMAL_LOCAL;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_CTX_LOCAL, &ctx) < 0)
        return ioctl_error("CTX_CREATE");
    *ctx_id = ctx.out.alloc.ctx_id;
    printf("CTX_CREATE=PASS id=%u\n", *ctx_id);
    return 0;
}

static int create_bo_list(int fd, uint32_t handle, uint32_t *list_handle)
{
    struct drm_amdgpu_bo_list_entry_local entry = {
        .bo_handle = handle,
        .bo_priority = 0
    };
    union drm_amdgpu_bo_list_local list;
    memset(&list, 0, sizeof(list));
    list.in.operation = AMDGPU_BO_LIST_OP_CREATE_LOCAL;
    list.in.bo_number = 1;
    list.in.bo_info_size = sizeof(entry);
    list.in.bo_info_ptr = (uint64_t)(uintptr_t)&entry;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_BO_LIST_LOCAL, &list) < 0)
        return ioctl_error("BO_LIST_CREATE");
    *list_handle = list.out.list_handle;
    printf("BO_LIST_CREATE=PASS handle=%u entries=1\n", *list_handle);
    return 0;
}

static void build_write_data_ib(uint32_t *ib, uint64_t target_va,
                                const uint32_t values[4])
{
    ib[0] = PACKET3_LOCAL(PACKET3_WRITE_DATA_LOCAL, 6);
    ib[1] = WRITE_DATA_DST_SEL_LOCAL(WRITE_DATA_DST_SEL_MEMORY_ASYNC_LOCAL) |
            WR_CONFIRM_LOCAL;
    ib[2] = (uint32_t)(target_va & UINT64_C(0xffffffff));
    ib[3] = (uint32_t)(target_va >> 32);
    ib[4] = values[0];
    ib[5] = values[1];
    ib[6] = values[2];
    ib[7] = values[3];
}

static int submit_and_wait(int fd, uint32_t ctx_id, uint32_t bo_list_handle,
                           uint32_t ip_type, uint32_t ring,
                           uint64_t ib_va, uint32_t *ib_cpu,
                           uint64_t target_va, volatile uint32_t *target_cpu,
                           const uint32_t values[4], const char *label)
{
    struct drm_amdgpu_cs_chunk_ib_local ib_data;
    struct drm_amdgpu_cs_chunk_local chunk;
    uint64_t chunk_ptrs[1];
    union drm_amdgpu_cs_local cs;
    union drm_amdgpu_wait_cs_local wait;

    build_write_data_ib(ib_cpu, target_va, values);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);

    memset(&ib_data, 0, sizeof(ib_data));
    ib_data.va_start = ib_va;
    ib_data.ib_bytes = IB_BYTES;
    ib_data.ip_type = ip_type;
    ib_data.ip_instance = 0;
    ib_data.ring = ring;

    memset(&chunk, 0, sizeof(chunk));
    chunk.chunk_id = AMDGPU_CHUNK_ID_IB_LOCAL;
    chunk.length_dw = sizeof(ib_data) / sizeof(uint32_t);
    chunk.chunk_data = (uint64_t)(uintptr_t)&ib_data;
    chunk_ptrs[0] = (uint64_t)(uintptr_t)&chunk;

    memset(&cs, 0, sizeof(cs));
    cs.in.ctx_id = ctx_id;
    cs.in.bo_list_handle = bo_list_handle;
    cs.in.num_chunks = 1;
    cs.in.chunks = (uint64_t)(uintptr_t)chunk_ptrs;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_CS_LOCAL, &cs) < 0) {
        char name[64];
        snprintf(name, sizeof(name), "%s_CS_SUBMIT", label);
        return ioctl_error(name);
    }

    const uint64_t seq = cs.out.handle;
    printf("%s_CS_SUBMIT=PASS handle=%" PRIu64 " ip=%u ring_entity=%u\n",
           label, seq, ip_type, ring);

    uint64_t now = monotonic_ns();
    if (!now) {
        printf("%s_WAIT=FAIL reason=CLOCK_MONOTONIC_UNAVAILABLE\n", label);
        return -2;
    }

    memset(&wait, 0, sizeof(wait));
    wait.in.handle = seq;
    wait.in.timeout = now + WAIT_BUDGET_NS;
    wait.in.ip_type = ip_type;
    wait.in.ip_instance = 0;
    wait.in.ring = ring;
    wait.in.ctx_id = ctx_id;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_WAIT_CS_LOCAL, &wait) < 0) {
        char name[64];
        snprintf(name, sizeof(name), "%s_WAIT", label);
        ioctl_error(name);
        return -2;
    }
    if (wait.out.status != 0) {
        printf("%s_WAIT=TIMEOUT status=%" PRIu64 "\n", label,
               (uint64_t)wait.out.status);
        return -2;
    }
    printf("%s_WAIT=PASS status=0\n", label);

    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t got = target_cpu[i];
        if (got != values[i]) {
            printf("%s_WRITEBACK=FAIL index=%u expected=0x%08x got=0x%08x\n",
                   label, i, values[i], got);
            return -1;
        }
    }
    printf("%s_WRITEBACK=PASS words=4\n", label);
    return 0;
}

static int cleanup_ctx(int fd, uint32_t ctx_id)
{
    union drm_amdgpu_ctx_local ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.in.op = AMDGPU_CTX_OP_FREE_CTX_LOCAL;
    ctx.in.ctx_id = ctx_id;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_CTX_LOCAL, &ctx) < 0)
        return ioctl_error("CTX_DESTROY");
    puts("CTX_DESTROY=PASS");
    return 0;
}

static int cleanup_bo_list(int fd, uint32_t list_handle)
{
    union drm_amdgpu_bo_list_local list;
    memset(&list, 0, sizeof(list));
    list.in.operation = AMDGPU_BO_LIST_OP_DESTROY_LOCAL;
    list.in.list_handle = list_handle;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_BO_LIST_LOCAL, &list) < 0)
        return ioctl_error("BO_LIST_DESTROY");
    puts("BO_LIST_DESTROY=PASS");
    return 0;
}

static int cleanup_va(int fd, uint32_t handle)
{
    struct drm_amdgpu_gem_va_local va;
    memset(&va, 0, sizeof(va));
    va.handle = handle;
    va.operation = AMDGPU_VA_OP_UNMAP_LOCAL;
    va.va_address = TEST_VA;
    va.map_size = BO_SIZE;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_VA_LOCAL, &va) < 0)
        return ioctl_error("GPU_VA_UNMAP");
    puts("GPU_VA_UNMAP=PASS");
    return 0;
}

struct drm_version_local {
    int version_major, version_minor, version_patchlevel;
    size_t name_len, date_len, desc_len;
    char *name, *date, *desc;
};

static void report_drm_driver(int fd)
{
    char name[128] = {0}, date[64] = {0}, desc[256] = {0};
    struct drm_version_local version;
    memset(&version, 0, sizeof(version));
    version.name_len = sizeof(name) - 1;
    version.date_len = sizeof(date) - 1;
    version.desc_len = sizeof(desc) - 1;
    version.name = name;
    version.date = date;
    version.desc = desc;
    if (ioctl(fd, _IOWR('d', 0x00, struct drm_version_local), &version) < 0) {
        printf("DRM_VERSION_QUERY=FAIL errno=%d (%s)\\n", errno, strerror(errno));
        return;
    }
    printf("DRM_DRIVER=%s\\nDRM_VERSION=%d.%d.%d\\n",
           name, version.version_major, version.version_minor,
           version.version_patchlevel);
    printf("RADV_AMDGPU_DRIVER_GATE=%s\\n",
           strcmp(name, "amdgpu") == 0 ? "PASS" : "BLOCKED");
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        ioctl_error("OPEN");
        return 2;
    }
    printf("DEVICE=%s\nOPEN=PASS\n", path);
    report_drm_driver(fd);\n
    if (verify_target_device(fd) < 0) {
        close(fd);
        puts("GPU_SUBMISSION=NOT_ATTEMPTED");
        return 3;
    }

    int result = 0;
    int submitted = 0;
    int waited_all = 0;
    void *map = MAP_FAILED;
    uint32_t handle = 0, ctx_id = 0, list_handle = 0;
    int bo_created = 0, ctx_created = 0, list_created = 0, va_mapped = 0;

    union drm_amdgpu_gem_create_local gem;
    memset(&gem, 0, sizeof(gem));
    gem.in.bo_size = BO_SIZE;
    gem.in.alignment = BO_ALIGNMENT;
    gem.in.domains = AMDGPU_GEM_DOMAIN_GTT_LOCAL;
    gem.in.domain_flags = AMDGPU_GEM_CREATE_CPU_GTT_USWC_LOCAL;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_CREATE_LOCAL, &gem) < 0) {
        ioctl_error("GTT_GEM_CREATE");
        result = 3;
        goto out;
    }
    handle = gem.out.handle;
    bo_created = 1;
    printf("GTT_GEM_CREATE=PASS handle=%u size=%" PRIu64
           " cpu_gtt_uswc=1\n", handle, (uint64_t)BO_SIZE);

    union drm_amdgpu_gem_mmap_local mmap_req;
    memset(&mmap_req, 0, sizeof(mmap_req));
    mmap_req.in.handle = handle;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_MMAP_LOCAL, &mmap_req) < 0) {
        ioctl_error("GEM_MMAP_OFFSET");
        result = 4;
        goto out;
    }
    if (mmap_req.out.addr_ptr > (uint64_t)INT64_MAX) {
        puts("GEM_MMAP_OFFSET=FAIL reason=OFFSET_OUT_OF_RANGE");
        result = 4;
        goto out;
    }
    map = mmap(NULL, BO_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
               (off_t)mmap_req.out.addr_ptr);
    if (map == MAP_FAILED) {
        ioctl_error("GEM_MMAP");
        result = 5;
        goto out;
    }
    printf("GEM_MMAP=PASS offset=0x%" PRIx64 "\n",
           (uint64_t)mmap_req.out.addr_ptr);
    memset(map, 0, (size_t)BO_SIZE);

    if (create_context(fd, &ctx_id) < 0) {
        result = 6;
        goto out;
    }
    ctx_created = 1;

    struct drm_amdgpu_gem_va_local va;
    memset(&va, 0, sizeof(va));
    va.handle = handle;
    va.operation = AMDGPU_VA_OP_MAP_LOCAL;
    va.flags = AMDGPU_VM_PAGE_READABLE_LOCAL |
               AMDGPU_VM_PAGE_WRITEABLE_LOCAL |
               AMDGPU_VM_PAGE_EXECUTABLE_LOCAL;
    va.va_address = TEST_VA;
    va.offset_in_bo = 0;
    va.map_size = BO_SIZE;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_GEM_VA_LOCAL, &va) < 0) {
        ioctl_error("GPU_VA_MAP");
        result = 7;
        goto out;
    }
    va_mapped = 1;
    printf("GPU_VA_MAP=PASS va=0x%" PRIx64 " size=%" PRIu64
           " flags=READ|WRITE|EXEC\n", (uint64_t)TEST_VA, (uint64_t)BO_SIZE);

    if (create_bo_list(fd, handle, &list_handle) < 0) {
        result = 8;
        goto out;
    }
    list_created = 1;

    volatile uint32_t *words = (volatile uint32_t *)map;
    const uint32_t gfx_values[4] = {
        0x47465831U, 0xA55A0001U, 0xC0DEC0DEU, 0xDEADBEEFU
    };
    const uint32_t compute_values[4] = {
        0x434F4D50U, 0xA55A0002U, 0xFACEFEEDU, 0xBADC0FFEU
    };

    for (unsigned i = 0; i < 4; ++i) {
        words[(GFX_TARGET_OFFSET / 4) + i] = 0xCAFEDEADU;
        words[(COMPUTE_TARGET_OFFSET / 4) + i] = 0xCAFEDEADU;
    }
    __atomic_thread_fence(__ATOMIC_SEQ_CST);

    int rc = submit_and_wait(fd, ctx_id, list_handle,
                             AMDGPU_HW_IP_GFX_LOCAL, 0,
                             TEST_VA + GFX_IB_OFFSET,
                             (uint32_t *)((uint8_t *)map + GFX_IB_OFFSET),
                             TEST_VA + GFX_TARGET_OFFSET,
                             &words[GFX_TARGET_OFFSET / 4],
                             gfx_values, "GFX");
    if (rc < 0) {
        result = 9;
        submitted = (rc == -2);
        goto out;
    }
    submitted = 1;

    rc = submit_and_wait(fd, ctx_id, list_handle,
                         AMDGPU_HW_IP_COMPUTE_LOCAL, 0,
                         TEST_VA + COMPUTE_IB_OFFSET,
                         (uint32_t *)((uint8_t *)map + COMPUTE_IB_OFFSET),
                         TEST_VA + COMPUTE_TARGET_OFFSET,
                         &words[COMPUTE_TARGET_OFFSET / 4],
                         compute_values, "COMPUTE");
    if (rc < 0) {
        result = 10;
        submitted = (rc == -2);
        goto out;
    }
    submitted = 1;
    waited_all = 1;

out:
    if (map != MAP_FAILED) {
        if (munmap(map, (size_t)BO_SIZE) < 0) {
            ioctl_error("GEM_MUNMAP");
            if (!result) result = 11;
        } else {
            puts("GEM_MUNMAP=PASS");
        }
    }

    /*
     * If CS was accepted but a wait failed/timed out, do not unmap the GPU VA,
     * destroy the BO list/context, or close the GEM handle while a job could
     * still be in flight. Closing the DRM fd delegates teardown to the KMD.
     */
    if (submitted && !waited_all) {
        puts("GPU_RESOURCE_CLEANUP=DEFERRED_TO_DRM_FD_CLOSE");
        close(fd);
        puts("SHADER_EXECUTION=NOT_TESTED");
        puts("MODE=ONE_GFX_AND_COMPUTE_CS_GTT_WRITE_ROUNDTRIP");
        return result ? result : 12;
    }

    if (va_mapped && cleanup_va(fd, handle) < 0 && !result)
        result = 13;
    if (list_created && cleanup_bo_list(fd, list_handle) < 0 && !result)
        result = 14;
    if (ctx_created && cleanup_ctx(fd, ctx_id) < 0 && !result)
        result = 15;
    if (bo_created) {
        struct drm_gem_close_local close_req = { .handle = handle, .pad = 0 };
        if (ioctl(fd, DRM_IOCTL_GEM_CLOSE_LOCAL, &close_req) < 0) {
            ioctl_error("GEM_CLOSE");
            if (!result) result = 16;
        } else {
            puts("GEM_CLOSE=PASS");
        }
    }
    close(fd);

    if (waited_all)
        puts("GPU_SUBMISSION=PASS GFX=PASS COMPUTE=PASS");
    else
        puts("GPU_SUBMISSION=NOT_CONFIRMED");
    puts("SHADER_EXECUTION=NOT_TESTED");
    puts("MODE=ONE_GFX_AND_COMPUTE_CS_GTT_WRITE_ROUNDTRIP");
    return result;
}
