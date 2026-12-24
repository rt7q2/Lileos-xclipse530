# A55 command-submission path audit

**Target:** Galaxy A55 / Exynos 1480 / Xclipse 530 (MGFX1_MID EVT0)  
**Kernel source audited:** Samsung `exynos1480/android_kernel_samsung_a55x`, branch `A556BXXUEDZE4`  
**Scope:** source-level audit only. No command buffer was submitted by this audit.

## What the phone has now reported

The read-only DRM IP probe reports:

- one GFX IP instance, version 10.0, `available_rings = 0x0f`;
- one COMPUTE IP instance, version 10.0, `available_rings = 0x07`;
- GFX and COMPUTE IB start/size alignment of 32 bytes;
- DMA count zero;
- binary and timeline syncobj capabilities set.

Separate user-run tests established a 4 KiB GTT GEM lifecycle, context create/destroy, GPUVA map/unmap, and host-side binary/timeline syncobj operations. None submitted GPU work.

## Kernel command submission ABI

Samsung's A55 kernel exposes the standard AMDGPU UAPI command submission interface:

- `DRM_IOCTL_AMDGPU_CS` uses command number `DRM_AMDGPU_CS = 0x04`.
- The CS request carries a context ID, BO-list handle, chunk count, and userspace pointer to chunk pointers.
- An IB chunk carries `va_start`, `ib_bytes`, `ip_type`, `ip_instance`, and `ring`.
- The kernel parser resolves the context entity for the exact `(ip_type, ip_instance, ring)` tuple.
- It rejects the submission if that entity has no scheduler run queue.
- It obtains the IB from the supplied GPU VA, validates/maps the referenced BOs, handles VM dependencies, and only then queues the job to the DRM scheduler.
- The returned CS handle is a per-context sequence; completion must be waited separately with the AMDGPU wait-CS path or an equivalent fence path.

This means a successful context ioctl or nonzero IP ring mask is not equivalent to a successful CS. The CS path adds several independent requirements: a valid scheduler entity, a BO residency list, a correctly mapped IB, valid packet contents for the selected ring, scheduler acceptance, and an observable completion fence.

## Samsung Vangogh Lite queue topology

The SGPU `gfx_v10_0_sw_init()` path has an explicit `CHIP_VANGOGH_LITE` branch:

- GFX ME topology: 1 ME, 1 pipe, 4 queues.
- Compute MEC topology: 1 MEC, 1 pipe, 4 queues.
- The kernel comment identifies four queues on pipe 0 for each block.
- For `CHIP_VANGOGH_LITE`, the kernel installs `gfx_v10_0_pio_map_queue` and `gfx_v10_0_pio_unmap_queue` for the compute/KCQ path.
- The PIO map routine selects the ring's ME/pipe/queue, sets `cp_hqd_active = 1`, calls the kernel's KIQ-register programming helper, and restores the default GRBM selection.
- The Vangogh Lite path skips KIQ ring initialization/finalization in the shown software-init path.

The generic AMDGPU context layer declares one GFX entity and four COMPUTE entities. It accepts only instance zero and validates the ring index against those entity counts. This establishes the UAPI ring-index bounds (GFX ring 0; COMPUTE indices 0–3), **not** that all indices are active or that userspace should select a particular physical queue. The current masks (GFX 0x0f, COMPUTE 0x07) are availability bitfields; their precise mapping to all kernel scheduler entities must not be guessed from the masks alone.

## Critical implementation consequence

Do not implement the first CS test by sending a guessed graphics/compute packet or by assuming ring zero is safe merely because it is in range. The kernel source proves the PIO queue-management path and the CS ABI, but this audit has not yet traced every enabled queue bit through ring initialization, scheduler entity binding, and the target ring's `parse_cs` / `emit_fence` operations.

A minimally invasive future submission test should be separately reviewed and bounded. It must:
1. use one 4 KiB GTT BO, one context, one BO-list entry, and one explicitly selected IP/ring;
2. initialize and map a known-valid IB using the kernel's required CPU/GPU synchronization semantics;
3. submit only a verified harmless packet sequence for that exact engine;
4. use a short bounded completion wait and report the kernel reset/context status if it times out;
5. clean up context, BO-list, VA mapping, and GEM handle on every path.

Until the queue-to-scheduler and packet/fence paths are fully traced, **no CS probe is being presented as safe or ready to run**.

## Source locations

- [Samsung AMDGPU CS parser](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/amd/amdgpu/amdgpu_cs.c)
  - `amdgpu_cs_job_idx()`: scheduler entity lookup and null run-queue rejection.
  - `amdgpu_cs_p1_ib()`: IB chunk handling and BO/IB setup.
  - `amdgpu_cs_submit()`: job arm, fence tracking, scheduler queueing.
  - `amdgpu_cs_wait_ioctl()`: completion wait path.
