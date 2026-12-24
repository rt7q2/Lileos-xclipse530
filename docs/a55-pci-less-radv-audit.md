# Pinned RADV non-PCI initialization audit

Date: 2026-12-24

Pinned Mesa revision: `a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`

This audit inspects the exact pinned source. It does not modify Mesa, select a GPU ISA, or claim that RADV initializes on the A55.

## Confirmed source hazards

### 1. PCI is a hard requirement in common GPU discovery

File: `src/amd/common/ac_gpu_info.c`

In `ac_query_gpu_info()`, the code sets:

```c
info->pci.valid = ac_drm_query_pci_bus_info(dev, info) == 0;
if (require_pci_bus_info && !info->pci.valid)
   return AC_QUERY_GPU_INFO_FAIL;
```

For the handset's platform DRM device, the observed device is not PCI-backed. Any RADV caller passing `require_pci_bus_info=true` will fail before GPU discovery completes. Changing the argument to false is necessary but not sufficient.

### 2. RADV unconditionally dereferences the PCI bus-info pointer

File: `src/amd/vulkan/radv_physical_device.c`, physical-device initialization around lines 2538-2543:

```c
if (drm_device) {
   ...
   pdev->bus_info = *drm_device->businfo.pci;
```

A platform DRM device may have no PCI bus-info object. The unconditional dereference is unsafe for that case. A correct port must guard the pointer and must not manufacture a PCI address.

### 3. PCI bus-info extension is advertised unconditionally

File: `src/amd/vulkan/radv_physical_device.c`, supported-extension table around line 807:

```c
.EXT_pci_bus_info = true,
```

The physical-device properties path later reads `pdev->bus_info.domain/bus/dev/func`. A non-PCI device must not advertise PCI bus information as if it had a real PCI location. The extension must be conditional on verified PCI data, and the property path must remain initialized and safe when the extension is absent.

### 4. Device UUID generation is PCI-derived

File: `src/amd/common/ac_gpu_info.c`, `ac_compute_device_uuid()`, around lines 1708-1727.

The function warns when `info->pci.valid` is false, then fills the UUID from the PCI domain/bus/device/function tuple. With no PCI tuple this produces an all-zero UUID. That is not an acceptable final identity strategy for multiple physical devices or stable cache/device identity.

## Exact call chain confirmed\n\nThe pinned RADV AMDGPU winsys sets the DRM major/minor and then calls `ac_query_gpu_info(..., true)` at line 272. The PCI rejection is therefore reached in common discovery before RADV's later physical-device initialization. The later `drm_device->businfo.pci` dereference is a second, separate failure point; fixing only one cannot bring up the device.\n\n## Required implementation order

1. Make the common discovery caller permit a non-PCI device only for a positively identified, allow-listed MGFX1/A55 tuple. Keep the default behavior unchanged for all other GPUs.
2. Guard `drm_device->businfo.pci`; zero-initialize the storage and expose `VK_EXT_pci_bus_info` only when the PCI pointer and the common PCI validity flag are both true.
3. Define a stable, collision-resistant non-PCI device UUID from verified platform identity. Do not derive it from a fabricated PCI address, and do not ship an all-zero UUID. Check all consumers of `info->pci` and `pdev->bus_info` before implementing this.
4. Add tests for: PCI device unchanged; non-PCI MGFX1 accepted; unrelated non-PCI AMD device rejected; null bus-info pointer; extension hidden for non-PCI; UUID stable and nonzero for the allow-listed device.
5. Only after these pass, continue to family/IP classification and memory initialization.

## Explicitly unresolved

- **Resolved:** the exact pinned caller is `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c:272`; it calls `ac_query_gpu_info(fd, ws->dev, &ws->info, true)`. The physical-device bus pointer dereference is independently confirmed at `src/amd/vulkan/radv_physical_device.c:2542`.
- A stable device-identity source for the A55 has not yet been established. The observed `0x73a0`, family 147, chip revision `0x01300100`, and platform DRM identity are candidates, but uniqueness across multiple identical devices and persistence requirements need validation.
- No ACO ISA target or GFX level is selected by this audit.

## Safety boundary

Do not merely flip the PCI requirement globally. Do not dereference a missing PCI pointer. Do not fabricate a PCI address. Do not advertise `VK_EXT_pci_bus_info` for a platform device. Do not treat a passing stock-driver compute test as proof that RADV can submit work.
