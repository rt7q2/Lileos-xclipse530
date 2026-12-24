/*
 * Read-only RADV preflight for Samsung Xclipse / AMDGPU-compatible DRM nodes.
 *
 * Mirrors the read-only libdrm discovery queries used by RADV: ACCEL_WORKING,
 * DEV_INFO, one whitelisted GB_ADDR_CONFIG info query, FW_VERSION, and MEMORY.
 * No GEM allocation, VM operation, context creation, syncobj creation, or
 * command submission is performed. The GB_ADDR_CONFIG query is documented
 * in the source as a kernel-cached value for this Samsung Vangogh Lite path.
 *
 * UAPI structure layouts are from Linux v6.1:
 * include/uapi/drm/amdgpu_drm.h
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

#define DRM_COMMAND_BASE 0x40
#define DRM_AMDGPU_INFO 0x05
#define AMDGPU_INFO_ACCEL_WORKING 0x00
#define AMDGPU_INFO_DEV_INFO 0x16
#define AMDGPU_INFO_FW_VERSION 0x0e
#define AMDGPU_INFO_READ_MMR_REG 0x15
#define AMDGPU_INFO_MEMORY 0x19
#define AMDGPU_INFO_FW_GFX_ME 0x04
#define AMDGPU_INFO_FW_GFX_PFP 0x05
#define AMDGPU_INFO_FW_GFX_MEC 0x08

struct drm_amdgpu_info {
    uint64_t return_pointer;
    uint32_t return_size;
    uint32_t query;
    union {
        struct { uint32_t id, pad; } mode_crtc;
        struct { uint32_t type, ip_instance; } query_hw_ip;
        struct { uint32_t fw_type, ip_instance, index, pad; } query_fw;
        struct { uint32_t dword_offset, count, instance, flags; } read_mmr_reg;
        uint8_t raw[16];
    } arg;
};

#define DRM_IOCTL_AMDGPU_INFO _IOW('d', DRM_COMMAND_BASE + DRM_AMDGPU_INFO, struct drm_amdgpu_info)

struct drm_amdgpu_info_device {
    uint32_t device_id, chip_rev, external_rev, pci_rev;
    uint32_t family, num_shader_engines, num_shader_arrays_per_engine;
    uint32_t gpu_counter_freq;
    uint64_t max_engine_clock, max_memory_clock;
    uint32_t cu_active_number, cu_ao_mask, cu_bitmap[4][4];
    uint32_t enabled_rb_pipes_mask, num_rb_pipes, num_hw_gfx_contexts, pad;
    uint64_t ids_flags, virtual_address_offset, virtual_address_max;
    uint32_t virtual_address_alignment, pte_fragment_size, gart_page_size;
    uint32_t ce_ram_size, vram_type, vram_bit_width, vce_harvest_config;
    uint32_t gc_double_offchip_lds_buf;
    uint64_t prim_buf_gpu_addr, pos_buf_gpu_addr, cntl_sb_buf_gpu_addr, param_buf_gpu_addr;
    uint32_t prim_buf_size, pos_buf_size, cntl_sb_buf_size, param_buf_size;
    uint32_t wave_front_size, num_shader_visible_vgprs, num_cu_per_sh, num_tcc_blocks;
    uint32_t gs_vgt_table_depth, gs_prim_buffer_depth, max_gs_waves_per_vgt, pad1;
    uint32_t cu_ao_bitmap[4][4];
    uint64_t high_va_offset, high_va_max;
    uint32_t pa_sc_tile_steering_override;
    uint64_t tcc_disabled_mask;
};

struct drm_amdgpu_heap_info {
    uint64_t total_heap_size, usable_heap_size, heap_usage, max_allocation;
};

struct drm_amdgpu_memory_info {
    struct drm_amdgpu_heap_info vram;
    struct drm_amdgpu_heap_info cpu_accessible_vram;
    struct drm_amdgpu_heap_info gtt;
};

static int query_info(int fd, uint32_t query, void *out, uint32_t size)
{
    struct drm_amdgpu_info req;
    memset(&req, 0, sizeof(req));
    req.return_pointer = (uint64_t)(uintptr_t)out;
    req.return_size = size;
    req.query = query;
    return ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &req);
}


/*
 * libdrm's amdgpu_query_gpu_info_init() issues this exact query:
 * amdgpu_read_mm_registers(dev, 0x263e, 1, 0xffffffff, 0, &gb_addr_cfg).
 * Samsung's nv_read_register() whitelists mmGB_ADDR_CONFIG and returns
 * adev->gfx.config.gb_addr_config from cached kernel state for Vangogh Lite.
 */
