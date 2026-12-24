# Independent Xclipse 530 porting plan

## Non-negotiable source boundary

The only upstream source for this effort is the official Mesa repository:

- Repository: https://gitlab.freedesktop.org/mesa/mesa
- RADV: `src/amd/vulkan`
- AMD common code: `src/amd/common`

No source files, patches, build scripts, binary artifacts, or generated code are to be copied from JimVulkan or another Xclipse port. The existing workflow fetched `JimVulkan/radv-xclipse`; that workflow is being replaced rather than reused.

## What upstream Mesa provides — and what it does not establish

Official Mesa documentation describes RADV as an AMD GCN/RDNA Vulkan driver. It documents RADV's userspace dependency on the Linux `amdgpu` kernel-mode driver and its DRM userspace interface. The official documentation does not list Samsung Xclipse 530 / Exynos 1480 as a supported RADV target.

References:

- https://docs.mesa3d.org/drivers/radv.html
- https://docs.mesa3d.org/android

Therefore, building an unmodified upstream RADV library for Android is not evidence of Xclipse compatibility. Android cross-compilation is only the packaging/toolchain layer; hardware support still has to exist.

## Required engineering work

### 1. Establish the kernel interface (first blocker)

Collect on the SM-A556E:

- Kernel version and build fingerprint.
- GPU device nodes and permissions.
- DRM device enumeration and driver names.
- Available DRM ioctl/UAPI capabilities.
- Relevant kernel logs during a known-good stock Vulkan workload.

Compare the observed interface with the amdgpu DRM UAPI expected by upstream RADV. Do not assume that an RDNA-derived GPU automatically exposes the amdgpu userspace ABI.

### 2. Device discovery and hardware description

Determine the actual GPU family/revision identifiers exposed by the kernel and firmware. Add support only after matching them to documented hardware capabilities. Do not infer register values, cache sizes, wave properties, or feature bits from another Xclipse model.

### 3. Winsys / KMD integration

If the stock kernel interface is not compatible with the upstream amdgpu winsys, an independently implemented adapter or winsys path is required. This is a substantial driver task, not a build-script adjustment.

### 4. Hardware-specific RADV support

Implement and validate, in dependency order:

1. Device identification and memory heaps.
2. Queue creation and command submission.
3. Synchronization and fences.
4. GPU virtual memory and buffer/image allocation.
5. Shader compiler target and ISA details.
6. Pipeline, descriptor, image-layout and cache behavior.
7. Android Vulkan ICD packaging and loader integration.

Every hardware-specific change must cite the evidence used to derive it and include a reproducible test.

### 5. Validation and performance

Correctness comes before tuning. Required gates:

- Build succeeds from the official Mesa checkout.
- Vulkan loader enumerates the ICD on the A55.
- Vulkan smoke tests complete without device loss.
- Repeatable graphics/compute tests pass.
- Long-running workloads do not hang or reboot the phone.
- Performance comparisons use the same game, scene, resolution, driver settings and thermal state.

Only after correctness gates pass should we evaluate compiler options, shader-cache policy, copy paths, VRS, and device-specific PGO. Do not enable VRS or PGO based on assumptions.

## Current deliverable

The `mesa-upstream-audit` GitHub Actions workflow clones the official Mesa GitLab repository, verifies the RADV source tree exists, records the exact Mesa commit, and scans the AMD source paths for explicit Xclipse references. It intentionally does not create an installable driver.

This is a provenance and feasibility checkpoint, not a driver build.


## SM-A556E stock-kernel findings (2026-12-24)

The first on-device diagnostic report supplied for this project shows:

- Device build fingerprint identifies Samsung SM-A556E / A55 on Android 17.
- Kernel: `6.1.162-android14-11`.
- Loaded GPU module: `sgpu`.
- Loaded display/DRM module: `exynos_drm`.
- GPU platform device: `/sys/devices/platform/10e00000.sgpu`.
- Its sysfs tree exposes a `devfreq` directory and firmware-version attributes.
- Driver symlinks resolve to Samsung's `sgpu` and `exynos-drm` platform drivers.
- `/dev/dri` existed but showed no entries in the supplied listing.
- No `amdgpu` module appeared in `/proc/modules`.

### Engineering interpretation

These observations establish that Samsung's `sgpu` module owns the GPU DRM device, but the module name alone does **not** establish that its userspace ABI differs from AMDGPU. The AMD-derived parameter names exposed by `sgpu` are clues, not proof. The actual DRM driver name/version and supported ioctls must be queried from the render node before deciding whether upstream RADV's existing AMDGPU winsys can be used.

