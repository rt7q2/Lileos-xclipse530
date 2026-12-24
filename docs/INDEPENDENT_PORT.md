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

This is direct evidence that the stock A55 graphics stack is driven by Samsung's `sgpu` kernel module and Exynos DRM integration, not by the Linux `amdgpu` KMD expected by the normal upstream RADV winsys path. Consequently, simply compiling upstream RADV for Android cannot make it operate on this device.

The empty `/dev/dri` listing is an important observation, but it is not by itself proof that every DRM UAPI is absent: the report does not enumerate all device nodes, ioctl definitions, or vendor submission interfaces. We must identify the exact userspace-to-kernel interface used by the stock Vulkan driver before deciding whether an adapter is feasible.

### Next required evidence

Collect, without changing the phone:

1. Full listing and permissions for `/dev/dri` and other GPU-related nodes.
2. `/sys/class/drm` and `/sys/kernel/debug/dri` availability and contents, where readable.
3. `/sys/devices/platform/10e00000.sgpu/uevent`, `modalias`, `of_node/compatible`, firmware version, and devfreq attributes.
4. GPU-related entries under `/proc`, `/sys/kernel`, and `/sys/module/sgpu/parameters`.
5. The installed Vulkan driver identity and supported Vulkan version/extensions from a stock Vulkan query tool, if available.

Do not attempt to load `amdgpu`, create fake DRM nodes, or replace the stock kernel driver as a diagnostic shortcut. First map the real SGPU ABI and determine whether a userspace bridge can be built safely.