static void query_libdrm_gb_addr_config(int fd)
{
    struct drm_amdgpu_info req;
    uint32_t value = 0;
    memset(&req, 0, sizeof(req));
    req.return_pointer = (uint64_t)(uintptr_t)&value;
    req.return_size = sizeof(value);
    req.query = AMDGPU_INFO_READ_MMR_REG;
    req.arg.read_mmr_reg.dword_offset = 0x263e;
    req.arg.read_mmr_reg.count = 1;
    req.arg.read_mmr_reg.instance = UINT32_MAX;
    req.arg.read_mmr_reg.flags = 0;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &req) < 0) {
        printf("LIBDRM_GB_ADDR_CONFIG=FAIL errno=%d (%s)\n",
               errno, strerror(errno));
        return;
    }
    printf("LIBDRM_GB_ADDR_CONFIG=PASS value=0x%08x\n", value);
}

static void query_firmware(int fd, const char *name, uint32_t fw_type)
{
    struct drm_amdgpu_info req;
    struct { uint32_t ver, feature; } fw = {0};
    memset(&req, 0, sizeof(req));
    req.return_pointer = (uint64_t)(uintptr_t)&fw;
    req.return_size = sizeof(fw);
    req.query = AMDGPU_INFO_FW_VERSION;
    req.arg.query_fw.fw_type = fw_type;
    if (ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &req) < 0) {
        printf("%s=FAIL errno=%d (%s)\n", name, errno, strerror(errno));
        return;
    }
    printf("%s=PASS version=0x%08x feature=0x%08x\n", name, fw.ver, fw.feature);
}