The initially empty `/dev/dri` listing was later clarified: sysfs does register `card0` and `renderD128` under the SGPU device, but the corresponding device nodes were not present in the supplied `/dev/dri` listing. This is a device-node exposure/permissions/mount issue to diagnose separately; it does not mean the DRM device object is absent.

### Next required evidence

Collect, without changing the phone:

1. Full listing and permissions for `/dev/dri` and other GPU-related nodes.
2. `/sys/class/drm` and `/sys/kernel/debug/dri` availability and contents, where readable.
3. `/sys/devices/platform/10e00000.sgpu/uevent`, `modalias`, `of_node/compatible`, firmware version, and devfreq attributes.
4. GPU-related entries under `/proc`, `/sys/kernel`, and `/sys/module/sgpu/parameters`.
5. The installed Vulkan driver identity and supported Vulkan version/extensions from a stock Vulkan query tool, if available.

Do not attempt to load `amdgpu`, create fake DRM nodes, or replace the stock kernel driver as a diagnostic shortcut. First map the real SGPU ABI and determine whether a userspace bridge can be built safely.


## Updated SM-A556E DRM findings (2026-12-24, second diagnostic)

The second on-device report materially changes the initial feasibility assessment:

- `/sys/class/drm/card0` and `/sys/class/drm/renderD128` resolve to `/sys/devices/platform/10e00000.sgpu/drm/`.
- `card1` and `renderD129` resolve to the separate `exynos-drm` display device.
- The SGPU device tree compatible is `samsung-sgpu,samsung-sgpu`; platform driver is `sgpu`.
- SGPU firmware reports version `1.5.0`, RTL CL `0x00033959`.
- SGPU devfreq reports 450000 kHz current, 450000–1300000 kHz range, and available levels 450000, 544000, 648000, 750000, 864000, 960000, 1025000, 1152000, 1300000 kHz.
- `/vendor/lib64/hw/vulkan.samsung.so` is the installed vendor Vulkan HAL; Android reports `ro.hardware.vulkan=samsung`.
- `/dev/dri` still showed no device nodes even though sysfs exposes the DRM class entries.
- SGPU module parameters include AMDGPU-family names such as `num_kcq`, `force_gtt`, `vramlimit`, `ip_block_mask`, `vm_update_mode`, and `sched_jobs`. These names are suggestive only and do not prove ABI compatibility.

### Important external corroboration (not implementation source)

A separately published A55 hardware report records `/dev/dri/renderD128` with DRM version `3.42.0`, identifies the driver as speaking the AMDGPU UAPI, and reports device ID `0x73a0` and `AMDGPU_FAMILY_XCLIPSE`. It also describes a PRIME dma-buf import failure in the A55 SGPU kernel for a particular udmabuf path. This is useful corroboration and a lead for independent verification, not a source of code or patches for this project:

- https://github.com/akshaynexus/OneiOS/blob/main/docs/a55.md

The external report is not a substitute for querying this user's own render node. It also reports a failure specific to importing udmabuf; it does not establish that all dma-buf import paths fail.

### Revised engineering conclusion

Do **not** assume a new winsys is required yet. The leading hypothesis is that Samsung's SGPU is an AMD-derived kernel driver exposing an AMDGPU-compatible userspace ABI, while retaining the Samsung module/platform name. If confirmed on this exact phone, the project may be able to use Mesa's existing RADV AMDGPU winsys and focus on Xclipse 530 device identification, compiler/backend support, firmware/kernel quirks, memory import, and Android ICD integration.

This hypothesis remains unverified on the user's device because the DRM version ioctl and AMDGPU query ioctls have not yet been run. The immediate blocker is now to expose/open the existing render node and query it, not to design a replacement winsys prematurely.

### Next read-only probe

Run a small native DRM probe (or an existing `modetest`/libdrm utility if available) against `/dev/dri/renderD128` to retrieve `DRM_IOCTL_VERSION`, then test AMDGPU version/info queries and PRIME capabilities. First diagnose why the sysfs render node has no matching `/dev/dri/renderD128` device node. Do not create a fake node, load another kernel driver, or change module parameters as a shortcut.


## Executable read-only A55 DRM inventory

The repository now includes `tools/a55_drm_inventory.sh`. Run it from a root-capable Android shell (Termux with the required read permissions, or an authorized shell) using:

```sh
sh tools/a55_drm_inventory.sh
```

The script only reads properties, sysfs, procfs, device-node metadata, mount information, and SELinux labels. It does not open the GPU, issue ioctls, allocate buffers, submit work, change permissions, create nodes, or alter module parameters. Its output is intended to resolve the current mismatch between the SGPU DRM class entries in sysfs and the missing `/dev/dri/renderD128` node.

### Decision gate after inventory

- If sysfs `dev` is absent: investigate kernel DRM registration before userspace.
- If sysfs `dev` exists but `/sys/dev/char/<major:minor>` is absent: investigate the device registration path.
- If sysfs links exist but `/dev/char/<major:minor>` and `/dev/dri/renderD128` are absent: investigate Android ueventd/device-node policy and mount namespace visibility; do not fabricate a node.
- If the node exists but is inaccessible: inspect owner, group, mode, and SELinux context; do not weaken them blindly.

Only after the real render node is present and safely accessible should a separate native probe issue read-only `DRM_IOCTL_VERSION`, `DRM_CAP_PRIME`, and AMDGPU information-query ioctls. GEM allocation, VM mapping, command submission, and stress tests remain explicitly out of scope until the query ABI and kernel stability are established.


## Read-only DRM UAPI probe

The source `tools/a55_drm_ioctl_probe.c` is a standalone native probe that needs only the Android NDK-compatible C runtime and a C compiler (Termux `clang` is sufficient). It opens the actual render node and issues only:

- `DRM_IOCTL_VERSION` — driver identity/version.
- `DRM_IOCTL_GET_CAP(DRM_CAP_PRIME)` — PRIME import/export capability bits.
- `DRM_IOCTL_AMDGPU_INFO(AMDGPU_INFO_DEV_INFO)` — basic device identity and topology fields.

The AMDGPU query structure and ioctl numbers are taken from the Linux DRM UAPI; the device-info query ID is `0x16`. The probe deliberately excludes GEM create, VM operations, context creation, register reads, command submission, and stress tests. Opening the node with `O_RDWR` follows normal DRM render-node usage; the program itself sends query-only ioctls and performs no GPU workload.

Compile and run from Termux:

```sh
pkg install clang
curl -fsSL https://raw.githubusercontent.com/rt7q2/Lileos-xclipse530/mesa-independent-bootstrap/tools/a55_drm_ioctl_probe.c | clang -x c - -O2 -Wall -Wextra -o "$TMPDIR/a55-drm-probe" && su -c "$TMPDIR/a55-drm-probe"
```

Interpretation:
- A successful `DRM_IOCTL_VERSION` confirms a functioning DRM ioctl path and reports the actual kernel driver name.
- A successful `AMDGPU_INFO_DEV_INFO` is strong evidence that SGPU implements this AMDGPU query ABI. Compare the returned device/family/topology fields with independent A55 evidence; do not infer RADV compatibility from the ioctl alone.
- `ENOTTY` or `EINVAL` on the AMDGPU query means this exact query ABI is not accepted as issued; preserve the errno and do not proceed to allocation or submission tests.
- PRIME import/export bits describe advertised capability only; they do not prove that every dma-buf importer path is safe.


## Confirmed SM-A556E AMDGPU query ABI (2026-12-24, on-device probe)

The user ran `tools/a55_drm_ioctl_probe.c` on the actual SM-A556E as root. The read-only probe completed successfully:

```text
DEVICE=/dev/dri/renderD128
OPEN_RENDER_NODE=PASS
DRM_IOCTL_VERSION=PASS
DRIVER_NAME=amdgpu
DRIVER_VERSION=3.42.0
DRIVER_DATE=20150101
DRIVER_DESC=AMD GPU
DRM_CAP_PRIME=PASS value=0x3
PRIME_IMPORT=yes
PRIME_EXPORT=yes
AMDGPU_INFO_DEV_INFO=PASS
DEVICE_ID=0x73a0
CHIP_REV=19923200
EXTERNAL_REV=10
PCI_REV=0
AMDGPU_FAMILY_ID=147
SHADER_ENGINES=1
SHADER_ARRAYS_PER_ENGINE=1
GPU_COUNTER_FREQ_KHZ=25600
MAX_ENGINE_CLOCK_KHZ=0
MAX_MEMORY_CLOCK_KHZ=0
ACTIVE_CU_COUNT=2
PROBE_MODE=READ_ONLY
```

### What this proves

- The real SGPU render node is present and can be opened from the tested root context. This supersedes the earlier inventory interpretation that the node was missing.
- The kernel responds to `DRM_IOCTL_VERSION` as `amdgpu`, version `3.42.0`, even though the loaded platform module is named `sgpu`. The platform/module name and DRM userspace driver name are distinct identifiers.
- `DRM_IOCTL_AMDGPU_INFO(AMDGPU_INFO_DEV_INFO)` succeeds on this exact phone. This directly confirms implementation of this AMDGPU device-info query ABI; it is no longer merely an external report or hypothesis.
- The reported device ID is `0x73a0`, family ID is `147`, with one shader engine, one shader array per engine, and two active CUs.
- PRIME capability bits `0x3` advertise both import and export. This does not prove every dma-buf importer/exporter path is correct or safe.

### What this does not prove

This is a decisive ABI milestone, not proof that upstream RADV will initialize or render correctly. It does not test GEM allocation, BO placement, GPU virtual memory, synchronization, queue/context creation, command submission, shader compilation, image formats, Android Vulkan loader integration, or sustained stability. The zero max-clock fields are reported as-is and must not be guessed or substituted.

### Revised engineering direction

Do not start by writing a replacement DRM winsys. The confirmed AMDGPU version and device-info query make upstream Mesa's existing AMDGPU/RADV path the first integration path to investigate. Next, inspect the exact official Mesa revision's device discovery and Xclipse family handling, then identify the earliest unsupported initialization assumption using source-level analysis. Any subsequent runtime probe must be narrowly scoped and reviewed for kernel risk before execution; do not jump directly to GEM/VM/command-submission tests.

The source boundary remains unchanged: implementation work must come from the official Mesa repository and Linux UAPI only. No JimVulkan or other third-party Xclipse port code, patches, build scripts, or binaries.


## Official Mesa source audit after the on-device probe (2026-12-24)

A read-only review of the Mesa source snapshot mirrored from the official Mesa GitLab repository found two independent upstream blockers. This is source inspection only; no third-party Xclipse implementation was used.

### Blocker 1: DRM version floor — corrected for the pinned baseline

The earlier statement that the pinned `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` baseline requires DRM 3.59 was incorrect. Inspection of that exact official Mesa source shows:

- `ac_query_gpu_info()` rejects only when `info->drm_minor < 42`.
- Immediately after that gate it requires a non-null syncobj wait provider.
- The user's A55 reports DRM 3.42.0 and the read-only DRM capability probe reports `SYNCOBJ=1` and `SYNCOBJ_TIMELINE=1`.

Therefore the device meets the pinned baseline's numeric DRM floor exactly, and the kernel advertises the necessary syncobj capability. This does **not** yet prove that Mesa's actual selected sync provider binds a working wait callback, nor that all later ioctls used during RADV initialization are implemented.

The 3.59 floor belongs to a newer Mesa 26.3 source baseline, not the pinned `a65089...` revision. Keep the baselines separate: do not impose the newer floor on the pinned commit, and do not assume that meeting 3.42 makes newer Mesa versions compatible.

### Blocker 2: Xclipse family is not identified by this upstream source snapshot

In the inspected `src/amd/common/ac_gpu_info.c`, `ac_identify_chip()` switches over the known AMD family IDs (SI, CI, KV, VI, CZ, AI, RV, NV, VGH, RMB, RPL, MDN, NV3, PHX, STX, GFX1170, NV4). There is no `FAMILY_XCLIPSE` case. If the kernel's reported family value 147 reaches this code, no family is assigned; the function reports an unknown family and returns false.

This is a separate blocker from the DRM version floor. Even if the version gate were satisfied, this source snapshot does not map the A55's reported family 147 to a supported Mesa chip/gfx level.

### Consequence and next engineering decision

Do not attempt to force the A55 through the current upstream RADV path by changing only the DRM version constant or by aliasing family 147 to Navi21 based on the shared device ID `0x73a0`. The A55's family ID is explicitly 147, and the device ID alone is not sufficient to prove that its register map, IP versions, memory model, queue layout, or shader ISA match a desktop Navi21.

The correct next task is to collect the remaining read-only hardware-description fields needed to determine the actual Xclipse 530 IP topology and compare them against the upstream GFX generation models. In particular, the current probe does not query DRM version-dependent synchronization support, IP block versions/queue counts, memory information, firmware versions, PCI bus identity, or address/tiling information. Do not issue register-read, allocation, VM, or command-submission ioctls until their safety and exact ABI are separately reviewed.

