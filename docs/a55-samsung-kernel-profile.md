# Samsung A55 / MGFX1_MID vendor-kernel profile

**Target:** Galaxy A55 SM-A556E, Exynos 1480, Xclipse 530  
**Samsung kernel reference:** `exynos1480/android_kernel_samsung_a55x`, branch `A556BXXUEDZE4`  
**Purpose:** hardware evidence for an independent Mesa port. This document does not import kernel code or register definitions into Lileos.

## 1. Kernel ASIC classification

The Samsung SGPU kernel's internal ASIC type is `CHIP_VANGOGH_LITE`.

For this device revision:

- `GRBM_CHIP_REVISION = 0x01300100`
- MGFX generation = 1
- model = `0x30` (MID)
- EVT field = 1, corresponding to EVT0
- kernel family = `AMDGPU_FAMILY_MGFX` (reported to userspace as family ID 147)
- external revision = `0x0a` (10)

The kernel's `amdgpu_get_family_mgfx()` returns MGFX for generations 1–2. Its Vangogh Lite initialization path sets external revision `0x0a` for generation 1. This matches the read-only values collected from the user's actual render node.

The important distinction is that **Vangogh Lite is the Samsung kernel's ASIC classification**, while **MGFX is the family identifier exposed through the AMDGPU-compatible userspace ABI**. They are not interchangeable fields.

## 2. IP blocks and register initialization

For `CHIP_VANGOGH_LITE`, Samsung's `nv_set_ip_blocks()` adds:

- `gmc_v10_0_ip_block`
- `gfx_v10_0_ip_block`
- Samsung's Vangogh Lite interrupt block (unless EOP polling is enabled)

The path calls `vangogh_lite_reg_base_init()`. The inspected compilation units `nv.c`, `vangogh_lite_reg_init.c`, and `vangogh_lite_gc.c` include the non-suffixed `gc/gc_10_4_0_offset.h` and `gc/gc_10_4_0_sh_mask.h` headers.

This creates several distinct version labels in the vendor tree:

- AMDGPU UAPI query on the phone: GFX 10.0 / COMPUTE 10.0
- Samsung kernel IP block names: GFX 10.0 and GMC 10.0
- Register-definition family: GC 10.4.0
- Internal ASIC type: Vangogh Lite

These labels describe different kernel layers. They do **not** by themselves establish the exact ACO shader target or prove that the device is equivalent to a desktop Van Gogh, Navi, or other ASIC.

## 3. M1 register-header ambiguity — do not assume the wrong file

The Samsung source tree contains both generic GC 10.4.0 register headers and M1-specific variants:

- `gc_10_4_0_offset.h`
- `gc_10_4_0_offset_m1.h`
- `gc_10_4_0_sh_mask.h`
- `gc_10_4_0_sh_mask_m1.h`

A mechanical comparison of the checked-in definitions found:

| Comparison | Result |
|---|---:|
| Shared offset macro names with different values | 416 |
| Offset macros only in generic header | 3,615 |
| Offset macros only in M1 header | 530 |
| Shared shader-mask macro names with different values | 151 |
| Shader-mask macros only in generic header | 3,696 |
| Shader-mask macros only in M1 header | 3,930 |

Examples of changed offset indices include `mmDB_RENDER_CONTROL` (generic `0x0000`, M1 `0x0019`), `mmCB_TARGET_MASK` (generic `0x008e`, M1 `0x037a`), and `mmPA_SC_VPORT_ZMIN_0` (generic `0x00b4`, M1 `0x0117`). Some shader masks also differ, including `SPI_SHADER_PGM_RSRC4_GS__CU_EN_MASK`.

**However:** the active source path inspected for this A55 kernel includes the non-suffixed generic headers, and the SGPU Makefile adds the shared `include/asic_reg` directory. The M1-specific files exist, but the inspected build path does not directly include the `_m1` files. Their presence alone is not proof that the A55 runtime kernel uses them.

This is an unresolved source/build-selection question. Lileos must not blindly port either header. Before implementing any userspace register map, establish which exact header set is used by the A55 kernel build and whether the M1 variants are unused, selected through another generated path, or intended for a different configuration.

## 4. M1_MID GPU-info firmware table

The Samsung kernel selects `vangogh_lite_m1_1_gpu_info_bin` when `AMDGPU_IS_MGFX1_MID()` matches. The checked-in table is 324 bytes. Parsing it according to the adjacent `gpu_info_firmware_header_v1_0`, `gpu_info_firmware_v1_0`, and `gpu_info_firmware_v1_1` structure definitions gives:

**Header**
- total size: 324 bytes
- header size: 36 bytes
- common firmware header version: 1.0
- IP version fields: 40.1
- ucode version: 1
- payload size: 68 bytes
- payload offset: 256 bytes
- GPU-info payload version: 1.1

**Payload values** (raw table values; units are not inferred):

| Field | Value |
|---|---:|
| `gc_num_se` | 1 |
| `gc_num_cu_per_sh` | 2 |
| `gc_num_sh_per_se` | 1 |
| `gc_num_rb_per_se` | 1 |
| `gc_num_tccs` | 1 |
| `gc_num_gprs` | 1024 |
| `gc_num_max_gs_thds` | 32 |
| `gc_gs_table_depth` | 32 |
| `gc_gsprim_buff_depth` | 1792 |
| `gc_parameter_cache_depth` | 512 |
| `gc_double_offchip_lds_buffer` | 1 |
| `gc_wave_size` | 32 |
| `gc_max_waves_per_simd` | 16 |
| `gc_max_scratch_slots_per_cu` | 32 |
| `gc_lds_size` | 64 |
| `num_sc_per_sh` | 1 |
| `num_packer_per_sc` | 1 |

The table's SE, SH, CU, RB, TCC, and wave-size values agree with the read-only device-info probe. The remaining fields are additional vendor-kernel profile data, not automatically equivalent to Mesa's compiler fields.

## 5. Consequences for the independent Mesa port

**Established:**
- The device is MGFX1_MID EVT0 / Xclipse 530.
- The vendor kernel classifies it as Vangogh Lite internally.
- The kernel exposes AMDGPU-compatible device, IP, firmware, memory, and syncobj queries on the user's actual render node.
- The vendor firmware table supplies a much richer topology profile than the basic DRM device-info query.

**Not established:**
- Exact shader ISA compatibility with Mesa's GFX10.3 or GFX11 ACO backends.
- Which of the generic or M1-specific register-header variants is actually used by the target kernel build.
- Safe RADV command submission, context/fence semantics, BO placement, image tiling, DCC/HTILE, dma-buf interoperability, or Android loader integration.

**Implementation decision:** do not add a one-line family alias to Navi or Van Gogh and do not force a GFX-level substitution yet. First resolve the register-header selection, then compare the vendor kernel's actual shader/command programming contract against the corresponding official Mesa paths. Keep experimental device discovery separate from enabling rendering features.

## Source locations inspected

All references below are technical references only. No source code, register definitions, firmware table bytes, patches, or binaries from this Samsung kernel repository are imported into Lileos.

- `drivers/gpu/drm/samsung/gpu/sgpu/amdgpu.h` — MGFX revision fields and predicates.
- `drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_device.c` — M1_MID firmware-table selection and parsing.
- `drivers/gpu/drm/samsung/gpu/sgpu/nv.c` — Vangogh Lite ASIC type, family/external revision, and IP block setup.
- `drivers/gpu/drm/samsung/gpu/sgpu/Makefile` — active SGPU compilation units and include paths.
- `drivers/gpu/drm/samsung/gpu/sgpu/vangogh_lite_reg_init.c` — register base initialization and included GC headers.
- `drivers/gpu/drm/samsung/gpu/sgpu/vangogh_lite_m1_mid_gpu_info.h` — selected M1_MID GPU-info table.
- `drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_ucode.h` — firmware structure definitions.
- `drivers/gpu/drm/samsung/gpu/include/asic_reg/gc/` — generic and M1-specific GC 10.4.0 register headers.
