# Xclipse 530 hardware profile and shader-target evidence

## Device identity

The matching A556E kernel source identifies the GPU as Samsung SGPU / Vangogh Lite, with the phone reporting:
- `CHIP_REV=0x01300100` (MGFX1_MID EVT0 in the Samsung header);
- kernel DRM device ID `0x73a0`;
- GFX and COMPUTE IP version 10.0;
- one GFX IP block and one COMPUTE IP block.

Samsung's official Exynos 1480 product page describes Xclipse 530 as based on the "latest mobile AMD RDNA architecture". It does not publish an exact RDNA generation or an AMD shader-ISA target:
https://semiconductor.samsung.com/processor/mobile-processor/exynos-1480/

Some third-party launch-era articles label Xclipse 530 RDNA 2, but this is not an official ISA disclosure. The project must not convert that marketing-level claim into a hardcoded `GFX10_3` compiler target without further evidence.

## Live A556E Vulkan profile (2026-12-24)

The user ran the read-only `a55-vulkan-profile` probe on the target SM-A556E. The installed Samsung proprietary Vulkan driver reported:

- Device: `Samsung Xclipse 530`; vendor ID `0x144d`; Vulkan deviceID field `0x01300100` (this is not the SGPU DRM device ID `0x73a0`).
- Vulkan API `1.3.304`; Samsung proprietary driver `25.3.21`, git hash `df95828232`; driver ID `21`; conformance `1.4.1.1`.
- AMD shader-core properties: 1 shader engine, 1 shader array/engine, 2 CUs/array, 2 SIMDs/CU, 16 resident wavefronts/SIMD.
- Wavefront size `64`; 2048 SGPRs/SIMD; 1024 VGPRs/SIMD; SGPR allocation granularity 128 and VGPR granularity 16.
- The extension also returned `MIN_SGPR_ALLOCATION=128` and `MAX_SGPR_ALLOCATION=104`, an internally inconsistent pair. Treat these allocation-limit fields as untrusted driver-reported data; do not feed them into ACO configuration until independently verified.
- Subgroup size `64`, with subgroup-size-control range 32–64. Required subgroup-size stages: `0x20`.
- Two queue families: family 0 has 4 queues and flags `0x1f`; family 1 has 2 queues and flags `0x1e`.
- The probe only queried Vulkan properties. It did not create a logical device, compile or execute a shader, or test RADV.

This live A556E result resolves the earlier wave-size uncertainty at the Vulkan-property level: the proprietary driver reports a 64-wide hardware wavefront and a 64 subgroup for this query, while permitting subgroup sizes from 32 to 64. It does **not** establish that ACO can safely emit either wave mode for MGFX1, nor does it identify an AMD GFX target. The public SM-A5560 report is corroborative, not needed to establish these live properties.

## Public Vulkan observation (corroborative, not this handset's live result)

Vulkan Hardware Database report 35046 is for **SM-A5560**, not the user's SM-A556E. It was submitted on 2024-12-05 with Android 14 and Samsung proprietary driver 2.0.0 (revision `74ec410b4d`). It reports:
- Vulkan API 1.3.231;
- device name Samsung Xclipse 530;
- vendor ID `0x144d`;
- device ID `0x01300100`, matching the A55 kernel chip-revision value;
- one shader engine, one shader array per engine, two compute units per shader array, two SIMDs per CU;
- wavefront size 64, 16 wavefronts per SIMD, 1024 VGPRs/SIMD, 2048 SGPRs/SIMD;
- subgroup size 64, with subgroup-size-control limits 32–64;
- queue family 0: four queues with GRAPHICS, COMPUTE, TRANSFER and SPARSE_BINDING; queue family 1: two queues with COMPUTE, TRANSFER and SPARSE_BINDING;
- `shaderFloat16=true`, `shaderInt8=true`;
- `textureCompressionBC=false`, `textureCompressionASTC_LDR=true`, `textureCompressionETC2=true`.

Report: https://vulkan.gpuinfo.org/displayreport.php?id=35046

The matching A556E SGPU source's `gfx_v10_0_gpu_early_init()` reads `mmCC_GC_SHADER_ARRAY_CONFIG` for MGFX generation 1/2 and computes active CUs as `2 * (16 - inactive_wgp_count)`. That is structurally consistent with the two-CU public Vulkan report, but the report is still from a different regional variant and older firmware.

## What this establishes

1. Xclipse 530 is an AMD RDNA-family GPU, per Samsung.
2. A public Xclipse 530 Vulkan report exposes a two-CU, one-SE/one-SA topology and 64-wide wavefronts with subgroup-size range 32–64.
3. The public driver does not expose BC texture compression in that report.
4. The kernel's raw IP version 10.0 is a kernel IP-block version, not proof that the shader compiler target is GFX10.0.
5. The exact ACO target and supported instruction subset remain unverified.

## What this does not establish

- It does not prove that Xclipse 530 is instruction-for-instruction compatible with AMD `gfx1030` / GFX10.3.
- It does not prove wave32 and wave64 code-generation rules for this specific MGFX1_MID EVT0 part.
- It does not prove the availability of all RDNA2 instructions, cache operations, LDS behavior, export semantics, packed math, or compiler workarounds.
- It does not justify copying an AMD family ID or mapping the device to Navi/VanGogh in Mesa.
- It does not establish BC support for RADV. The proprietary driver's reported BC=false is a strong warning not to expose BC formats without actual format queries and tests.

## Engineering consequence

Keep family 147/MGFX as an explicit unrecognized family in the pinned RADV baseline until a proper MGFX1 device profile exists. The next shader-compiler work should compare:
- Samsung's M1 register map and hardware config;
- kernel-reported CU/WGP/SIMD/wavefront topology;
- public Vulkan shader-core properties;
- official AMD RDNA ISA documentation and ACO's GFX10.3 instruction model.