Source references for this audit:
- Official Mesa RADV documentation: https://docs.mesa3d.org/drivers/radv.html
- Mesa AMD GPU discovery source mirror (source tree from official Mesa GitLab): https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/3dd38ff46c747d57feaa5dc27423032bc27704cd/src/amd/common/ac_gpu_info.c
- DRM minimum version declaration is in `src/amd/common/amd_family.h`; Mesa 26.3 source audit records `AC_AMDGPU_DRM_MINOR=59` (DRM 3.59).


## Next read-only IP inventory probe (2026-12-24)

The new standalone source `tools/a55_drm_ip_probe.c` queries only:
- `AMDGPU_INFO_HW_IP_COUNT` for GFX, COMPUTE, and DMA.
- `AMDGPU_INFO_HW_IP_INFO` for instance 0 when the corresponding count is nonzero.

It prints reported IP versions, capability flags, IB alignment values, and available-ring bitmasks. It performs no allocation, context creation, VM operation, register read, command submission, or stress test. Its ioctl numbers and data structures follow Linux 6.1 `include/uapi/drm/amdgpu_drm.h`.

Run from Termux:

```sh
curl -fsSL https://raw.githubusercontent.com/rt7q2/Lileos-xclipse530/mesa-independent-bootstrap/tools/a55_drm_ip_probe.c | clang -x c - -O2 -Wall -Wextra -o "$TMPDIR/a55-drm-ip-probe" && su -c "$TMPDIR/a55-drm-ip-probe"
```

A successful count/info query is still descriptive evidence only; it does not validate queue submission or command-buffer compatibility. If a query fails, preserve its errno and do not substitute guessed IP versions.

## Mesa DRM floor: choose the bring-up baseline deliberately

The 3.59 minimum recorded above applies to the inspected Mesa 26.3 source snapshot; it is not a universal requirement for every Mesa revision. An older upstream Mesa source snapshot has an AMD common-code gate of DRM 3.42.0 and explicitly checks for syncobj wait support after that gate. The A55 reports 3.42.0, so it meets that older version floor exactly, but the syncobj requirement remains untested.

This changes the bring-up strategy: compare pinned official Mesa revisions and select the newest upstream revision whose AMDGPU path still accepts DRM 3.42, then audit every newly unconditional UAPI dependency introduced after that point. Do not lower the 26.3.3 DRM floor by editing a constant; use an actual upstream baseline with the corresponding older ABI assumptions, then forward-port only changes whose kernel requirements are satisfied and independently verified.

The older 3.42 source evidence is visible in this Mesa source snapshot:
- https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c

The newer Mesa 26.3 release notes explicitly state the 3.59 / Linux 6.11.2+ requirement:
- https://docs.mesa3d.org/relnotes/26.3.0.html

Next source-audit items after the IP probe:
1. Identify a pinned upstream Mesa tag/commit with DRM floor 3.42.
2. Verify the A55 implements the required syncobj wait path.
3. Compare GFX/COMPUTE/DMA IP versions and ring masks with that Mesa revision's discovery and winsys expectations.
4. Only then implement Xclipse family identification and hardware capability mapping. Never alias family 147 to a desktop ASIC without hardware evidence.


## Confirmed A55 hardware-IP inventory (2026-12-24)

The user ran the read-only `tools/a55_drm_ip_probe.c` on `/dev/dri/renderD128` as root. Results:

```text
GFX_COUNT=PASS value=1
GFX_INFO=PASS
GFX_VERSION=10.0
GFX_CAPS=0x0000000000000000
GFX_IB_START_ALIGNMENT=32
GFX_IB_SIZE_ALIGNMENT=32
GFX_AVAILABLE_RINGS=0x0000000f
COMPUTE_COUNT=PASS value=1
COMPUTE_INFO=PASS
COMPUTE_VERSION=10.0
COMPUTE_CAPS=0x0000000000000000
COMPUTE_IB_START_ALIGNMENT=32
COMPUTE_IB_SIZE_ALIGNMENT=32
COMPUTE_AVAILABLE_RINGS=0x00000007
DMA_COUNT=PASS value=0
PROBE_MODE=READ_ONLY
```

