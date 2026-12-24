# A55 SGPU kernel path audit: Vangogh Lite

**Target:** Samsung Galaxy A55 / Exynos 1480 / Xclipse 530  
**Kernel source inspected:** `exynos1480/android_kernel_samsung_a55x`, branch `A556BXXUEDZE4`  
**Purpose:** determine what the in-tree Samsung kernel actually configures. This is evidence for an independent userspace implementation, not permission to reuse kernel or third-party Mesa code.

## Confirmed kernel-side execution model

The Samsung kernel classifies this GPU internally as `CHIP_VANGOGH_LITE`, while the AMDGPU-compatible userspace ABI reports MGFX family 147 and GFX/COMPUTE IP 10.0.

The active Samsung SGPU path uses the AMD-derived `gfx_v10_0` and `gmc_v10_0` IP block implementations. In `gfx_v10_0.c`, Vangogh Lite has explicit ASIC-specific branches for firmware loading, queue setup, PIO queue mapping, context setup, and ring handling.

Specific source observations:

- The Vangogh Lite ASIC path programs a golden register sequence named `golden_settings_gc_10_3_mb0`. This is direct evidence that Samsung reuses a GC 10.3-labelled register programming profile for at least that initialization sequence. It does **not** prove full desktop GFX10.3 register or shader compatibility.
- The Vangogh Lite graphics configuration sets `max_hw_contexts = 8`, with explicit primitive FIFO settings.
- The GFX ME topology is configured as one ME, one pipe, and four queues for Vangogh Lite.
- The kernel uses PIO mapping functions for the KCQ on Vangogh Lite and follows a distinct asynchronous queue-resume path.
- KIQ initialization/finalization is skipped on this ASIC path in several places.
- The kernel has dedicated Vangogh Lite firmware/TOC handling and a unified firmware path.
- The memory-management path has ASIC-specific VM invalidation, semaphore, and PASID behavior in `gmc_v10_0.c`.

These are concrete command-processor, firmware, memory, and scheduling differences that an independent RADV port must account for. A one-line device-family alias would miss them.

## What this does and does not tell us about ACO

**Established:** the Samsung kernel drives the graphics IP through a GFX 10.0-named implementation and applies a GC 10.3-labelled golden register profile for Vangogh Lite.

**Not established:** the shader ISA encoding, exact ACO `gfx_level`, supported instruction set, wave scheduling semantics, descriptor encoding, cache-control requirements, or compatibility with a desktop GFX10.3/GFX11 compiler backend.

A kernel source file name and a golden-register table label are not sufficient proof of the shader ISA. Do not enable ACO GFX10.3 or GFX11 based only on these observations.

## Consequence for the port

The next source-level comparison must isolate:

1. The exact Vangogh Lite CP packet/ring behavior exposed through the AMDGPU CS UAPI.
2. Firmware-owned versus userspace-owned initialization responsibilities.
3. GFX/compute queue topology and required MQD semantics.
4. GPUVM invalidation and GTT placement behavior.
5. A separate authoritative source for the shader ISA and compiler target.

The on-device GEM/context/VM probes are designed to validate only the basic userspace object lifecycle. They do not validate any command packet or shader.

## Samsung source files inspected

- `drivers/gpu/drm/samsung/gpu/sgpu/nv.c` — ASIC classification and IP-block selection.
- `drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c` — Vangogh Lite graphics initialization, firmware, queue and ring branches.
- `drivers/gpu/drm/samsung/gpu/sgpu/gmc_v10_0.c` — Vangogh Lite GPUVM and memory-management branches.
- `drivers/gpu/drm/samsung/gpu/sgpu/vangogh_lite_gc.c` — Vangogh Lite-specific clock-gating workarounds.
- `drivers/gpu/drm/samsung/gpu/sgpu/vangogh_lite_reg_init.c` — register-base initialization.

The source repository is used as a technical reference only. No source, register definitions, firmware, or binaries from it are copied into Lileos.

## Matching SM-A556E firmware source and compute queue policy

The exact firmware kernel source was also checked in `unthenamed/A556EXXUIEZJ1` at commit `f4f399eaa166483ff58258ae409fefe6ab222e05`. This is a closer match to the phone's `A556EXXUIEZJ1` build than the previously inspected `A556BXXUEDZE4` branch.

Important source-selection detail: the SGPU Makefile builds SGPU-local copies of `amdgpu_ctx.c`, `amdgpu_kms.c`, `amdgpu_cs.c`, `amdgpu_ring.c`, and related files. The generic `drivers/gpu/drm/amd/amdgpu/` versions are not the authoritative implementation for this device's SGPU path. The SGPU-local context array declares four GFX and four COMPUTE entities.

The compute ring count of three is expected from the SGPU queue policy, not evidence of a failed fourth ring. Vangogh Lite starts with four MEC queues; `amdgpu_gfx_compute_queue_acquire()` excludes queue 3 because `AMDGPU_TMZ_QUEUE=3`, then sets `num_compute_rings` from the remaining bitmap. With CWSR disabled, this leaves queues 0, 1, and 2, giving the reported `0x07` mask. Queue 3 is dedicated to the separate TMZ secure path.

Of those three compute ring structures, queue 0 is reserved for the ACE tunnel and queue 3 for TMZ; the normal scheduler list excludes both reserved queue IDs. Ordinary contexts receive the scheduler array for their priority, which load-balances across normal compute schedulers (queues 1 and 2). The userspace ring index chooses a context entity slot; it is not a physical MEC queue selector. The high-priority and secure contexts take their dedicated paths.

See [the corrected command-submission audit](a55-command-submission-audit.md) for the exact SGPU source links and the distinction between reported ring entities and ordinary physical compute schedulers.
