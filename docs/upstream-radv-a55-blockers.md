# Upstream RADV blockers on the Galaxy A55

**Audit target:** official Mesa commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`.

**Device:** Samsung Galaxy A55 SM-A556E / Exynos 1480 / Xclipse 530.

This is a source-level audit, not a compatibility patch.

## Confirmed device identity and lifecycle evidence

- DRM node: `/dev/dri/renderD128`; reported driver: `amdgpu`, DRM version 3.42.0.
- Device ID: `0x73a0`; kernel family ID: `147`; external revision: `10`.
- Chip revision: `0x01300100`, decoded by Samsung's kernel as MGFX1_MID EVT0.
- Raw GFX and COMPUTE IP version reported by the phone: `10.0`.
- User-run hardware probes confirm one 4 KiB GTT GEM create/close and one 4 KiB GEM + context + GPUVA map/unmap/destroy lifecycle.
- User-run syncobj probe confirms successful host-side binary and timeline syncobj create/signal/wait/destroy operations, plus conversion to sync files for both types.

The lifecycle results are recorded separately in `a55-gem-probe.md` and `a55-vm-probe.md`. The syncobj result is host synchronization evidence only: it does not establish GPU fence signaling, queue submission, or command completion.

## Queue discovery and command-submission evidence

The apparent ring-mask conflict is resolved by the archived read-only preflight and the exact Samsung SGPU source audit: GFX reports `available_rings=0x0f`, COMPUTE reports `0x07`. The SGPU scheduler source explains the three-bit compute count: queue 0 is the ACE dispatch tunnel, queue 3 is reserved for TMZ, and ordinary compute scheduling uses queues 1 and 2. Do not interpret the mask as three ordinary compute queues.

The bounded userspace CS probe has also been run on the handset: GFX and normal-priority COMPUTE submissions both completed, their fences were waited, and the mapped GTT writeback sentinel was verified. This is materially stronger than GEM/VM/context/syncobj lifecycle tests. It proves a bounded raw packet submission path through Samsung SGPU, but it does not prove RADV winsys compatibility, shader execution, or ACO code generation.

The exact packet used by the probe is a 32-byte `PACKET3_WRITE_DATA` memory write matching the form used by Samsung's own ring self-test. It is not a shader dispatch and must not be presented as one.

## Pinned Mesa source findings

Source: `src/amd/common/ac_gpu_info.c` at the pinned commit.

1. **DRM floor:** the source accepts DRM 3.42 or newer.
2. **Synchronization:** it requires the selected sync provider's basic `wait` callback to be non-null. The phone's successful binary/timeline syncobj ioctls are useful evidence for the kernel syncobj interface, but do not prove that RADV selects a compatible provider or that GPU fences signal correctly.
3. **IP discovery:** on DRM minor 42, it reads `hw_ip_version_major/minor`; the `ip_discovery_version` path is used only from DRM 3.48 when populated.
4. **Firmware:** it requires successful GFX ME, GFX MEC, and GFX PFP firmware-version queries.
5. **Address space and memory:** it requires `amdgpu_sw_info_address32_hi` and `AMDGPU_INFO_MEMORY`.
6. **Family identification:** the family switch includes standard AMD families such as NV, VGH, RMB, RPL, MDN, PHX and STX, but no Samsung MGFX family 147. An unmodified run with family 147 reaches `CHIP_UNKNOWN` and returns `AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW`.
7. **GFX version:** the pinned source maps 10.3 to `GFX10_3` and 10.1 to `GFX10`; raw 10.0 is not mapped by the final gfx-level switch.

The source does contain an IP-version normalization rule that sets minor version 3 for AMD families NV, VGH, RMB, RPL and MDN. It does not include Samsung family 147. Therefore that normalization does not solve the A55 case.

## Why a one-line alias is unsafe

The A55 kernel's internal `CHIP_VANGOGH_LITE` label and AMD-derived `gfx_v10_0` / `gmc_v10_0` code paths are not equivalent to Mesa's `CHIP_VANGOGH` identity. Mapping family 147 to VANGOGH would select many coupled assumptions: shader compiler target, register programming, cache and memory behavior, workarounds, surface layout, and feature exposure.

Likewise, changing raw 10.0 to 10.3 would only make one discovery field pass. It would not prove the ISA, packet encoding, descriptor formats, register map, or ACO lowering are compatible.

The external Xclipse port's split command-processor/shader-core model remains an empirical research reference only. No code or binary from it is imported.

## Next engineering gates

1. Re-query and reconcile GFX/COMPUTE `available_rings` on the phone.
2. Compare host syncobj behavior with the exact DRM sync provider path selected by pinned Mesa; then establish GPU fence signaling through a safe, bounded submission test.
3. Audit the pinned Mesa winsys submission path and compare every ioctl/IB/fence requirement against the Samsung SGPU UAPI implementation.
4. Establish a source-backed MGFX1 shader ISA/compiler target and exact register/packet model before enabling ACO.
5. Only then implement a separately gated MGFX1 backend; do not expose Vulkan features by guessing.

## References

- Pinned official Mesa source, `ac_gpu_info.c`:
  https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c
- Linux AMDGPU DRM UAPI:
  https://android.googlesource.com/kernel/common/+/refs/tags/android14-6.1-2023-12_r4/include/uapi/drm/amdgpu_drm.h
- Samsung A55 kernel SGPU sources:
  https://github.com/exynos1480/android_kernel_samsung_a55x/tree/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu
