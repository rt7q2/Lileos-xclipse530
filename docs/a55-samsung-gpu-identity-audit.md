# SM-A556E SGPU identity: kernel ASIC versus DRM family

This audit records the exact identity tuple read from the user's SM-A556E and cross-checks its bit fields against the public Samsung A55 kernel source. It is a hardware-identification audit, not a compiler-target declaration.

## Observed on the handset

The user's read-only DRM query on `/dev/dri/renderD128` reported:

- DRM driver name `amdgpu`, version `3.42.0`.
- DRM device ID `0x73a0`.
- DRM `family_id=147`.
- `chip_rev=0x01300100`.
- GFX and COMPUTE IP block versions `10.0`.
- One shader engine, one shader array per engine, two active CUs.

These are direct device-query results already recorded in the repository's A55 hardware profile.

## Cross-check against Samsung's A55 kernel source

The public kernel tree is `exynos1480/android_kernel_samsung_a55x`, branch `A556BXXUEDZE4`.

In `drivers/gpu/drm/samsung/gpu/sgpu/amdgpu.h`, Samsung defines:

- `MGFX_GEN(gcr)` as bits 31:24.
- `MGFX_MOD(gcr)` as bits 23:16.
- `MGFX_EVT(gcr)` as bits 15:8.
- `MGFX_MINOR(gcr)` as bits 7:0.
- `AMDGPU_IS_MGFX1_MID(gcr)` as model `0x30` and generation `1`.
- `AMDGPU_IS_EVT0(gcr)` as EVT field value `1`.
- `AMDGPU_IS_MGFX1_MID_EVT0(gcr)` as the combination of those predicates.

Decoding the handset's `0x01300100` using those exact masks:

| Field | Extracted value | Kernel predicate |
|---|---:|---|
| Generation | `0x01` | MGFX1 |
| Model | `0x30` | MID |
| EVT | `0x01` | EVT0 |
| Minor | `0x00` | 0 |

Therefore the chip revision matches Samsung's `MGFX1_MID_EVT0` predicate exactly. The EVT0 predicate's encoded field is 1; it is not a zero-valued EVT field.

Samsung's `drivers/gpu/drm/samsung/gpu/sgpu/nv.c` includes the `gc/gc_10_4_0_*` register headers and the `gfx_v10_0`, `gmc_v10_0`, `mmhub_v2_0`, and `nbio_v2_3` implementation headers. The SGPU driver source also declares DRM KMS version 3.42. These details corroborate the observed kernel ABI and register-family implementation.

Source references:

- [Samsung A55 SGPU amdgpu.h](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu.h)
- [Samsung A55 SGPU nv.c](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/nv.c)
- [Samsung A55 SGPU amdgpu_drv.c](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_drv.c)

## Keep the namespaces separate

The values `CHIP_VANGOGH_LITE`, `AMDGPU_FAMILY_XCLIPSE=147`, and `MGFX1_MID_EVT0` describe different identity layers:

- `CHIP_VANGOGH_LITE` is the SGPU kernel's ASIC enum / firmware naming family.
- `AMDGPU_FAMILY_XCLIPSE` is the DRM UAPI family value reported by the handset.
- `MGFX1_MID_EVT0` is the model/revision predicate derived from `chip_rev`.

They are not interchangeable identifiers and should not be collapsed into a single guessed Mesa `CHIP_*` target.

## What this audit does not prove

- The kernel IP-block version `10.0` is not a shader compiler target.
- The presence of `gc_10_4_0` register headers does not prove that ACO's `gfx1030` target is instruction-compatible.
- Kernel command submission, GEM/VM probes, and the stock Vulkan property query do not reveal the ISA or validate RADV shader code.
- No Mesa family alias, GFX target mapping, or Vulkan feature enablement is justified by this identity audit alone.

The implementation must retain `shader_isa_known=false` until independent instruction-level evidence and a working shader execution test are available.


## Additional kernel-path findings

The same Samsung source branch shows why the three identity layers must remain separate:

- `drivers/gpu/drm/samsung/gpu/sgpu/nv.c` selects `CHIP_VANGOGH_LITE` as the ASIC implementation and computes the DRM family from `grbm_chip_rev`: generation 1 or 2 returns the internal `AMDGPU_FAMILY_MGFX`; generation 0 returns `AMDGPU_FAMILY_VGH`.
- For generation 1, `nv.c` sets `external_rev_id=0x0A` for the MGFX1 path. The A55's `0x01300100` is generation 1.
- `drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c` uses the `gc_10_4_0` register definitions. For MGFX generations 1 and 2, its early initialization reads `mmCC_GC_SHADER_ARRAY_CONFIG` to determine WGP count rather than trusting the GPU-info firmware field.
- The same file contains an explicit `AMDGPU_IS_MGFX1_MID_EVT0` workaround path that programs `mmGL2C_CTRL3` and `mmGL2C_CTRL4`. This is evidence of a distinct MGFX1_MID_EVT0 hardware path, not evidence that it is interchangeable with a retail Navi ASIC.
- The Samsung UAPI header `include/uapi/drm/amdgpu_drm.h` lists family constants 144, 145, 146, then 148; it does not assign a public UAPI name to numeric 147. The kernel's internal `AMDGPU_FAMILY_MGFX` is what its family-selection code returns, while the user's live DRM query reports numeric 147. Some external userspace reports call that value XCLIPSE. Keep the raw numeric observation and internal kernel symbol explicit; do not assume the missing public UAPI constant supplies a Mesa ASIC target.

These source paths are from Samsung's A55 kernel branch, not from another userspace Xclipse port. They are used as hardware evidence only; no source code is copied into this project.

Additional source references:

- [Samsung SGPU family selection in nv.c](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/nv.c)
- [Samsung SGPU GFX 10.0 initialization](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c)
- [Samsung AMDGPU DRM UAPI family values](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/include/uapi/drm/amdgpu_drm.h)

## Updated implementation constraints

1. Preserve raw `family_id=147` as observed, but do not label it with a Mesa `CHIP_*` ASIC.
2. Keep `CHIP_VANGOGH_LITE` as the kernel ASIC/firmware implementation label only.
3. Model `MGFX1_MID_EVT0` as the exact silicon revision class derived from `chip_rev`.
4. Use the Samsung kernel's WGP discovery and workaround paths as a checklist for an independent hardware description, not as permission to import register values into Mesa without validation.
5. Continue to leave the compiler target unknown. The kernel's GC 10.4 register map and IP block version 10.0 do not, by themselves, prove ACO instruction-set compatibility.


## Pinned Mesa rejection path (commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`)

A line-level audit of the official pinned `src/amd/common/ac_gpu_info.c` reveals two sequential identity gates:

1. Mesa initializes the ASIC to `CHIP_UNKNOWN`, then switches on the UAPI family. Its `FAMILY_VGH` case identifies a `VANGOGH` ASIC only when the reported family is the Mesa VGH family. The pinned Mesa family header defines `FAMILY_VGH=0x90` (144); the A55 reports family 147. Family 147 is not defined in this pinned Mesa header. Therefore, the A55's raw family value does not enter the VGH case, even though Samsung's kernel internally labels its ASIC implementation `CHIP_VANGOGH_LITE`.
2. Mesa's IP-version normalization forces GFX/COMPUTE minor version 3 for `FAMILY_VGH`, `FAMILY_NV`, `FAMILY_RMB`, `FAMILY_RPL`, and `FAMILY_MDN`. The A55's family 147 matches none of those conditions. The reported IP version remains 10.0.
3. The subsequent gfx-level classifier accepts GFX 10.3 as `GFX10_3` and GFX 10.1 as `GFX10`, but has no GFX 10.0 branch. It therefore returns `AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW` for the observed 10.0 version even if the earlier family gate were bypassed.

This makes the bring-up order explicit: **family recognition and IP normalization must be implemented from validated MGFX evidence before the gfx-level gate can be addressed.** Adding only a family alias would still leave GFX 10.0 rejected; forcing 10.0 to 10.3 would silently enable a compiler target without proof.

The audit script `tools/audit_mesa_mgfx1_gates.py` now checks the numeric family mismatch against the pinned Mesa family header, the VGH-only correction path, the absent GFX 10.0 mapping, and the firmware-query requirements. It fails closed if the upstream source changes.

Official pinned source:

- [Mesa ac_gpu_info.c at the pinned commit](https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c)
- [Mesa amdgpu_asic_addr.h at the pinned commit](https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/addrlib/src/amdgpu_asic_addr.h)

These are upstream control-flow findings, not an implementation patch. No Mesa identity or ISA mapping has been changed.
