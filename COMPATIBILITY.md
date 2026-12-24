# Compatibility status

## Target

Samsung Galaxy A55 (SM-A556E), Exynos 1480, Xclipse 530.

## Independent branch status

**Not yet supported by an independently implemented driver.**

The branch builds an unmodified upstream RADV baseline for Linux x86-64 and Android ARM64. This validates Mesa's build configuration and the Android NDK cross-toolchain only. The binaries are not Xclipse-enabled, have not been installed on the phone, and must not be treated as usable A55 drivers. No independent Xclipse 530 rendering support has been implemented.

## Verified CI artifacts

- Official Mesa commit: `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`.
- Android NDK: `29.0.14206865`, target API 34.
- Latest completed full CI validation: [run 51618024379](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51618024379); Linux and Android jobs both succeeded.
- Android RADV upstream baseline: [artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51618024379/artifacts/17782075370), ELF64 AArch64, SONAME `libvulkan_radeon.so`.
- Linux x86-64 RADV upstream baseline: [artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51618024379/artifacts/17781621191).
- Latest standalone probe validation: [run 51619103508](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51619103508); Linux and Android arm64 compile jobs both succeeded, including the exact-device/IP safety gate.
- Android AArch64 first GFX/COMPUTE CS probe: [latest artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51619103508/artifacts/17781481827). It passed on the SM-A556E: both GFX and COMPUTE submissions, fence waits and four-word GPU writebacks succeeded.
- Read-only stock Vulkan shader-core profile probe: [source](tools/a55_vulkan_profile.c), [build artifact and CI result](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51623352148). The Android arm64 executable queries the system Vulkan driver's physical-device, subgroup, shader-core extension and queue-family properties; it does not create a device or submit GPU work. The exact-device run is still pending.\n- Android AArch64 DRM IP probe: [artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51618024379/artifacts/17780364179).
- Android AArch64 GEM and VM lifecycle probes: [GEM artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51618024379/artifacts/17781781531), [VM artifact](https://github.com/rt7q2/Lileos-xclipse530/actions/runs/51618024379/artifacts/17780159660).
- The RADV artifacts are still unmodified upstream baseline builds. They are not Xclipse-enabled, have not been installed on the phone, and are not usable A55 drivers.

## Current source-level blockers

- The CI-pinned Mesa commit `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8` requires DRM 3.42.0; the A55 meets that floor exactly.
- Pinned Mesa does not map family 147/MGFX to a chip, and raw GFX 10.0 does not map to a supported `gfx_level`.
- No A55 RADV Vulkan ICD has been initialized. The standalone CS probe successfully submitted GFX and COMPUTE memory-write commands on the phone; shader execution remains untested.
- See [pinned Mesa discovery audit](docs/a55-pinned-mesa-discovery-audit.md) for the ordered source-level gates.

## Required evidence before claiming compatibility

1. **Passed on SM-A556E:** GFX and COMPUTE CS writeback, fences and resource cleanup. [Result](docs/a55-first-cs-probe.md).
2. Run the stock Vulkan shader-core profile probe on the SM-A556E, then establish a defensible MGFX1_MID shader ISA / ACO target and implement the family-specific RADV hardware profile.
3. Build an Xclipse-enabled RADV ICD and verify it loads and enumerates on SM-A556E.
4. Pass compute-shader and minimal graphics-pipeline smoke tests.
5. Validate formats, memory, synchronization, queue behavior, Vulkan features and extensions.
6. Run Vulkan conformance and real-game tests without GPU hangs or device loss.
7. Record driver commit, game version, settings, resolution, FPS methodology and thermal conditions.
