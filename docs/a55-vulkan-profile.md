# A55 stock Vulkan shader-core profile probe

## Purpose

`tools/a55_vulkan_profile.c` queries the Vulkan implementation already installed on the SM-A556E. It is a read-only capability query: it creates a Vulkan instance, enumerates physical devices, extensions, queue families, subgroup properties and (when advertised) `VK_AMD_shader_core_properties`.

It does **not** create a Vulkan device or queue, allocate GPU memory, compile shaders, create pipelines, or submit work. It does not load or test the independent Lileos ICD.

## Why this probe exists

The A55's SGPU UAPI reports family 147, chip revision `0x01300100`, and GFX/COMPUTE IP 10.0. Those values are sufficient to identify the MGFX1_MID EVT0 device and validate command submission, but they do not identify the shader ISA or ACO target.

The stock Vulkan driver's shader-core properties provide an exact-device cross-check for (particularly important because of the 32-versus-64 wavefront discrepancy above):
- shader engines and shader arrays;
- compute units and SIMDs;
- wavefront size and waves per SIMD;
- SGPR/VGPR allocation limits and granularity;
- subgroup size and supported subgroup operations;
- exposed Vulkan queue-family topology.

These values are driver-reported hardware properties. They are useful evidence, but they are not a substitute for an authoritative shader ISA specification or proof that ACO's GFX10/GFX10.3 instruction selection is compatible.

## Build and run

CI builds an Android arm64 executable with the Android NDK. Download the `a55-vulkan-profile` artifact from the [probe validation workflow](https://github.com/rt7q2/Lileos-xclipse530/actions/workflows/validate-a55-cs-probe.yml), copy it to the phone, then run:

```sh
chmod +x ./a55-vulkan-profile
./a55-vulkan-profile
```

The tool uses Android's `libvulkan.so` through `dlopen`; it does not link to or replace the system Vulkan loader.

## Interpretation

- `DEVICE_NAME`, `VENDOR_ID`, and `DEVICE_ID` identify the physical device selected by the stock Vulkan driver.
- `AMD_SHADER_CORE_PROPERTIES=PASS` means the driver advertises and returned the AMD shader-core properties structure. A value of `UNSUPPORTED` means the extension is not advertised; it does not mean the GPU lacks the corresponding hardware.
- `WAVEFRONT_SIZE` and `SUBGROUP_SIZE` must not be conflated. The former is the driver's shader-core property; the latter is the Vulkan subgroup execution property.
- Queue family flags/counts are the stock driver's exposed Vulkan queues, not the raw DRM ring bitmasks.
- `PROBE_MODE=VULKAN_PROPERTIES_ONLY` confirms that no Vulkan device or workload was created.

## Current limitation

Even a complete profile does not reveal instruction encodings, ISA revision, cache-control semantics, descriptor layout, or ACO workarounds. It must not be used alone to select `GFX10` or `GFX10_3`. The independent driver remains unsupported until those compiler and hardware contracts are established and a minimal shader is executed through the independent path.