Interpretation:
- SGPU exposes one GFX IP instance and one COMPUTE IP instance through the AMDGPU query ABI.
- Both report IP version 10.0. This is the kernel-reported IP version field; do not equate it automatically with a complete Navi10 ASIC identity or infer shader ISA/register compatibility from it.
- GFX ring mask `0x0f` and COMPUTE ring mask `0x07` advertise nonzero ring bitmasks. They do not prove that any ring can safely accept command submissions.
- The matching A556E SGPU source explains COMPUTE `0x07`: the Vangogh Lite queue-acquire policy reserves MEC queue 3 for TMZ and creates three ordinary compute ring structures (queues 0–2) when CWSR is disabled. Queue 0 is reserved for the ACE tunnel, leaving queues 1 and 2 in the ordinary compute scheduler pool. These masks are scheduler-ready ring-entity counts, not physical queue bitmaps. See [the exact SGPU command-submission audit](a55-command-submission-audit.md).
- Both IP capability flag fields are zero. Preserve this as reported; do not synthesize feature bits.
- DMA count is zero in this query. This means no DMA IP instance was reported by this interface/query; it does not prove the physical GPU has no copy engine or that all copy paths are absent.
- IB start and size alignments are 32 bytes for both reported IPs.

### Immediate next gate: synchronization capability

The pinned older official Mesa source that accepts DRM 3.42 explicitly requires a non-null syncobj wait provider after the version check. The DRM UAPI exposes read-only `DRM_CAP_SYNCOBJ` (`0x13`) and `DRM_CAP_SYNCOBJ_TIMELINE` (`0x14`) via `DRM_IOCTL_GET_CAP`. The existing IP probe has been extended to query both capabilities without creating sync objects or submitting work.

Re-run the same command below; the updated output will include `SYNCOBJ` and `SYNCOBJ_TIMELINE` before the IP inventory:

```sh
curl -fsSL https://raw.githubusercontent.com/rt7q2/Lileos-xclipse530/mesa-independent-bootstrap/tools/a55_drm_ip_probe.c | clang -x c - -O2 -Wall -Wextra -o "$TMPDIR/a55-drm-ip-probe" && su -c "$TMPDIR/a55-drm-ip-probe"
```

A positive `DRM_CAP_SYNCOBJ` result is necessary evidence but not by itself proof that Mesa's selected sync provider exposes a usable wait implementation. A negative result would block the old RADV initialization path unless an independently verified compatible synchronization route exists. Timeline support is recorded separately and must not be conflated with basic syncobj support.

UAPI reference: Linux DRM defines the syncobj and timeline capability IDs as `0x13` and `0x14` respectively: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/master/include/uapi/drm/drm.h
Mesa's DRM 3.42 source gate and required syncobj wait provider: https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c


## Confirmed A55 DRM synchronization capabilities (2026-12-24)

The user reran the updated read-only probe. The kernel returned:

```text
SYNCOBJ=PASS value=1
SYNCOBJ_TIMELINE=PASS value=1
```

Interpretation:
- The A55 DRM node advertises basic DRM syncobj support.
- It also advertises timeline syncobj support.
- This satisfies the kernel capability-advertisement check for both capability IDs queried by the probe.
- It does not yet prove that the exact Mesa/libdrm sync provider selected at runtime exposes non-null `wait` and `timeline_wait` callbacks or that create/wait/destroy semantics work. No syncobj was created and no wait ioctl was issued.

The pinned upstream Mesa commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` confirms:
- DRM minor 42 is accepted.
- `ac_drm_device_get_sync_provider(dev)->wait` must be non-null.
- `has_timeline_syncobj` is derived from whether the provider's `timeline_wait` callback is non-null.
- Its chip-identification switch still does not contain family ID 147 / an Xclipse family case, so syncobj capability does not remove the independent GPU-family identification blocker.

Source: https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c

### Revised next engineering gates

1. Audit the pinned Mesa revision's actual DRM sync-provider construction and libdrm dependency to determine whether the reported capabilities yield the required `wait` and `timeline_wait` callbacks. Do not run syncobj creation/wait tests until their ABI and cleanup/error behavior have been reviewed.
2. Audit the older Mesa revision's AMDGPU discovery requirements beyond the DRM gate: mandatory firmware-version queries, memory info, address-space, tiling, and IP metadata. Existing read-only probes do not yet establish these.
3. Establish Xclipse 530's actual hardware generation, register/ISA model, memory topology, and firmware contract from reliable sources before adding a family mapping. Do not infer Navi compatibility from `GFX_VERSION=10.0`, family ID 147, or device ID 0x73a0 alone.
4. Only after those checks, implement a narrowly scoped upstream-Mesa-based Xclipse bring-up path and build it. No RADV runtime or game rendering has been demonstrated yet.

## Pinned CI baseline clarification (2026-12-24)

**The CI-pinned commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` has a DRM floor of 3.42, not 3.59.** Its exact `src/amd/common/ac_gpu_info.c` checks `info->drm_minor < 42` and then requires a non-null sync-provider `wait` callback. The A55's reported DRM 3.42.0 meets that version gate exactly; it does not exceed it. Source: https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8/src/amd/common/ac_gpu_info.c

