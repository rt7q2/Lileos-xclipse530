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


## SM-A556E live result (2026-12-24)

The user executed the Android arm64 binary on the target phone. Initial execution from shared storage was blocked by Android's noexec mount policy; copying the same binary into Termux's private home directory allowed it to run.

Observed output:

\`\`\`text
GPU=Samsung Xclipse 530
VULKAN_API=1.3.304
COMPUTE_SHADER_EXPECTED=0x00c0ffee
COMPUTE_SHADER_ACTUAL=0x00c0ffee
COMPUTE_SHADER=PASS
\`\`\`

### What this closes

- The selected Samsung Vulkan ICD created a compute pipeline from the embedded SPIR-V module.
- The compute queue dispatched the shader.
- The shader's storage-buffer write became visible to the host after fence completion and the required memory visibility operation.
- The host readback exactly matched the expected sentinel.

This is the first confirmed shader execution on the user's exact SM-A556E in this project. It closes the stock-driver shader-execution baseline gate.

### What remains open

- The selected ICD was Samsung's proprietary driver, not the independent Lileos/RADV ICD.
- This single shader does not identify the hardware ISA, validate ACO's instruction selection, or prove support for the full RDNA instruction set.
- It does not validate graphics stages, images, descriptors beyond this storage buffer, barriers across queues, or long-running workloads.

Next compiler bring-up should use this known-good SPIR-V workload as a differential reference, then add isolated arithmetic, memory, subgroup and synchronization cases while preserving the exact output checks.
