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


## Meaning of scheduler-ready state

The `sched.ready` flag is initially set by the ring self-test and can later be cleared by the separate IB self-test. See the correction below for the exact distinction.


## Correction: why COMPUTE reports three scheduler-ready rings

The `available_rings` count is the number of ring array entries whose `sched.ready` flag is true; it is not a direct physical queue bitmap and it is not a count of successful userspace submissions.

The Samsung Vangogh Lite source provides two distinct stages:

1. `gfx_v10_0_cp_resume()` calls `amdgpu_ring_test_helper()` for each configured GFX and COMPUTE ring. This ring test writes a scratch register through the ring and polls for the expected value. A failure returns an error from CP resume.
2. `amdgpu_ib_ring_tests()` later tests IB execution on each scheduler-ready ring. If an IB test fails, it explicitly sets `ring->sched.ready = false`, logs `IB test failed on <ring>`, and disables that ring for scheduler use. A failed non-primary ring does not necessarily disable the whole GPU.

The source configures four compute rings and the queue-acquire policy selects up to four compute queues for this Vangogh Lite topology. The phone's `COMPUTE_AVAILABLE_RINGS=0x07` therefore indicates three scheduler-ready compute ring entries at query time. A plausible explanation is that one ring was disabled by the later IB self-test, but this is **not proven** by the current logs. The count-based mask does not identify the failed ring slot.

The previous statement that the count itself proves all three rings passed the kernel's initial ring test was too strong. The accurate claim is that three entries remained scheduler-ready after the driver's readiness/self-test handling. The kernel log should be checked specifically for `IB test failed`, `ring .* test failed`, and queue initialization errors. Absence of such messages in a filtered/truncated log is not proof that no failure occurred.

## Delayed IB self-test timing and interpretation

The kernel's `amdgpu_device_delayed_init_work_handler()` invokes `amdgpu_ib_ring_tests()` from delayed work queued after `amdgpu_device_ip_late_init()` (and queued again after resume). This is a later stage than the SGPU CP ring tests in `gfx_v10_0_cp_resume()`.

For COMPUTE specifically, `amdgpu_kms.c` counts `adev->gfx.compute_ring[i].sched.ready` over `adev->gfx.num_compute_rings`. The Vangogh Lite early-init path sets that array count to four; `amdgpu_gfx_compute_queue_acquire()` claims up to four queues for the one-pipe/four-queue topology; `gfx_v10_0_kcq_resume()` marks each initialized compute ring scheduler-ready after KCQ enable. The later IB self-test can then clear readiness on a failed ring.

This makes a failed delayed IB self-test a source-supported explanation for a 3-of-4 COMPUTE count, but it remains unconfirmed on this handset. A failed IB test emits a device error containing `IB test failed on <ring>`; successful tests are only logged at DRM debug level. The currently supplied filtered `dmesg` output contains neither, but it was captured long after boot (the displayed kernel timestamps are around 84,000 seconds), so log rotation or unavailable persistent logs can explain why the original test record is absent. No-match is not evidence of a successful test.

The updated read-only `tools/a55_sgpu_status.sh` additionally checks Android's kernel log buffer, pstore, and `/proc/last_kmsg` where exposed. It does not mount debugfs or submit work.

## CI validation of the investigation tools

GitHub Actions run [51615320427](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51615320427), for commit `3d44661d56e5b3da20ff038f5c9eb2b7d96d9431`, completed successfully for both Linux RADV baseline and Android arm64 RADV cross-build jobs. This validates compilation of the pinned upstream baseline and probe artifacts only; it does not validate Xclipse 530 support or GPU execution on the A55.

Further source check: `gfx_v10_0_ring_funcs_compute` explicitly supplies both `.test_ring = gfx_v10_0_ring_test_ring` and `.test_ib = gfx_v10_0_ring_test_ib`. Thus the compute ring class is not skipped by the generic delayed IB test due to a missing `test_ib` callback. `amdgpu_ib_ring_tests()` iterates the device's registered ring list and only skips rings that are not scheduler-ready or have no test callback (plus the MES/KIQ special case, which is not the Vangogh Lite compute ring path).

This still does not prove which ring was disabled: the kernel UAPI reports only the count after clamping, and the failure record may no longer be in the volatile log buffer. The next diagnostic should recover the original kernel error if persistent logs retained it; it should not attempt a speculative CS submission.