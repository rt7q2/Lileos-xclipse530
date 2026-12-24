# A55 RADV preflight

This is a read-only compatibility inventory for the Galaxy A55 render node. It is
not a renderer test and does not claim RADV support.

## Queries

`tools/a55_radv_preflight.c` queries only:

- `AMDGPU_INFO_ACCEL_WORKING`
- `AMDGPU_INFO_DEV_INFO`
- `AMDGPU_INFO_FW_VERSION` for GFX ME, GFX PFP, and GFX MEC
- `AMDGPU_INFO_MEMORY`

It does not create GEM objects, GPU virtual-memory mappings, contexts, syncobjs,
or command submissions. It does not read MMIO registers.

## Why these fields matter

The pinned upstream Mesa RADV initialization path consumes device information,
the GFX ME/MEC/PFP firmware metadata, the libdrm `address32_hi` software
query, memory information, and chip identification. A successful ioctl proves
only that the kernel answered that query; it does not prove command submission,
shader execution, synchronization correctness, or rendering.

The preflight prints `HIGH_VA_OFFSET` and `HIGH_VA_MAX`, then mirrors libdrm's
read-only `address32_hi` calculation from its VA-manager limits. This is a
calculated compatibility value, not a new kernel ioctl.

## Current known A55 observations

The device previously reported:

- DRM driver name `amdgpu`, version `3.42.0`
- Device ID `0x73a0`, family ID `147`, external revision `10`
- One GFX IP instance and one COMPUTE IP instance, both reported as IP 10.0
- Two active CUs, one shader engine, one shader array, wavefront size 32
- GTT total about 5.54 GiB and dedicated VRAM total reported as zero
- Syncobj and timeline-syncobj capability bits advertised by DRM

These are kernel-reported metadata. In particular, family ID 147 is not mapped
by the pinned upstream Mesa baseline, and the reported IP version does not by
itself establish ISA or register-map compatibility.

## Next gate

Use the firmware and address-space results to decide whether the stock RADV
device-discovery path can proceed. Only after discovery is understood should
the project consider any controlled allocation/VM/context tests. Queue
submission remains out of scope until the kernel's submission and fence
semantics are independently established.


## Host-side syncobj probe

`tools/a55_syncobj_probe.c` is a separate, bounded test of the DRM syncobj UAPI.
It creates one temporary binary syncobj and one temporary timeline syncobj,
signals each from the CPU, waits for the signaled state, and destroys both.

It does **not** allocate GEM buffers, create a GPU VM or context, read MMIO,
submit command buffers, or execute shaders. A pass validates host-side
create/signal/wait/destroy semantics only; it does not validate GPU-generated
fences or queue submission.

The probe compiled as an Android AArch64 PIE executable with
`/system/bin/linker64` as its interpreter. Artifact:

https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51604904175/artifacts/17774249783

After extracting the artifact on the phone, run it as root:

```sh
su -c 'chmod 755 /data/local/tmp/a55-syncobj-probe && /data/local/tmp/a55-syncobj-probe'
```

Expected output fields include `BINARY_SYNC`, `TIMELINE_SYNC`, and
`GPU_SUBMISSION=NOT_TESTED`. Preserve the full output, including any errno
values. A failure is useful evidence; do not retry by submitting GPU work.

## Additional libdrm initialization query

The probe also mirrors libdrm's exact legacy `GB_ADDR_CONFIG` query: `AMDGPU_INFO_READ_MMR_REG`, dword offset `0x263e`, one value, instance `0xffffffff`, flags zero. The Samsung kernel source whitelists this register and returns its cached `adev->gfx.config.gb_addr_config` value for the Vangogh Lite ASIC. The ioctl temporarily brackets the query with gfx-off control, but does not submit a command buffer or read an arbitrary register. Its result is printed as `LIBDRM_GB_ADDR_CONFIG`.