Only then should a local experimental MGFX profile select a GFX10.x compiler target. The no-shader CS writeback prerequisite passed on the user's SM-A556E (see [first CS probe](a55-first-cs-probe.md)); it is not proof of shader compatibility.

## Conflicting architecture labels

Third-party descriptions disagree: some call Xclipse 530 RDNA 2, while the CPU/GPU architecture catalog calls it RDNA 3 based. Neither label is sufficient to select an ACO ISA target. Samsung's public product description only establishes the broader AMD RDNA lineage. Keep the exact target unverified.

Sources: https://www.notebookcheck.net/Samsung-Xclipse-530-Benchmarks-and-Specs.831257.0.html and https://github.com/azhirnov/cpu-gpu-arch/blob/main/gpu/Samsung-Xclipse.md . AMD's RDNA 1.0 ISA document describes wave32 and wave64 for AMD RDNA, but is not an Xclipse 530 ISA specification: https://www.amd.com/content/dam/amd/en/documents/radeon-tech-docs/instruction-set-architectures/rdna-shader-instruction-set-architecture.pdf .

Next implementation milestone: separate a device-specific discovery profile from compiler target selection. Do not silently map family 147 to VGH or expose an unverified shader target. The on-device CS writeback result establishes submission only.

## Exact revision gate

The preflight classifier now recognizes only the observed tuple `device_id=0x73a0`, `family=147`, `chip_rev=0x01300100`. Other revisions remain unclassified rather than being labeled Xclipse 530 based on a broad generation match. This is a conservative identity gate, not a shader compatibility claim.

## Shader bring-up boundary

The successful GFX and COMPUTE memory-writeback probes do not execute shaders. A future shader execution test must separately establish the compiler target, shader program setup, and expected output. Do not infer these from the kernel's IP version or from a successful command submission.


## Extended read-only RADV preflight (2026-12-24)

The user ran `tools/a55_radv_preflight.c` as root on `/dev/dri/renderD128`. The full output identifies the exact SGPU tuple again and adds the following observations:

```text
FAMILY_ID=147
IDS_FLAGS=0x000000000000000c
IS_FUSION=0
IS_PREEMPTION=0
IS_TMZ=1
NUM_HW_GFX_CONTEXTS=8
MGFX_VARIANT=MGFX1_MID_EVT0
XCLIPSE_MODEL=530
XCLIPSE_CODENAME=TITAN
SHADER_ENGINES=1
SHADER_ARRAYS_PER_ENGINE=1
ACTIVE_CU_COUNT=2
CU_PER_SHADER_ARRAY=2
WAVEFRONT_SIZE=32
VGPRS_PER_SHADER_ENGINE=1024
TCC_BLOCKS=1
RB_PIPES=1
RB_MASK=0x00000001
GART_PAGE_SIZE=4096
PTE_FRAGMENT_SIZE=2097152
VA_ALIGNMENT=4096
VA_OFFSET=0x8000000
VA_MAX=0x800000000000
HIGH_VA_OFFSET=0xffff800000000000
HIGH_VA_MAX=0xfffffffff8000000
ACCEL_WORKING=1
ADDRESS32_HI=0xffff8000
LIBDRM_GB_ADDR_CONFIG=0x00000142
FW_GFX_ME=0x00000004
FW_GFX_PFP=0x00000003
FW_GFX_MEC=0x00000002
VRAM_TOTAL=0
VRAM_CPU_VISIBLE=0
GTT_TOTAL=5810323456
GTT_USAGE=557838336
```

### Interpretation and limits

- `IDS_FLAGS=0xC` advertises the kernel's TMZ and conformant-trunc-coordinate bits under the Linux AMDGPU UAPI definitions. It does not prove the full set of TMZ allocation/encryption semantics is usable by RADV.
- The `ADDRESS32_HI` value printed by this probe is a userspace calculation from the returned low/high VA limits, matching the libdrm address32-high derivation. It is not an independent `AMDGPU_INFO` query.
- `LIBDRM_GB_ADDR_CONFIG` is obtained through the kernel's whitelisted `AMDGPU_INFO_READ_MMR_REG` path for register offset `0x263e`. Samsung's kernel returns its cached `gb_addr_config` value for this path; this is not a general permission to read arbitrary GPU registers.
- The memory query reports no dedicated VRAM or CPU-visible VRAM heap, and a 5.41 GiB GTT heap. This is consistent with a unified/system-memory configuration, but the exact heap-placement behavior must be checked against the pinned Mesa/RADV memory initialization path before any memory heap is exposed.
- Kernel-reported `WAVEFRONT_SIZE=32` conflicts with the live stock Vulkan shader-core properties previously recorded in this document, which reported a 64-wide wavefront and subgroup size 64 (with subgroup-size-control range 32–64). Do not resolve this discrepancy by choosing one source: these values may describe different hardware layers or semantics, and need a compiler-facing ISA confirmation. In particular, this preflight field is not enough to select ACO wave mode.
- The profile reports one RB pipe and one TCC block. These are raw kernel fields, not a complete graphics/tiling configuration.

### Next source-level gate

The next code review must trace how the pinned Mesa commit handles:
1. family 147 during ASIC identification;
2. DRM minor 42 versus its minimum supported minor;
3. raw GFX/COMPUTE 10.0 normalization and gfx-level classification;
4. zero VRAM with nonzero GTT in `ac_gpu_info.c` and RADV memory heap construction;
5. TMZ flags and the Samsung cached GB address configuration.

No family alias, GFX version rewrite, VRAM fabrication, or compiler-target selection is permitted until each path is backed by hardware-specific evidence and tests.
