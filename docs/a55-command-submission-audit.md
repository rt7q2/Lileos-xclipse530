# A55 command-submission path audit

**Target:** Galaxy A55 SM-A556E / Exynos 1480 / Xclipse 530 (MGFX1_MID EVT0)  
**Matching kernel source:** `unthenamed/A556EXXUIEZJ1`, branch `main`, commit `f4f399eaa166483ff58258ae409fefe6ab222e05`  
**Scope:** exact-firmware source audit only. No userspace command buffer was submitted.

## Device evidence

The phone's read-only DRM probe reported:

- one GFX IP block instance, IP version 10.0, `available_rings = 0x0f`;
- one COMPUTE IP block instance, IP version 10.0, `available_rings = 0x07`;
- GFX and COMPUTE IB start/size alignment of 32 bytes;
- DMA count zero.

Separate phone probes established GTT GEM create/close, context create/destroy, GPUVA map/unmap, and host-side binary/timeline syncobj operations. Those operations did not submit GPU work.

## Critical source-selection correction

The Samsung kernel builds its SGPU driver from **SGPU-local AMDGPU source files**, not the generic copies under `drivers/gpu/drm/amd/amdgpu/`. The matching firmware source's `drivers/gpu/drm/samsung/gpu/sgpu/Makefile` explicitly compiles local `amdgpu_ctx.o`, `amdgpu_kms.o`, `amdgpu_cs.o`, `amdgpu_ring.o`, and other SGPU-local objects.

The SGPU-local `amdgpu_ctx.c` defines:

- `AMDGPU_HW_IP_GFX`: 4 context entities.
- `AMDGPU_HW_IP_COMPUTE`: 4 context entities.

An earlier comparison against the generic AMDGPU `amdgpu_ctx.c` (which declares one GFX entity) was the wrong source path for this Samsung build. It has been corrected here. The actual GFX mask `0x0f` is consistent with the SGPU-local entity limit of four.

## Why COMPUTE reports 0x07: expected queue policy, not evidence of a failed ring

The exact-firmware SGPU source explains the three-bit COMPUTE mask:

1. `gfx_v10_0_early_init()` initially allocates capacity for four GFX rings and four COMPUTE rings.
2. During MEC initialization, `gfx_v10_0_mec_init()` calls the SGPU-local `amdgpu_gfx_compute_queue_acquire()`.
3. The Vangogh Lite topology is one MEC, one pipe, four queues.
4. `AMDGPU_TMZ_QUEUE` is 3, `AMDGPU_TMZ_PIPE` is 0, and `AMDGPU_TMZ_MEC` is 0.
5. In the non-CWSR single-MEC policy, queue acquisition considers four queues but deliberately skips the reserved TMZ queue 3. It then sets `adev->gfx.num_compute_rings` to the bitmap weight: three.
6. The resulting compute ring structures correspond to queues 0, 1, and 2. Queue 3 is reserved for the separate TMZ secure path.

Thus `COMPUTE_AVAILABLE_RINGS=0x07` is the expected three-ready-ring result of the SGPU queue policy. It is **not** evidence that one of four ordinary compute rings failed its IB test. A later IB self-test can still clear a ring's `sched.ready` flag, but the observed value alone gives no reason to infer such a failure.

The CWSR-enabled branch caps the non-multipipe queue pool to two before the TMZ exclusion. The observed three-ring count matches the non-CWSR four-queue-minus-TMZ path in this source.

## Physical compute queues versus userspace scheduler entities

The three ready compute ring structures are not three ordinary queues available to every userspace context:

- `amdgpu_ring_init()` deliberately excludes MEC queue 0 (ACE dispatch tunnel) and queue 3 (TMZ) from the ordinary `gpu_sched[COMPUTE][priority]` scheduler list.
- Queue 0 remains available through a special very-high-priority context path.
- Queue 3 is the separate secure/TMZ ring path.
- The ordinary compute scheduler list therefore contains the non-reserved compute queues (queues 1 and 2) in this one-MEC topology. This is independently corroborated by the public SM-A5560 Xclipse 530 Vulkan report: its graphics queue family exposes four queues, while its compute-only family exposes two queues. That public count matches the SGPU scheduler topology (four GFX schedulers and two ordinary compute schedulers), despite the kernel's count-derived COMPUTE mask being `0x07`.
- `amdgpu_ctx_get_entity()` uses the userspace `ring` field to select a context-entity slot. For ordinary contexts, `amdgpu_ctx_init_entity()` gives that entity the priority's scheduler array; the DRM scheduler load-balances across the actual schedulers. The userspace ring index is not a direct physical MEC queue selector.
- Secure contexts use `adev->secure_ring`; very-high-priority compute contexts use `compute_ring[0]`.

