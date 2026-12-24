# Compatibility status

## Target

Samsung Galaxy A55 (SM-A556E), Exynos 1480, Xclipse 530.

## Independent branch status

**Not yet supported by an independently implemented driver.**

The branch builds an unmodified upstream RADV baseline for Linux x86-64 and Android ARM64. This validates Mesa's build configuration and the Android NDK cross-toolchain only. The binaries are not Xclipse-enabled, have not been installed on the phone, and must not be treated as usable A55 drivers. No independent Xclipse 530 rendering support has been implemented.

## Verified CI artifacts

- Official Mesa commit: `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`.
- Android NDK: `29.0.14206865`, target API 34.
- Android RADV baseline: [artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51604904175/artifacts/17776166647), ELF64 AArch64, SONAME `libvulkan_radeon.so`.
- Android RADV binary SHA-256: `a2058200b8987c0707e9e89570d47ad3309becb0da9ab5e3958556aaae6a220f`.
- Linux x86-64 RADV baseline: [artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51604904175/artifacts/17776560552).
- Android AArch64 host-side syncobj probe: [artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51604904175/artifacts/17774249783). It creates/signals/waits/destroys temporary binary and timeline syncobjs; it does not submit GPU work.
- CI run: https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51604904175 (both build jobs successful).

## Current source-level blockers

- The CI-pinned Mesa commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` requires DRM 3.42.0; the A55 meets that floor exactly.
- Pinned Mesa does not map family 147/MGFX to a chip, and raw GFX 10.0 does not map to a supported `gfx_level`.
- No A55 RADV Vulkan ICD has been initialized or used to submit a userspace command buffer.
- See [pinned Mesa discovery audit](docs/a55-pinned-mesa-discovery-audit.md) for the ordered source-level gates.

## Required evidence before claiming compatibility

1. Host-side binary and timeline syncobj probe results from the actual A55 render node.
2. Controlled GEM allocation, GPUVM mapping, and context lifecycle tests.
3. Carefully gated queue-submission and GPU-fence tests.
4. Vulkan ICD loads and enumerates on SM-A556E.
5. Vulkan smoke and conformance tests complete.
6. Real-game tests complete without GPU hangs or device loss.
7. Results include driver commit, game version, settings, resolution, FPS methodology and thermal conditions.
