<div align="center">

# Lileos-xclipse530

**Independent Mesa/RADV porting effort for Samsung Galaxy A55 — Xclipse 530**

![GPU](https://img.shields.io/badge/GPU-Xclipse_530-red)
![Platform](https://img.shields.io/badge/Android-14+-green)
![Status](https://img.shields.io/badge/status-porting_work_in_progress-orange)

</div>

---

## Project goal

Build and maintain an Xclipse 530 Vulkan driver using the official Mesa source tree as the upstream base, without importing or depending on JimVulkan's implementation.

This repository is the project control plane (CI, build configuration, documentation and project-specific changes). The independent Xclipse hardware-support implementation does **not** exist yet. A successful Mesa source checkout or CI audit is not a usable driver.

## Target device

- Samsung Galaxy A55 (SM-A556E)
- Exynos 1480
- Samsung Xclipse 530

## Current status

- [x] Separate development branch created.
- [x] Official Mesa upstream selected: https://gitlab.freedesktop.org/mesa/mesa
- [x] Legacy external-source build path replaced with official Mesa CI.
- [ ] Validate the Xclipse 530 kernel/userspace interface against upstream RADV's amdgpu winsys assumptions.
- [ ] Implement independent device discovery, winsys/KMD integration and hardware-specific support.
- [x] Cross-compile the pinned upstream RADV baseline for Android arm64 (build-only; no Xclipse support).
- [ ] Build an Xclipse 530-enabled Android arm64 Vulkan ICD from the independent source.
- [x] Execute a real SPIR-V compute shader through the stock Samsung Vulkan ICD on SM-A556E (baseline only).\n- [ ] Execute the same shader through the independent Lileos/RADV ICD.\n- [ ] Run Vulkan conformance/smoke tests and real-device stability tests on SM-A556E.
- [ ] Profile GameNative/Winlator workloads and apply measured optimizations.

## Important

Until the independent hardware-support work is implemented and tested, this branch does not produce an installable Xclipse 530 driver. Do not install artifacts from this workflow: they are unmodified upstream baseline builds and contain no Xclipse 530 support.

## Documentation

- [Independent porting plan](docs/INDEPENDENT_PORT.md)
- [A55 vendor-kernel hardware profile](docs/a55-samsung-kernel-profile.md)
- [A55 pinned Mesa discovery audit](docs/a55-pinned-mesa-discovery-audit.md)
- [A55 first controlled CS probe](docs/a55-first-cs-probe.md)
- [Xclipse 530 hardware and shader-target profile](docs/a55-xclipse530-hardware-profile.md)
- [Independent MGFX1 identity profile implementation](docs/a55-mgfx1-profile-implementation.md)
- [RADV Xclipse engineering reference study](docs/a55-upstream-xclipse-reference-study.md)
- [Samsung MGFX1 identity audit](docs/a55-samsung-gpu-identity-audit.md)
- [A55 command-submission audit](docs/a55-command-submission-audit.md)
- [A55 preflight and syncobj probe](docs/a55-radv-preflight.md)\n- [A55 stock Vulkan shader-core profile probe](docs/a55-vulkan-profile.md)
- [A55 Vulkan compute shader execution probe](docs/a55-vulkan-compute-probe.md)
- [A55 bounded GTT GEM lifecycle probe](docs/a55-gem-probe.md)
- [Compatibility status](COMPATIBILITY.md)
- [Changelog](CHANGELOG.md)

## Upstream

Mesa is the only code upstream intended for this effort. The project will preserve Mesa's file-level licensing and notices, and will document every local patch with its rationale and test evidence.
