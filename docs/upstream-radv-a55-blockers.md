# Upstream RADV blockers on the Galaxy A55

**Audit target:** official Mesa commit
`a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`

**Device evidence:** user-run, read-only probes on
`/dev/dri/renderD128` of a Samsung Galaxy A55 SM-A556E.

This document records source-level blockers. It is not a compatibility patch.

## Confirmed kernel-reported data

- DRM identity: `amdgpu`, version `3.42.0`.
- Device ID: `0x73a0`.
- Family ID: `147`; external revision: `10`.
- GFX IP: one instance, version `10.0`, available rings `0x0f`.
- COMPUTE IP: one instance, version `10.0`, available rings `0x07`.
- DMA IP count: zero reported.
- GFX and COMPUTE capability flags: zero.
- IB start and size alignment: 32 bytes.
- Two active CUs; one shader engine and one shader array.
- DRM advertises basic and timeline syncobj capability bits.

These are metadata returned by the kernel. Ring masks and capability bits do not prove queue submission or fence correctness.

## What the pinned upstream source requires

In `src/amd/common/ac_gpu_info.c`, this Mesa revision:

1. Accepts DRM 3.42 or newer.
2. Requires the selected sync provider to have a non-null basic `wait` callback.
3. Enumerates each IP using `AMDGPU_INFO_HW_IP_INFO`; with DRM 3.42 (below DRM 3.48), it uses `hw_ip_version_major/minor` rather than `ip_discovery_version`.
4. Requires firmware-version queries for GFX ME, GFX MEC, and GFX PFP.
5. Requires libdrm's `amdgpu_sw_info_address32_hi` value.
6. Requires `AMDGPU_INFO_MEMORY`.
7. Maps the reported kernel family/external revision to a Mesa chip, then maps the GFX IP version to a Mesa `gfx_level`.

The A55 meets the numeric DRM 3.42 floor, and the kernel advertises syncobj support. Neither fact proves the required sync provider's wait callback is present.

## Two independent upstream discovery blockers

### 1. Family 147 is not mapped

The pinned source's `device_info.family` switch has no case for 147. If the observed family value reaches this code, the source leaves the chip as `CHIP_UNKNOWN` and returns `AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW`.

The device ID `0x73a0` and external revision `10` are not sufficient grounds to alias the chip to a desktop ASIC. Such an alias would implicitly select register maps, workarounds, cache/topology assumptions, memory behavior, and compiler features that have not been validated.

### 2. Kernel-reported GFX IP 10.0 needs an MGFX-specific interpretation

The same source maps GFX 10.3 to `GFX10_3` and GFX 10.1 to `GFX10`, but does not map GFX 10.0. The phone reports exactly 10.0. That is a real blocker for unmodified upstream discovery.

Further investigation resolved the apparent contradiction: Samsung's A55 kernel identifies the device as MGFX1_MID from `chip_revision=0x01300100`, and a public reverse-engineered Xclipse RADV port treats Samsung's raw 10.0 report as a kernel reporting quirk. It routes the command processor through a GFX10.3 compatibility level while separately selecting a GFX11 shader-core path. This is empirical reverse-engineering, not a generic upstream rule and not proof that Xclipse implements all desktop GFX11 capabilities.

For this project, do not blindly alias the device to a desktop Navi chip. Add an explicit MGFX1 target with separate command-processor and shader-core properties, and validate every dependent compiler/register path.

## Firmware and address-space preflight

The current read-only probe additionally queries:

- GFX ME, GFX PFP, and GFX MEC firmware version/feature metadata.
- `AMDGPU_INFO_ACCEL_WORKING`, which libdrm checks during AMDGPU device initialization.
- The VA offset/max and high-VA offset/max fields.
- The libdrm-compatible `address32_hi` calculation derived from the returned VA ranges.

It also reads memory heap information. It does not allocate memory, create a context or syncobj, read registers, submit commands, or run a GPU workload.

## Engineering conclusion

The existing AMDGPU query ABI is real and usable for read-only metadata on this device. That is a strong starting point, but upstream RADV does not currently recognize this device's family or GFX version.

The next step is not to force a family alias or change an upstream version check. It is to collect the missing firmware/VA results, then establish the actual Xclipse 530 ISA, register map, shader compiler target, memory/tiling rules, and queue semantics from reliable technical evidence. Only then can an independent hardware-support patch be designed and tested.

## References

- Pinned official Mesa source, `ac_gpu_info.c`:
  https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c
- Linux 6.1 AMDGPU DRM UAPI:
  https://android.googlesource.com/kernel/common/+/refs/tags/android14-6.1-2023-12_r4/include/uapi/drm/amdgpu_drm.h
- libdrm AMDGPU VA-manager initialization and `address32_hi` calculation:
  https://github.com/grate-driver/libdrm/blob/master/amdgpu/amdgpu_device.c
