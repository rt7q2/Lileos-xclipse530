# Galaxy A55 / Xclipse 530: discovery results

**Target:** Samsung Galaxy A55 SM-A556E, Exynos 1480, Android 17  
**Kernel:** 6.1.162-android14-11  
**Evidence:** read-only AMDGPU/SGPU queries run on `/dev/dri/renderD128`.

## Identity: resolved

The device reports:

- AMDGPU-compatible DRM device ID: `0x73a0`
- Kernel family: `147` (Samsung MGFX)
- `chip_rev = 19923200 = 0x01300100`
- External revision: `10 = 0x0a`

Samsung's A55 kernel source defines the fields in GRBM_CHIP_REVISION as generation [31:24], model [23:16], EVT [15:8], and minor [7:0]. It defines MGFX1_MID as generation 1 and model 0x30. The A55 device tree sets `chip_revision = <0x01300100>`, and the SGPU kernel selects the M1_1 GPU-info firmware table for this revision.

Therefore the identity is **MGFX1_MID, EVT0 — Xclipse 530**, not an unknown generic AMD PCI device. The codename **TITAN** is used by the independently developed RADV Xclipse implementation for this model.

Do not identify Xclipse from PCI ID 0x73a0 alone: Samsung reuses that ID across multiple Xclipse generations. The revision field is essential.

## Latest phone preflight

The user's latest read-only output:

| Query | Result |
|---|---:|
| Render-node open | PASS |
| Device info | PASS |
| Accelerator working | PASS, value 1 |
| GFX ME firmware | PASS, version 4 |
| GFX PFP firmware | PASS, version 3 |
| GFX MEC firmware | PASS, version 2 |
| Memory info | PASS |
| VA alignment | 4096 |
| VA offset | 0x08000000 |
| VA max | 0x0000800000000000 |
| High VA offset | 0xffff800000000000 |
| High VA max | 0xfffffffff8000000 |
| libdrm-compatible address32_hi | 0xffff8000 |
| Dedicated VRAM total | 0 |
| GTT total | 5,810,323,456 bytes (5,541.16 MiB) |
| GTT usage at probe | 578,482,176 bytes (551.68 MiB) |

This closes the read-only discovery gaps for accelerator-working, the three GFX firmware metadata queries, memory, and VA manager limits. The zero VRAM heap is consistent with the SGPU system-memory/GTT model; it does not mean the GPU has no usable memory.

## Queue availability: resolved at discovery level

The latest user-run, read-only `a55-drm-ip-probe` output on `/dev/dri/renderD128` resolves the earlier conflicting records:

| Query | Result |
|---|---:|
| SYNCOBJ capability | 1 |
| SYNCOBJ_TIMELINE capability | 1 |
| GFX_COUNT | 1 |
| GFX_INFO | PASS |
| GFX_VERSION | 10.0 |
| GFX_CAPS | 0 |
| GFX_IB_START_ALIGNMENT | 32 |
| GFX_IB_SIZE_ALIGNMENT | 32 |
| GFX_AVAILABLE_RINGS | 0x0000000f |
| COMPUTE_COUNT | 1 |
| COMPUTE_INFO | PASS |
| COMPUTE_VERSION | 10.0 |
| COMPUTE_CAPS | 0 |
| COMPUTE_IB_START_ALIGNMENT | 32 |
| COMPUTE_IB_SIZE_ALIGNMENT | 32 |
| COMPUTE_AVAILABLE_RINGS | 0x00000007 |
| DMA_COUNT | 0 |

**Conclusion:** the kernel reports one GFX IP instance and one COMPUTE IP instance, with nonzero ring masks for both. The previous zero-mask record is superseded by this complete, repeatable raw result; it must not be used as the current queue-discovery state.

This satisfies the pinned Mesa discovery condition that at least one GFX/COMPUTE IP has advertised rings. It does **not** prove that a ring can be submitted to, that an IB is accepted, or that a GPU fence completes. The bit masks are kernel-advertised queue availability, not a successful execution test.

See `upstream-radv-a55-blockers.md` for the exact source-level audit.

## Important distinction: kernel IP version vs. shader ISA

The earlier hardware-IP query returned GFX 10.0. That is the version reported by Samsung's kernel UAPI; it is not, by itself, a reliable statement of the ISA the compiler must emit.

The Samsung SGPU source classifies the A55 revision as MGFX1_MID and loads the matching M1_1 GPU-info table. A public, independently reverse-engineered RADV implementation handles Samsung's reported 10.0 value by normalizing MGFX GFX IP discovery to the GFX10.3 command-processor path, while separately selecting a GFX11 shader-core path for Xclipse devices. This is an empirical implementation strategy, not an upstream Mesa guarantee and not proof that every RDNA 3 desktop feature exists on Xclipse 530.

For this project, the safe conclusion is:

- Do not map raw kernel GFX 10.0 directly to desktop GFX10.0.
- Treat Xclipse 530 as a distinct Samsung MGFX1 target.
- Keep command-processor compatibility, shader ISA selection, descriptors, and register layout as separate decisions.
- Do not advertise ray tracing or other unverified hardware features.

## Remaining implementation blockers

Read-only discovery is now good enough to move beyond basic probing, but it does not prove a working RADV device.

1. **Register map:** Samsung's source tree contains generic and M1-specific GC 10.4.0 offset/mask headers, and the definitions differ materially. But the inspected active A55 SGPU sources (`nv.c`, `vangogh_lite_reg_init.c`, `vangogh_lite_gc.c`) include the non-suffixed generic headers; the SGPU Makefile's include path resolves those names to the generic files. The presence of `_m1` variants does not prove they are used by this kernel build. Resolve the exact build/header selection before implementing any userspace register map. See [the vendor-kernel profile audit](a55-samsung-kernel-profile.md).
2. **Submission semantics:** GFX/COMPUTE ring discovery and host-side binary/timeline syncobj operations are now proven. Actual IB submission, GPU-produced fence signaling, fence wait after execution, and RADV winsys sync integration remain untested.
3. **Memory/tiling:** GTT-only heap reporting is known, but allocation flags, cache policy, VA mapping, tiling/swizzle, DCC/CMASK/HTILE, and Android gralloc interop still require implementation-level validation.
4. **Compiler:** ACO's shader encoding and register programming must match the actual MGFX1 shader core. The public port's split between GFX10.3 command compatibility and GFX11 shader-core handling is an external empirical reference only. Lileos has not adopted that mapping; it must be independently checked against the Samsung Vangogh Lite path and the official Mesa compiler before any code change.
5. **Baseline:** CI now builds official Mesa upstream RADV for both Linux x86-64 and Android ARM64. Neither build includes the independent Xclipse 530 hardware support; neither is installable as an A55 driver.

## Engineering decision

The next useful project milestone is a **separate MGFX1/TITAN backend layer** over a pinned official Mesa baseline, with explicit gates for identity, command encoding, register mapping, memory, and synchronization. Avoid a one-line family alias or a forced IP-version substitution as a purported support patch.

No code or binary from another RADV fork is imported into this repository. Public ports and Samsung's published kernel source are used only as technical references; all implementation in this repository remains independently authored.

The Samsung kernel internally classifies the target as `CHIP_VANGOGH_LITE`, reports MGFX family / external revision 10, selects the M1_MID GPU-info table, and exposes a topology profile matching the phone probe. This adds a valuable hardware identity layer but does not establish the ACO shader target. See [the vendor-kernel profile audit](a55-samsung-kernel-profile.md) for parsed table values and the register-header selection ambiguity.

## Source references used for the independent audit

- Samsung A55 kernel source, MGFX revision bit fields and MGFX1_MID predicate:
  https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu.h
- Samsung A55 device tree, including `chip_revision = <0x01300100>`:
  https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/arch/arm64/boot/dts/exynos/s5e8845-sgpu.dtsi
- Samsung SGPU kernel selection of the M1_1 GPU-info table:
  https://github.com/exynos1480/android_kernel_samsung_a55x/blob/A556BXXUEDZE4/drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_device.c
- Samsung Exynos 1480 product page identifying its GPU as Xclipse 530:
  https://semiconductor.samsung.com/processor/mobile-processor/exynos-1480/
- Public RADV Xclipse project, used only to study the empirical split between GFX10.3 command compatibility and GFX11 shader-core handling:
  https://github.com/JimVulkan/radv-xclipse

The public RADV port is not a dependency, submodule, patch source, or binary source for this repository.


## CI result for the queue-probe revision

GitHub Actions run [51613394126](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51613394126) completed successfully for commit `db474f781f06782618f9e012757bf7aca005c89d`.

- Linux x86-64 official Mesa RADV baseline: build succeeded.
- Android ARM64 official Mesa RADV baseline: cross-build succeeded.
- Android ARM64 read-only DRM IP probe: compiled and published.
- These are build and discovery milestones only. They do not constitute Xclipse 530 support or a tested installable driver.

## Submission boundary

The next proof is not another GEM/context allocation. It is a bounded command-submission test that must establish, in order: a valid queue/ring mapping; a kernel-accepted IB; a GPU-originated completion fence; and a successful wait on that completion. A successful CS ioctl alone is insufficient if completion is not observed. RADV's winsys submits IB descriptors through the AMDGPU CS interface and tracks the returned fence/sequence state; its command packets and register programming must also match the actual command processor. See the [RADV driver architecture documentation](https://docs.mesa3d.org/drivers/radv.html).

Do not send a guessed PM4 packet or treat a no-op submission as safe until the exact Samsung Vangogh Lite command-processor packet semantics and required IB setup are established. No GPU submission has yet been performed by this project.