The 3.59 floor belongs to a separate, newer Mesa 26.3 source snapshot and is retained above only as a comparison. It is **not** the floor of the current CI-pinned source. Do not use the 3.59 statement to conclude that the pinned build rejects the A55.

The pinned commit still has independent blockers after the DRM version check:

1. **Family identification:** the family switch in the pinned `ac_gpu_info.c` has no family-147/MGFX case. The A55 reports family 147, external revision 10, device ID `0x73a0`; the source therefore leaves the chip unknown and returns `AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW`.
2. **IP-level mapping:** the A55 reports GFX 10.0 and COMPUTE 10.0. The pinned source recognizes GFX 10.3 as `GFX10_3` and 10.1 as `GFX10`, but has no mapping for raw 10.0. Its minor-version normalization to 10.3 is limited to listed AMD families (NV, VGH, RMB, RPL, MDN), not family 147.
3. **Remaining discovery gates:** the pinned source also requires GFX ME, MEC and PFP firmware queries, a usable address32_hi value from libdrm's VA-manager calculation, and `AMDGPU_INFO_MEMORY`. The existing `a55_radv_preflight.c` queries firmware and memory and prints a VA-derived address32 candidate, but the phone's corresponding result has not yet been recorded in this repository.

Consequently the current pinned baseline is a useful compatibility starting point, not a ready driver. The next code work must preserve family 147 as an explicit unsupported MGFX target until the shader ISA, register/packet model, tiling, and compiler mapping are established. Do not force family 147 to VANGOGH/NAVI or rewrite 10.0 to 10.3 just to pass discovery.


## Pinned Mesa integration audit (official Mesa commit a65089df)

Source audited from the exact pinned upstream commit:

- `src/amd/common/ac_gpu_info.c`
- Source mirror: Chromium's read-only mirror of the official Mesa GitLab repository, pinned to `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`.

### Confirmed RADV bring-up blockers

1. **The current discovery code is not an integration point.** RADV obtains `struct radeon_info` by calling the AMD common DRM query path. That path sets `is_amdgpu`, queries AMDGPU device info, queue/IP data, firmware versions, memory info, then resolves `device_info.family` through a closed switch.
2. **Unknown family is a hard rejection.** The switch initializes `info->family = CHIP_UNKNOWN`; after enumerating supported AMD family IDs, it returns `AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW` if the value remains unknown. MGFX1 family ID 147 is not represented by a profile-only C file and cannot pass this gate merely because DRM version and IP queries work.
3. **IP 10.0 is independently rejected.** The audited code maps GFX 10.3 and 10.1, but not 10.0. A device reporting GFX IP 10.0 reaches the explicit unknown-GFX-version failure. This is a second hard blocker even if family identification were added.
4. **The path assumes AMD firmware and memory query contracts.** After family/IP identification, it unconditionally queries GFX ME, MEC and PFP firmware, SW address32 info, memory heaps and other device properties. Successful CS submission and syncobj probes do not establish these query contracts or the register/firmware programming assumptions RADV needs.
5. **Compiler target is not selectable from this profile.** The profile intentionally leaves `shader_isa_known=false`; enabling a guessed GFX10/GFX10.1 target would create invalid code-generation assumptions. The A55's stock Vulkan wave size and queue counts are not proof of ACO ISA compatibility.

### Engineering decision

Do not add family 147 as an alias for VANGOGH, NAVI10, NAVI21, or another existing `CHIP_*` value. That would silently activate architecture-specific register, surface, cache, shader, and workaround assumptions throughout Mesa. Do not map IP 10.0 to GFX10.1 or GFX10.3 merely to pass the version switch.

The next valid implementation stage is a separate MGFX1 hardware description and compiler/backend investigation, backed by the exact Samsung SGPU source and executable shader tests. Until the ISA and register model are established, RADV must fail closed rather than expose a Vulkan device that can submit command buffers but cannot safely execute shaders.

