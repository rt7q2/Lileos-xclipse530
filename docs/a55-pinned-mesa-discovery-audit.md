# Pinned Mesa RADV discovery audit for A55

**Pinned Mesa:** `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` (official Mesa source mirror)  
**Device:** SM-A556E / Exynos 1480 / Xclipse 530  
**Kernel DRM:** amdgpu-compatible UAPI, DRM 3.42.0  
**Scope:** static source comparison; no command submission.

## Executive result

The A55 meets the pinned commit's DRM version floor exactly. It does **not** pass pinned RADV's hardware identification as-is: the phone reports family 147 and GFX/COMPUTE IP 10.0, while the pinned Mesa source has no family-147 mapping and does not map raw GFX 10.0 to a supported `gfx_level`.

The 3.59 floor mentioned in the broader porting notes belongs to a newer Mesa 26.3 source snapshot, not this pinned CI baseline.

## Exact initialization order and findings

| Stage | Pinned Mesa requirement | A55 evidence | Assessment |
|---|---|---|---|
| DRM identity | DRM major 3 | DRM_IOCTL_VERSION: `amdgpu`, 3.42.0 | Pass |
| DRM floor | minor >= 42 | minor = 42 | Pass, exact boundary |
| Sync provider | non-null basic `wait` callback | host syncobj binary/timeline ioctls pass | Partial; not proof RADV's selected provider callback |
| GPU info | libdrm GPU info query succeeds | AMDGPU DEV_INFO, IP queries and other UAPI operations work | Partial; exact `amdgpu_query_gpu_info` path still needs validation |
| Queue discovery | GFX or COMPUTE queue count nonzero | GFX 4, COMPUTE 3 scheduler-ready rings | Pass at discovery-count level |
| IP version | supported GFX level mapping | raw GFX 10.0 / COMPUTE 10.0 | Fail: no 10.0 mapping in pinned switch |
| Firmware | GFX ME, MEC, PFP query succeeds | kernel implements these firmware query cases; phone values not captured by preflight output yet | ABI path exists; runtime values unrecorded |
| address32_hi | libdrm VA-manager calculation from DEV_INFO | DEV_INFO VA fields available; preflight calculates candidate | Candidate only; compare against libdrm result |
| Memory | AMDGPU_INFO_MEMORY succeeds | kernel implements this query; phone result not captured by preflight output yet | ABI path exists; runtime values unrecorded |
| Chip identity | family/external-rev pair maps to known chip | family 147, external_rev 10 | Fail: no MGFX/family-147 case |

## Source facts

### DRM version gate

At the pinned commit, `src/amd/common/ac_gpu_info.c` rejects only when `info->drm_minor < 42`. It then checks the selected sync provider's `wait` callback. The A55's DRM 3.42.0 meets this gate exactly.

Source:  
https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c

### Queue and IP discovery

The pinned source uses `util_bitcount(ip_info.available_rings)` to populate queue counts. It reads `hw_ip_version_major/minor` when DRM minor is below 48 or the newer discovery version is absent. Its version normalization to 10.3 is explicitly limited to AMD families NV, VGH, RMB, RPL and MDN. Family 147 is not in that list.

The source maps GFX 10.3 to `GFX10_3` and GFX 10.1 to `GFX10`; raw 10.0 reaches the unknown-version failure. The A55 reports raw 10.0 for both GFX and COMPUTE. The COMPUTE count of three is explained by the matching SGPU source's TMZ queue reservation, not by a presumed failed fourth queue; moreover, the mask is not a physical queue bitmap and the normal userspace compute scheduler pool contains queues 1 and 2. See [the exact command-submission audit](a55-command-submission-audit.md).

### Chip identification

The pinned family switch contains AMD family cases SI, CI, KV, VI, CZ, AI, RV, NV, VGH, RMB, RPL, MDN, NV3, PHX, STX and NV4. It does not include family 147/MGFX. The source leaves `info->family = CHIP_UNKNOWN` and returns `AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW` when no mapping is found.

Do not map family 147 to `CHIP_VANGOGH` or Navi based on shared device ID 0x73a0. Samsung's internal `CHIP_VANGOGH_LITE` kernel path is not proof of Mesa `CHIP_VANGOGH` equivalence.

### Firmware and memory query implementation in Samsung kernel

The audited A55 kernel's `amdgpu_kms.c` handles:
- `AMDGPU_INFO_FW_VERSION`, including `AMDGPU_INFO_FW_GFX_ME`, `AMDGPU_INFO_FW_GFX_PFP`, and `AMDGPU_INFO_FW_GFX_MEC`.
- `AMDGPU_INFO_MEMORY`, filling VRAM, CPU-visible VRAM and GTT heap sizes.
- `AMDGPU_INFO_DEV_INFO`, filling low/high VA offsets and limits.

This proves that the query cases exist in the kernel source, not that every returned value is valid or that the exact libdrm/RADV path succeeds on the running firmware.

### address32_hi is a libdrm-derived value

