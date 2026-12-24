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
