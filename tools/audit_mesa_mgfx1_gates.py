#!/usr/bin/env python3
"""Fail-closed audit of the pinned upstream Mesa MGFX1 bring-up gates.

This does not claim hardware support. It detects the exact upstream rejection
paths that must be addressed by a reviewed, evidence-backed implementation.
"""
from pathlib import Path
import sys

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else "mesa")
gpu = (ROOT / "src/amd/common/ac_gpu_info.c").read_text()
checks = {
    "unknown ASIC hard rejection": (
        'if (info->family == CHIP_UNKNOWN)' in gpu
        and 'AC_QUERY_GPU_INFO_UNIMPLEMENTED_HW' in gpu
    ),
    "GFX 10.0 absent from accepted version mapping": (
        'ver_major == 10 && info->ip[AMD_IP_GFX].ver_minor == 1' in gpu
        and 'ver_major == 10 && info->ip[AMD_IP_GFX].ver_minor == 0' not in gpu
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
print("MESA_AUDIT=PINNED_REJECTION_GATES_CONFIRMED")
print("MGFX1_SUPPORT=NOT_IMPLEMENTED")
