#!/usr/bin/env python3
"""Fail-closed audit of the pinned upstream Mesa MGFX1 bring-up gates.

This does not claim hardware support. It detects the exact upstream rejection
paths that must be addressed by a reviewed, evidence-backed implementation.
"""
from pathlib import Path
import sys

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else "mesa")
gpu = (ROOT / "src/amd/common/ac_gpu_info.c").read_text()
radv_ws = (ROOT / "src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c").read_text()
radv_mem = (ROOT / "src/amd/vulkan/radv_physical_device.c").read_text()
family_header = (ROOT / "src/amd/addrlib/src/amdgpu_asic_addr.h").read_text()
family_values = {
    int(value, 0)
    for value in __import__("re").findall(
        r"^\s*#define\s+FAMILY_[A-Z0-9_]+\s+(0x[0-9a-fA-F]+|[0-9]+)",
        family_header,
        __import__("re").M,
    )
}
checks = {
    "pinned baseline DRM floor is exactly 42": (
        "if (info->drm_minor < 42)" in gpu
        and "only compatible with 3.42.0" in gpu
    ),
    "pinned baseline requires syncobj wait provider": (
        "ac_drm_device_get_sync_provider(dev)->wait == NULL" in gpu
    ),
    "unknown ASIC hard rejection": (
        'if (info->family == CHIP_UNKNOWN)' in gpu
        and 'AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW' in gpu
    ),
    "observed family 147 absent from pinned Mesa family constants": (
        144 in family_values
        and 147 not in family_values
        and "case FAMILY_VGH:" in gpu
        and "identify_chip(VANGOGH);" in gpu
    ),
    "VGH compatibility fix does not cover observed family 147": (
        "device_info.family == FAMILY_VGH" in gpu
        and "device_info.family == 147" not in gpu
    ),
    "GFX 10.0 absent from accepted version mapping": (
        'ver_major == 10 && info->ip[AMD_IP_GFX].ver_minor == 1' in gpu
        and 'ver_major == 10 && info->ip[AMD_IP_GFX].ver_minor == 0' not in gpu
    ),
    "memory sizing uses reported GTT and VRAM heaps": (
        "meminfo.gtt.total_heap_size" in gpu
        and "meminfo.vram.total_heap_size" in gpu
        and "info->has_dedicated_vram = !(device_info.ids_flags & AMDGPU_IDS_FLAGS_FUSION)" in gpu
    ),
    "RADV requires valid PCI bus information": (
        "ac_query_gpu_info(fd, ws->dev, &ws->info, true)" in radv_ws
        and "require_pci_bus_info && !info->pci.valid" in gpu
        and "return AC_QUERY_GPU_INFO_FAIL" in gpu
    ),
    "RADV exposes GTT as host-visible coherent memory": (
        "if (gart_index >= 0)" in radv_mem
        and "RADEON_DOMAIN_GTT" in radv_mem
        and "VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT" in radv_mem
    ),
    "RADV device-local memory types require a VRAM heap": (
        "if (vram_index >= 0 || visible_vram_index >= 0)" in radv_mem
        and "VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT" in radv_mem
    ),
    "AMDGPU firmware query path present": (
        'AMDGPU_INFO_FW_GFX_MEC' in gpu
        and 'AMDGPU_INFO_FW_GFX_PFP' in gpu
    ),
}
for name, passed in checks.items():
    print(f"{name}: {'FOUND' if passed else 'NOT_FOUND'}")
if not all(checks.values()):
    raise SystemExit("MESA_AUDIT=SOURCE_CHANGED_REVIEW_REQUIRED")
print("MESA_DRM_MINIMUM=3.42")
print("MESA_SYNCOBJ_WAIT_REQUIRED=1")
print("RADV_PCI_BUS_INFO_REQUIRED=1")
print("RADV_GTT_MEMORY_HOST_VISIBLE=1")
print("RADV_DEVICE_LOCAL_TYPES_REQUIRE_VRAM_HEAP=1")
print("MESA_FAMILY_VGH=144")
print("OBSERVED_SGPU_FAMILY=147")
print("MESA_AUDIT=PINNED_REJECTION_GATES_CONFIRMED")
print("MGFX1_SUPPORT=NOT_IMPLEMENTED")
