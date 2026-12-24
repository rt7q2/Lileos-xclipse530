# A55 bounded GTT GEM lifecycle probe

This probe advances one step beyond DRM queries and host-side syncobjs.

## What it does

Against the real `/dev/dri/renderD128` node, it performs one small operation:

1. Request a single 4096-byte GEM buffer in the GTT domain with 4096-byte alignment.
2. If creation succeeds, immediately release its GEM handle with `DRM_IOCTL_GEM_CLOSE`.
3. Report both ioctl results and preserve errno on failure.

The object is temporary and the probe does not mmap it, bind a GPU virtual address, create a GPU context, submit an IB, execute shaders, access registers, or alter persistent device configuration.

The UAPI structures and ioctl numbers are independently declared from Linux DRM UAPI definitions. The requested memory domain is GTT because the A55 probe reports zero dedicated VRAM and a system-memory-backed GTT heap.

## Build

The GitHub Actions workflow compiles this program with both the host compiler and Android NDK AArch64 API 34 compiler, with warnings treated as errors. The Android binary is published as a short-lived workflow artifact.

## Run on the A55

After downloading and extracting the Android ARM64 artifact into Termux:

```sh
chmod 755 ./a55-gem-probe
su -c './a55-gem-probe /dev/dri/renderD128'
```

Root is used to match the already-tested access context; do not change device-node permissions or SELinux policy to make the probe run.

## Interpretation

- `GTT_GEM_CREATE=PASS` proves that the kernel accepted this bounded GTT BO creation request.
- `GEM_CLOSE=PASS` proves the temporary handle was released successfully.
- `EINVAL`, `ENOTTY`, `ENOMEM`, or another errno must be preserved; do not silently retry in another memory domain.
- Success does **not** prove GPUVM mapping, CPU mapping, cache coherency, image tiling, dma-buf interoperability, command submission, or shader execution.

## Safety boundary

This is a minimal allocation-lifecycle test, not a stress test. It requests only 4 KiB once. It is not a graphics benchmark and does not change the active driver or Vulkan configuration.

## Observed A55 result

**Hardware run:** 2026-12-24, Galaxy A55 SM-A556E, `/dev/dri/renderD128`, executed as root.

```text
DEVICE=/dev/dri/renderD128
OPEN=PASS
GTT_GEM_CREATE=PASS handle=1 size=4096 alignment=4096
GEM_CLOSE=PASS
MODE=ONE_4K_GTT_OBJECT_CREATE_AND_CLOSE
GPU_VA_BIND=NOT_TESTED
GPU_SUBMISSION=NOT_TESTED
```

The phone accepted and released the requested 4 KiB GTT object. This is direct evidence for that allocation lifecycle only; it does not establish GPUVM, command submission, shader execution, or a working RADV Vulkan driver.