Consequently, the mask `0x07` is a count-derived userspace availability mask for three ready compute ring structures. It is neither a physical queue bitmap nor proof that a normal RADV context has three independent physical compute schedulers. RADV queue/entity creation and priority handling must match this SGPU behavior.

For GFX, the SGPU queue-acquire path enables the first four queues of ME0/pipe0. All four GFX ring schedulers are added to the ordinary GFX scheduler list, consistent with the reported `0x0f`.

## Exact CS path and remaining requirements

The SGPU-local `amdgpu_cs.c` is the object compiled by the SGPU Makefile. Its path:

1. Resolves the context entity for the IB chunk's `(ip_type, ip_instance, ring)` using SGPU-local `amdgpu_ctx_get_entity()`.
2. Rejects the request if the selected entity has no scheduler run queue.
3. Resolves the ring from the entity's scheduler, allocates an IB object, and records the supplied GPU VA, length, ring, and IP type.
4. Validates the IB mapping and BO residency; if a ring parser exists, it copies/parses the IB, otherwise it applies the ring's in-place patch path.
5. Processes VM/dependency handling, then `amdgpu_cs_submit()` arms and pushes the job to the DRM scheduler.
6. `amdgpu_cs_wait_ioctl()` resolves the same context entity and waits for the corresponding fence.

This is why a successful GEM, GPUVA, context, or syncobj operation is not a successful CS. A userspace CS still requires correct BO residency, a valid mapped IB, legal packets for the selected engine, scheduler acceptance, and a completion fence.

## Ring self-tests

The SGPU GFX 10.0 code provides both `.test_ring = gfx_v10_0_ring_test_ring` and `.test_ib = gfx_v10_0_ring_test_ib` for GFX and COMPUTE ring functions. The first test exercises a ring using a scratch write; the later generic IB test can clear `sched.ready` on failure. These self-tests are kernel-side command-processor activity, not proof that userspace CS or RADV works.

The observed three COMPUTE rings are already explained by queue reservation. Do not keep searching logs for a hypothetical missing fourth ordinary compute ring, and do not infer a failed IB test from `0x07`.

## Source references

All paths below refer to the matching A556E source repository and commit listed at the top:

- [SGPU Makefile](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/Makefile) — confirms which SGPU-local AMDGPU objects are compiled.
- [SGPU context code](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_ctx.c) — four GFX/four COMPUTE context entities, entity selection, special secure and high-priority paths.
- [SGPU KMS code](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_kms.c) — counts scheduler-ready rings and clamps to the SGPU-local context entity count.
- [SGPU graphics queue policy](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_gfx.c) — compute queue acquisition, TMZ reservation, graphics queue acquisition.
- [SGPU ring scheduler setup](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_ring.c) — excludes ACE queue 0 and TMZ queue 3 from ordinary compute scheduler lists.
- [SGPU TMZ path](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_tmz.c) and [TMZ queue constants](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_tmz.h) — secure queue 3.
- [SGPU CS parser](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_cs.c) — IB parsing, entity resolution, scheduler submission and wait.
- [SGPU GFX 10.0 implementation](https://github.com/unthenamed/A556EXXUIEZJ1/blob/f4f399eaa166483ff58258ae409fefe6ab222e05/workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c) — Vangogh Lite queue setup, PIO map, ring init and self-tests.

## First controlled userspace submission probe

A bounded probe is now implemented in `tools/a55_cs_probe.c`, documented in [a55-first-cs-probe.md](a55-first-cs-probe.md). It submits one GFX and one normal-priority COMPUTE IB. Each IB is a 32-byte `PACKET3_WRITE_DATA` memory write using the same `DST_SEL(5) | WR_CONFIRM` packet form used by Samsung's own `gfx_v10_0_ring_test_ib()`; it writes four test words to a mapped offset inside the only user-owned GTT BO in the BO list. The kernel's test uses the same packet form to write its own writeback BO.

The probe waits on each CS fence and checks the CPU-visible GTT writeback. It uses entity ring index 0 for each IP type; that is a context entity index, not a claimed physical queue number. The normal GFX scheduler selects from the GFX scheduler array, and the normal COMPUTE scheduler selects from the non-reserved compute queues.

The probe does not run shaders, draw, dispatch, write registers, or initialize RADV. If a CS is accepted but its fence wait fails, it deliberately leaves GPU mappings and BO/context resources to DRM file-close cleanup instead of unmapping resources that may still be in use. CI compilation is required before asking for the one-shot device run.

No source, register definitions, firmware, or binaries from another RADV fork were imported into Lileos.