### Current evidence boundary

- Proven: A55 DRM 3.42 AMDGPU-compatible query/submit surface, graphics and compute queue submission, syncobj operations, GPUVA/GEM probes, and stock Vulkan device properties.
- Not proven: ACO-compatible shader ISA, shader execution, RADV device initialization, memory/image layout compatibility, or Vulkan correctness.


## Corrected source-gate status after extended preflight (2026-12-24)

The exact pinned Mesa commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` has a DRM 3.42 floor, not 3.59. The A55 therefore passes that numeric gate exactly. Its read-only probes also now show basic and timeline syncobj capabilities, the GFX/COMPUTE IP counts, firmware queries, memory query, address-range fields, and cached GB address configuration all return successfully.

The remaining source-level obstacles are not the 3.42 floor:
1. **Family discovery:** kernel family 147 is not the pinned Mesa VGH family 144 and has no matching case.
2. **IP normalization:** the pinned source rewrites GFX/COMPUTE minor to 3 only for listed known families; family 147 is not among them, so the raw 10.0 values remain.
3. **GFX classification:** pinned Mesa has no accepted GFX 10.0 shader level; a new MGFX-specific mapping needs evidence before implementation.
4. **PCI identity:** the A55 is a platform SGPU device, not an ordinary PCI AMD GPU. Verify whether the exact pinned Android RADV initialization path permits missing PCI bus information; do not invent PCI identifiers.
5. **Memory semantics:** the kernel reports `IDS_FLAGS=0xC` (Fusion bit clear) alongside zero VRAM and 5.41 GiB GTT. Pinned Mesa derives `has_dedicated_vram` from the Fusion bit, so this combination needs careful validation against RADV's memory-heap setup and Samsung's kernel BO placement semantics. Do not fabricate VRAM or force the Fusion bit.
6. **Compiler model:** kernel `WAVEFRONT_SIZE=32` conflicts with the stock Vulkan driver's reported wavefront size 64. Both are retained as observations; neither alone authorizes selecting ACO wave32 or wave64.

This replaces the earlier mistaken conclusion that the pinned baseline is blocked by DRM minor 59. The numeric DRM floor is met; family/IP/compiler and memory/PCI integration remain unresolved.

## Exact pinned RADV winsys and heap trace (2026-12-24)

The exact pinned source was traced through the RADV winsys, not inferred from generic libdrm behavior:

- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c` calls `ac_query_gpu_info(fd, ws->dev, &ws->info, true)`.
- The final argument is **true**. In `src/amd/common/ac_gpu_info.c`, `require_pci_bus_info && !info->pci.valid` returns `AC_QUERY_GPU_INFO_FAIL`. Therefore, if Samsung SGPU/libdrm cannot supply PCI bus information, pinned RADV rejects the device before family/IP classification. Whether this particular kernel exposes a synthetic/usable PCI identity is **not established** by the current preflight; no PCI ID may be invented.
- `src/amd/vulkan/radv_physical_device.c` builds heaps from `vram_size_kb`, `vram_vis_size_kb`, and `gart_size_kb`. With the observed `IDS_FLAGS=0xC`, the pinned common code derives `has_dedicated_vram=true`. Given the observed zero VRAM and nonzero GTT, the current arithmetic produces no VRAM heap and a GTT heap. Its memory type is host-visible/coherent GTT; no device-local VRAM memory type is added by this path.
- This is a real integration mismatch to investigate, not proof that all compute allocations fail. It means a naive family/IP bypass would still expose a memory model that differs from the ordinary RADV discrete-GPU assumption. Samsung SGPU BO placement, cacheability, and device-local semantics must be mapped before changing the heap policy.
- The common code also sets `max_heap_size_kb = vram_size_kb` when `has_dedicated_vram` is true. For the observed zero-VRAM report that value is zero. This field is not, by itself, proof of a RADV allocation limit; the exact pinned RADV Vulkan path must be evaluated independently.

### Immediate implementation constraints

1. Add a fail-closed PCI-bus capability gate to the MGFX1 bring-up audit; do not synthesize PCI identity.
2. Keep the current GTT-only interpretation explicit in the hardware profile. Do not flip the Fusion flag in userspace.
3. Before a RADV integration patch, define the SGPU memory domains and CPU/device visibility from Samsung kernel allocation code, then test the corresponding BO allocation/import/export behavior.
4. Family 147 and GFX 10.0 remain unsupported by ACO until the shader ISA and backend mapping are independently established.