- [Samsung AMDGPU context handling](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/amd/amdgpu/amdgpu_ctx.c)
  - `amdgpu_ctx_num_entities[]`: one GFX entity, four COMPUTE entities.
  - `amdgpu_ctx_get_entity()`: instance and ring bounds.
- [Samsung SGPU GFX 10.0 implementation](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c)
  - `gfx_v10_0_sw_init()`: Vangogh Lite ME/MEC topology and queue setup.
  - `gfx_v10_0_pio_map_queue()`: Vangogh Lite queue mapping.
  - `gfx_v10_0_mec_init()`: PIO mapping hook for Vangogh Lite.
- [Samsung AMDGPU DRM UAPI](https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/include/uapi/drm/amdgpu_drm.h)
  - CS, IB chunk, BO-list, and wait-CS structures/ioctls.

No source or binary from another RADV fork was imported. This document records source findings only; it does not claim GPU submission or Vulkan support.


## What the reported ring masks actually mean (important refinement)

The Samsung `amdgpu_hw_ip_info()` implementation in `drivers/gpu/drm/amd/amdgpu/amdgpu_kms.c` does **not** expose the raw physical queue bitmap. For GFX and COMPUTE it:

1. Iterates the corresponding ring array.
2. Counts entries whose `ring->sched.ready` flag is true.
3. Clamps that count to `amdgpu_ctx_num_entities[hw_ip]`.
4. Encodes the count as `available_rings = (1 << num_rings) - 1`.

Therefore this phone's values mean:

- GFX `0x0f`: four GFX scheduler-ready ring instances were counted.
- COMPUTE `0x07`: three COMPUTE scheduler-ready ring instances were counted.
- They do **not** prove that the physical queues corresponding to bit positions 0–3 or 0–2 are exactly those ready; if a ring-array hole exists, the count-based mask loses that identity.
- The separate `GFX_COUNT=1` / `COMPUTE_COUNT=1` values are IP-block instance counts, not ring counts.

Samsung `gfx_v10_0_early_init()` initializes the configured array capacities to four GFX and four COMPUTE rings for Vangogh Lite. Later `gfx_v10_0_sw_init()` sets the one-ME/one-pipe/four-queue topology and initializes rings from enabled queue bitmaps. The read-only IP-info result consequently indicates one of the four configured compute ring slots did not contribute to the scheduler-ready count at query time, but does not identify which slot or why. The kernel log may expose the missing detail.

This is a stronger and more precise interpretation than treating `available_rings` as a direct physical queue bitmap. It is also why the next probe collects only relevant kernel log messages and DRM sysfs identity; it does not attempt to guess or submit to a physical queue.


## Meaning of `sched.ready`: a kernel ring self-test has passed

The audited kernel's `amdgpu_ring_test_helper()` calls `amdgpu_ring_test_ring()` and sets:

```c
ring->sched.ready = !r;
```

The Vangogh Lite `gfx_v10_0_ring_test_ring()` implementation emits a `PACKET3_WRITE_DATA` packet to write a scratch register, then polls that register for the expected value. On timeout it returns `-ETIMEDOUT`; the ring is not marked ready.

This changes the strength of the phone's IP-info result:

- GFX `available_rings=0x0f` means four GFX ring array entries passed the kernel's ring self-test and were marked scheduler-ready.
- COMPUTE `available_rings=0x07` means three COMPUTE ring array entries passed that ring self-test and were marked scheduler-ready.
- This is real kernel-side command-processor activity, not merely advertised static topology. It is evidence that the SGPU kernel can execute its small ring-test packet on those ready ring instances.
- The count-derived mask still does not preserve the identity of a missing ring if the ready entries were non-contiguous.
- The ring self-test is **not** the same as a userspace `DRM_IOCTL_AMDGPU_CS` submission, a userspace IB execution, a RADV command buffer, or a Vulkan shader dispatch.

The separate `gfx_v10_0_ring_test_ib()` function constructs an IB containing `PACKET3_WRITE_DATA`, submits it through the kernel's `amdgpu_ib_schedule()`, waits on a DMA fence, and checks a writeback value. The fact that `available_rings` counts `sched.ready` does not, by itself, establish that this IB test passed on every ring. The kernel's boot log is the next evidence source for ring-test and IB-test outcomes.

**Updated assessment:** kernel-side ring execution is partially demonstrated by the ready-ring counts. User-originated CS submission and completion remain untested.
