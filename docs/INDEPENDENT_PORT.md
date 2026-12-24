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
