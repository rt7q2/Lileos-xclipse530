# A55 Vulkan compute shader execution probe

`tools/a55_vulkan_compute_probe.c` is an Android arm64 executable that submits one minimal SPIR-V compute shader through the Vulkan loader. The shader writes the fixed word `0x00c0ffee` into a storage buffer; the program waits for the queue fence and verifies the returned word.

## Build

The `validate-a55-cs-probe` workflow compiles the program with the Android NDK and publishes it in the `a55-cs-probe-android-arm64-<commit>` artifact alongside the existing diagnostic tools.

## Run on the SM-A556E

After downloading the artifact and copying the executable to Termux:

```sh
chmod +x a55-vulkan-compute-probe
./a55-vulkan-compute-probe
```

Expected success markers:

```text
GPU=Samsung Xclipse 530
COMPUTE_SHADER_EXPECTED=0x00c0ffee
COMPUTE_SHADER_ACTUAL=0x00c0ffee
COMPUTE_SHADER=PASS
```

The actual GPU name and Vulkan version are printed by the executable and may differ by firmware.

## Scope and interpretation

- This is a real shader dispatch and result-readback test, unlike the earlier command-submission/writeback probe.
- It uses whichever Vulkan ICD the Android loader selects. On the stock A55 setup this is expected to be Samsung's proprietary Vulkan driver.
- A pass proves that this SPIR-V compute workload executed and wrote the expected result through that selected ICD.
- It does **not** prove RADV works, reveal the machine ISA, validate ACO code generation, or establish full Vulkan correctness.
- The shader is intentionally minimal. It is a bring-up baseline for later differential tests once an independent RADV ICD can be loaded.
- The probe does not change driver settings, install an ICD, or modify the device.

A failure must be preserved with the complete stdout/stderr and Android logcat around the run. Do not interpret a successful build as a successful on-device shader dispatch.