In the pinned RADV path, `amdgpu_sw_info_address32_hi` is a libdrm userspace calculation, not a dedicated kernel ioctl. libdrm initializes low/high VA managers from `virtual_address_offset`, `virtual_address_max`, `high_va_offset`, `high_va_max`, and `virtual_address_alignment`, then returns the upper 32 bits of the inclusive end of the high 32-bit manager if available, otherwise the low 32-bit manager.

The existing `tools/a55_radv_preflight.c` computes a candidate from DEV_INFO. This candidate is useful for comparison but is not a runtime call to libdrm's `amdgpu_query_sw_info`.

Reference implementation:  
https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c  
https://github.com/grate-driver/libdrm/blob/master/amdgpu/amdgpu_device.c

## Engineering decision

1. Keep the official pinned Mesa baseline unchanged as the reference.
2. Do not alter the DRM floor; the A55 already meets the pinned 3.42 gate.
3. Do not add a family alias or force GFX 10.0 to 10.3.
4. Complete a static compiler/register/packet audit for the actual MGFX1_MID EVT0 hardware before selecting an ACO target.
5. Only after the hardware model is defensible, implement a gated MGFX discovery path and run the first controlled userspace submission. No guessed packet or ring is acceptable.

## CI interpretation

A successful Linux or Android build validates only the unmodified upstream baseline and project probes. It does not demonstrate that the A55 is accepted by RADV, that a Vulkan ICD enumerates, or that any GPU command executes.

## libdrm GPU-info initialization read

An additional source audit found that libdrm's `amdgpu_query_gpu_info_init()` performs a legacy `AMDGPU_INFO_READ_MMR_REG` query for `GB_ADDR_CONFIG` at dword offset `0x263e`. For family IDs at or above `AMDGPU_FAMILY_AI=141`, libdrm skips the older per-SE raster/backend and tile-mode register reads; family 147 therefore follows that newer-family branch and reaches the single GB address-config query.

The Samsung A55 kernel's `nv_allowed_read_registers` explicitly whitelists `mmGB_ADDR_CONFIG`. Its `nv_get_register_value()` special-cases that register and returns `adev->gfx.config.gb_addr_config` from cached kernel state for the Vangogh Lite ASIC instead of reading the raw register. The generic `AMDGPU_INFO_READ_MMR_REG` handler brackets the operation with gfx-off control, so this is a bounded standard info query, not a command submission.

The preflight probe now issues the same exact libdrm query (offset `0x263e`, count 1, instance `0xffffffff`, flags 0) and prints `LIBDRM_GB_ADDR_CONFIG`. This closes a gap in the earlier preflight, which queried DEV_INFO and memory but did not exercise this libdrm initialization step. It does not prove the rest of libdrm initialization or GPU submission.

## MGFX compute queue exposure quirk

The raw kernel UAPI count is `COMPUTE available_rings=0x07` (three ready ring structures), but the matching SGPU scheduler policy reserves queue 0 for the ACE dispatch tunnel and queue 3 for TMZ. The ordinary compute scheduler pool contains only physical queues 1 and 2.

The public SM-A5560 Xclipse 530 Vulkan report independently exposes four graphics queues and **two compute-only queues**. This agrees with the SGPU source and is stronger evidence for the userspace queue-family shape than the raw count-derived UAPI mask.

Therefore a future MGFX-specific RADV profile must not blindly expose three ordinary compute queues from `bitcount(0x07)`. It should expose two normal compute queues (while preserving the kernel's context-entity/scheduler mapping) and four graphics queues. This is a device-specific queue policy quirk, not a reason to alter generic AMDGPU behavior.

## Stock Vulkan shader/subgroup runtime evidence (2026-12-24)

The on-device compute probe was run through the Android system loader and Samsung vendor Vulkan HAL. It reports:

- Physical-device subgroup size: **64**.
- Supported subgroup stages: 0x3f.
- Supported subgroup operations: 0x6ff.
- Maximum compute workgroup invocations: 1024.
- A real compute dispatch completed and wrote the expected 0x00c0ffee sentinel.
- VK_AMD_shader_info statistics query succeeds: 3 VGPRs and 12 SGPRs for the tiny sentinel shader.
- VK_KHR_pipeline_executable_properties and its feature are advertised; executable metadata/statistics queries succeed.
- The KHR executable record reports subgroupSize=1, conflicting with the physical-device subgroup property of 64. Treat that per-executable field as unreliable for this vendor implementation until independently corroborated; do not use it as the compiler wave size.
- AMD disassembly and binary queries provide no shader code (DISASSEMBLY result -13; BINARY result -8). The KHR internal-representation query returns one record named ISA.cs, but isText=false and dataSize=0; there is no retrievable ISA payload.

This is stock-driver evidence only. It confirms the advertised Vulkan subgroup size and a working compute path on Samsung's implementation. It does not establish the exact machine ISA, wavefront execution behavior of a custom shader, or ACO compatibility.