static void print_bytes(const char *name, uint64_t bytes)
{
    printf("%s=%" PRIu64 " bytes (%.2f MiB)\n",
           name, bytes, (double)bytes / (1024.0 * 1024.0));
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/dev/dri/renderD128";
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        printf("OPEN=FAIL errno=%d (%s)\n", errno, strerror(errno));
        return 2;
    }

    printf("DEVICE=%s\nOPEN=PASS\n", path);

    struct drm_amdgpu_info_device dev;
    memset(&dev, 0, sizeof(dev));
    if (query_info(fd, AMDGPU_INFO_DEV_INFO, &dev, sizeof(dev)) < 0) {
        printf("DEV_INFO=FAIL errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        return 3;
    }

    puts("DEV_INFO=PASS");
    printf("DEVICE_ID=0x%04x\n", dev.device_id);
    printf("CHIP_REV=%u\nEXTERNAL_REV=%u\nPCI_REV=%u\n",
           dev.chip_rev, dev.external_rev, dev.pci_rev);
    printf("FAMILY_ID=%u\n", dev.family);
    printf("IDS_FLAGS=0x%016" PRIx64 "\n", dev.ids_flags);
    printf("IS_FUSION=%u\nIS_PREEMPTION=%u\nIS_TMZ=%u\n",
           !!(dev.ids_flags & UINT64_C(0x01)),
           !!(dev.ids_flags & UINT64_C(0x02)),
           !!(dev.ids_flags & UINT64_C(0x04)));
    printf("NUM_HW_GFX_CONTEXTS=%u\nVCE_HARVEST_CONFIG=0x%08x\n",
           dev.num_hw_gfx_contexts, dev.vce_harvest_config);

    /*
     * Samsung's SGPU UAPI keeps the vendor model in GRBM_CHIP_REVISION:
     * [31:24] generation, [23:16] model, [15:8] EVT, [7:0] minor.
     * 0x01300100 + device 0x73a0 identifies the Exynos 1480 MGFX1_MID
     * (Xclipse 530) configuration; do not identify it from device_id alone.
     */
    const uint32_t mgfx_gen = (dev.chip_rev >> 24) & 0xff;
    const uint32_t mgfx_model = (dev.chip_rev >> 16) & 0xff;
    const uint32_t mgfx_evt = (dev.chip_rev >> 8) & 0xff;
    const uint32_t mgfx_minor = dev.chip_rev & 0xff;
    printf("MGFX_GEN=%u\nMGFX_MODEL=0x%02x\nMGFX_EVT=%u\nMGFX_MINOR=%u\n",
           mgfx_gen, mgfx_model, mgfx_evt, mgfx_minor);
    if (dev.device_id == 0x73a0 && dev.family == 147 &&
        mgfx_gen == 1 && mgfx_model == 0x30 && mgfx_evt >= 1) {
        printf("MGFX_VARIANT=MGFX1_MID_EVT%u\nXCLIPSE_MODEL=530\nXCLIPSE_CODENAME=TITAN\n",
               mgfx_evt - 1);
    } else {
        puts("XCLIPSE_MODEL=UNCLASSIFIED");
    }
    printf("SHADER_ENGINES=%u\nSHADER_ARRAYS_PER_ENGINE=%u\n",
           dev.num_shader_engines, dev.num_shader_arrays_per_engine);
    printf("ACTIVE_CU_COUNT=%u\nCU_PER_SHADER_ARRAY=%u\n",
           dev.cu_active_number, dev.num_cu_per_sh);
    printf("WAVEFRONT_SIZE=%u\nVGPRS_PER_SHADER_ENGINE=%u\n",
           dev.wave_front_size, dev.num_shader_visible_vgprs);
    printf("TCC_BLOCKS=%u\nRB_PIPES=%u\nRB_MASK=0x%08x\n",
           dev.num_tcc_blocks, dev.num_rb_pipes, dev.enabled_rb_pipes_mask);
    printf("VRAM_TYPE=%u\nVRAM_BIT_WIDTH=%u\n",
           dev.vram_type, dev.vram_bit_width);
    printf("GART_PAGE_SIZE=%u\nPTE_FRAGMENT_SIZE=%u\n",
           dev.gart_page_size, dev.pte_fragment_size);
    printf("VA_ALIGNMENT=%u\nVA_OFFSET=0x%" PRIx64 "\nVA_MAX=0x%" PRIx64 "\n",
           dev.virtual_address_alignment, dev.virtual_address_offset, dev.virtual_address_max);
    printf("HIGH_VA_OFFSET=0x%" PRIx64 "\nHIGH_VA_MAX=0x%" PRIx64 "\n",
           dev.high_va_offset, dev.high_va_max);

    uint32_t accel_working = 0;
    if (query_info(fd, AMDGPU_INFO_ACCEL_WORKING, &accel_working,
                   sizeof(accel_working)) < 0) {
        printf("ACCEL_WORKING=FAIL errno=%d (%s)\n", errno, strerror(errno));
    } else {
        printf("ACCEL_WORKING=PASS value=%u\n", accel_working);
    }

    /*
     * Mirror libdrm's read-only address32_hi calculation. libdrm initializes
     * 32-bit VA managers from DEV_INFO and reports (va_max - 1) >> 32.
     */
    const uint64_t va_4g = UINT64_C(0x100000000);
    uint64_t low_va_max = dev.virtual_address_max < va_4g ?
                          dev.virtual_address_max : va_4g;
    uint64_t high_va_limit = (dev.high_va_offset & ~UINT64_C(0xffffffff)) + va_4g;
    uint64_t high_va_max = dev.high_va_max < high_va_limit ?
                           dev.high_va_max : high_va_limit;
    uint64_t address32_limit = high_va_max ? high_va_max : low_va_max;
    if (address32_limit) {
        printf("ADDRESS32_HI=0x%08" PRIx64 "\n",
               (address32_limit - 1) >> 32);
    } else {
        puts("ADDRESS32_HI=UNAVAILABLE (empty VA range)");
    }

    query_libdrm_gb_addr_config(fd);
    query_firmware(fd, "FW_GFX_ME", AMDGPU_INFO_FW_GFX_ME);
    query_firmware(fd, "FW_GFX_PFP", AMDGPU_INFO_FW_GFX_PFP);
    query_firmware(fd, "FW_GFX_MEC", AMDGPU_INFO_FW_GFX_MEC);

    struct drm_amdgpu_memory_info mem;
    memset(&mem, 0, sizeof(mem));
    if (query_info(fd, AMDGPU_INFO_MEMORY, &mem, sizeof(mem)) < 0) {
        printf("MEMORY_INFO=FAIL errno=%d (%s)\n", errno, strerror(errno));
    } else {
        puts("MEMORY_INFO=PASS");
        print_bytes("VRAM_TOTAL", mem.vram.total_heap_size);
        print_bytes("VRAM_CPU_VISIBLE", mem.cpu_accessible_vram.total_heap_size);
        print_bytes("GTT_TOTAL", mem.gtt.total_heap_size);
        print_bytes("VRAM_USAGE", mem.vram.heap_usage);
        print_bytes("GTT_USAGE", mem.gtt.heap_usage);
    }

    close(fd);
    puts("PROBE_MODE=READ_ONLY");
    return 0;
}
