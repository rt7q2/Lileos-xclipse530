# A55 context and GPUVM lifecycle probe

**Target:** Galaxy A55 SM-A556E / Xclipse 530 / `/dev/dri/renderD128`.

This probe is a bounded follow-up to `a55-gem-probe`. It performs:

1. One 4 KiB GTT GEM allocation.
2. One AMDGPU context create/free pair.
3. One 4 KiB GPU virtual-address map/unmap pair at `0x08010000`, within the VA range reported by the A55 read-only preflight.
4. GEM handle close.

It does **not** submit command buffers, execute shaders, mmap the BO, read registers, run stress tests, change node permissions, or write persistent configuration. The VA chosen is aligned and sits just above the A55-reported VA base `0x08000000`.

## Build

The Android ARM64 binary is built by the repository's `build-radv-android-aarch64` CI job and published as:

`a55-vm-probe-android-arm64-<commit-sha>`

## Run on the phone

Run only after the separate 4 KiB GEM probe reports both `GTT_GEM_CREATE=PASS` and `GEM_CLOSE=PASS`.

After extracting the artifact in Termux:

```sh
chmod 755 ./a55-vm-probe
su -c './a55-vm-probe /dev/dri/renderD128'
```

Do not change permissions on the DRM node or SELinux policy.

## Interpretation

A successful result should include:

- `GTT_GEM_CREATE=PASS`
- `CTX_CREATE=PASS` and `CTX_DESTROY=PASS`
- `GPU_VA_MAP=PASS` and `GPU_VA_UNMAP=PASS`
- `GEM_CLOSE=PASS`

This establishes only basic allocation/context/VM lifecycle compatibility through the vendor's AMDGPU-compatible UAPI. It does not establish command submission, fence semantics, shader ISA, register programming, image tiling, display integration, or Vulkan conformance.

If a step fails, preserve the exact errno and message. Do not retry repeatedly or increase allocation sizes; one failed lifecycle probe is sufficient evidence for the next source-level investigation.

## Validation boundary

The CI compiler check verifies the Android ARM64 ABI layout and warnings-as-errors build only. Actual kernel acceptance must be measured on the phone; a successful cross-build is not a PASS for GEM, context, or GPUVM operations.

## Observed A55 result

**Hardware run:** 2026-12-24, Galaxy A55 SM-A556E, `/dev/dri/renderD128`, executed as root.

```text
OPEN=PASS
GTT_GEM_CREATE=PASS handle=1 size=4096 alignment=4096
CTX_CREATE=PASS id=1
GPU_VA_MAP=PASS va=0x8010000 size=4096
GPU_VA_UNMAP=PASS
CTX_DESTROY=PASS
GEM_CLOSE=PASS
GPU_SUBMISSION=NOT_TESTED
SHADER_EXECUTION=NOT_TESTED
MODE=ONE_4K_GTT_BO_CONTEXT_AND_GPUVA_LIFECYCLE
```

All bounded operations in this probe passed on the phone. This is direct evidence for the tested GEM/context/GPUVA lifecycle only; it is not evidence of command submission, shader execution, or a working RADV Vulkan driver.
