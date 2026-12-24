# Compatibility status

## Target

Samsung Galaxy A55 (SM-A556E), Exynos 1480, Xclipse 530.

## Independent branch status

**Not yet supported by an independently implemented driver.**

The previous experimental package history in this repository was produced by a workflow that fetched an external Xclipse port. Those results must not be presented as validation of this independent Mesa-based effort.

The branch now cross-compiles an **unmodified upstream RADV baseline** for Android arm64. This validates the Android NDK/Meson toolchain only. It is not Xclipse-enabled, has not been installed on the phone, and must not be treated as a usable A55 driver. No independent Xclipse 530 binary is currently produced by this branch.

## Build pipeline evidence\n\n- Official Mesa commit: `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`.\n- Android NDK: `29.0.14206865`, target API 34.\n- Artifact: `radv-upstream-android-arm64-8b57fb6d9c4536344c82534e084a3916d57c7115`.\n- Output: `libvulkan_radeon.so`, ELF64 AArch64, SONAME `libvulkan_radeon.so`.\n- SHA-256: `a2058200b8987c0707e9e89570d47ad3309becb0da9ab5e3958556aaae6a220f`.\n- CI run: https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51603555343.\n\n## Required evidence before claiming compatibility

- Vulkan ICD loads and enumerates on SM-A556E.
- Vulkan smoke and conformance tests complete.
- Real-game tests complete without GPU hangs or device loss.
- Results include driver commit, game version, settings, resolution, FPS methodology and thermal conditions.
