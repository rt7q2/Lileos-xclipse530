# Xclipse 530 hardware profile and shader-target evidence

## Device identity

The matching A556E kernel source identifies the GPU as Samsung SGPU / Vangogh Lite, with the phone reporting:
- `CHIP_REV=0x01300100` (MGFX1_MID EVT0 in the Samsung header);
- kernel DRM device ID `0x73a0`;
- GFX and COMPUTE IP version 10.0;
- one GFX IP block and one COMPUTE IP block.

Samsung's official Exynos 1480 product page describes Xclipse 530 as based on the "latest mobile AMD RDNA architecture". It does not publish an exact RDNA generation or an AMD shader-ISA target:
https://semiconductor.samsung.com/processor/mobile-processor/exynos-1480/

Some third-party launch-era articles label Xclipse 530 RDNA 2, but this is not an official ISA disclosure. The project must not convert that marketing-level claim into a hardcoded `GFX10_3` compiler target without further evidence.

## Public Vulkan observation (corroborative, not this handset's live result)

Vulkan Hardware Database report 35046 is for **SM-A5560**, not the user's SM-A556E. It was submitted on 2024-12-05 with Android 14 and Samsung proprietary driver 2.0.0 (revision `74ec410b4d`). It reports:
- Vulkan API 1.3.231;
- device name Samsung Xclipse 530;
- vendor ID `0x144d`;
- device ID `0x01300100`, matching the A55 kernel chip-revision value;
- one shader engine, one shader array per engine, two compute units per shader array, two SIMDs per CU;
- wavefront size 64, 16 wavefronts per SIMD, 1024 VGPRs/SIMD, 2048 SGPRs/SIMD;
- subgroup size 64, with subgroup-size-control limits 32–64;
- queue family 0: four queues with GRAPHICS, COMPUTE, TRANSFER and SPARSE_BINDING; queue family 1: two queues with COMPUTE, TRANSFER and SPARSE_BINDING;
- `shaderFloat16=true`, `shaderInt8=true`;
- `textureCompressionBC=false`, `textureCompressionASTC_LDR=true`, `textureCompressionETC2=true`.

Report: https://vulkan.gpuinfo.org/displayreport.php?id=35046

The matching A556E SGPU source's `gfx_v10_0_gpu_early_init()` reads `mmCC_GC_SHADER_ARRAY_CONFIG` for MGFX generation 1/2 and computes active CUs as `2 * (16 - inactive_wgp_count)`. That is structurally consistent with the two-CU public Vulkan report, but the report is still from a different regional variant and older firmware.

## What this establishes

1. Xclipse 530 is an AMD RDNA-family GPU, per Samsung.
2. A public Xclipse 530 Vulkan report exposes a two-CU, one-SE/one-SA topology and 64-wide wavefronts with subgroup-size range 32–64.
3. The public driver does not expose BC texture compression in that report.
4. The kernel's raw IP version 10.0 is a kernel IP-block version, not proof that the shader compiler target is GFX10.0.
5. The exact ACO target and supported instruction subset remain unverified.

## What this does not establish

- It does not prove that Xclipse 530 is instruction-for-instruction compatible with AMD `gfx1030` / GFX10.3.
- It does not prove wave32 and wave64 code-generation rules for this specific MGFX1_MID EVT0 part.
- It does not prove the availability of all RDNA2 instructions, cache operations, LDS behavior, export semantics, packed math, or compiler workarounds.
- It does not justify copying an AMD family ID or mapping the device to Navi/VanGogh in Mesa.
- It does not establish BC support for RADV. The proprietary driver's reported BC=false is a strong warning not to expose BC formats without actual format queries and tests.

## Engineering consequence

Keep family 147/MGFX as an explicit unrecognized family in the pinned RADV baseline until a proper MGFX1 device profile exists. The next shader-compiler work should compare:
- Samsung's M1 register map and hardware config;
- kernel-reported CU/WGP/SIMD/wavefront topology;
- public Vulkan shader-core properties;
- official AMD RDNA ISA documentation and ACO's GFX10.3 instruction model.

Only then should a local experimental MGFX profile select a GFX10.x compiler target. The no-shader CS writeback prerequisite passed on the user's SM-A556E (see [first CS probe](a55-first-cs-probe.md)); it is not proof of shader compatibility.

## Conflicting architecture labels

Third-party descriptions disagree: some call Xclipse 530 RDNA 2, while the CPU/GPU architecture catalog calls it RDNA 3 based. Neither label is sufficient to select an ACO ISA target. Samsung's public product description only establishes the broader AMD RDNA lineage. Keep the exact target unverified.

Sources: https://www.notebookcheck.net/Samsung-Xclipse-530-Benchmarks-and-Specs.831257.0.html and https://github.com/azhirnov/cpu-gpu-arch/blob/main/gpu/Samsung-Xclipse.md . AMD's RDNA 1.0 ISA document describes wave32 and wave64 for AMD RDNA, but is not an Xclipse 530 ISA specification: https://www.amd.com/content/dam/amd/en/documents/radeon-tech-docs/instruction-set-architectures/rdna-shader-instruction-set-architecture.pdf .

Next implementation milestone: separate a device-specific discovery profile from compiler target selection. Do not silently map family 147 to VGH or expose an unverified shader target. The on-device CS writeback result establishes submission only.

## Exact revision gate

The preflight classifier now recognizes only the observed tuple `device_id=0x73a0`, `family=147`, `chip_rev=0x01300100`. Other revisions remain unclassified rather than being labeled Xclipse 530 based on a broad generation match. This is a conservative identity gate, not a shader compatibility claim.

## Shader bring-up boundary

The successful GFX and COMPUTE memory-writeback probes do not execute shaders. A future shader execution test must separately establish the compiler target, shader program setup, and expected output. Do not infer these from the kernel's IP version or from a successful command submission.
