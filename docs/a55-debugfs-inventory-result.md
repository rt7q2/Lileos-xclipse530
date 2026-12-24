# A55 DebugFS ring inventory result

Date: 2026-12-24  
Device: Samsung Galaxy A55 / Exynos 1480 / Xclipse 530  
Probe: `tools/a55_ring_inventory.sh`

User-run output:

```text
MODE=READ_ONLY_DEBUGFS_DIRECTORY_INVENTORY
RING_FILES=NONE_VISIBLE
NOTE=debugfs may be unmounted, restricted, or this kernel may omit CONFIG_DEBUG_FS
```

## Interpretation

This is an inconclusive observability result, not evidence that GPU rings do not exist or are inactive. The script only enumerates filenames under the conventional DRM debugfs directories. It deliberately does not open ring files, inspect register state, or read GPU memory.

Possible explanations include debugfs not being mounted, access restrictions, a different debugfs layout, or the kernel omitting the relevant debugfs entries. No conclusion about scheduler readiness or ring activity can be drawn from this result.

## What source audit establishes independently

The Samsung SGPU `gfx_v10_0_sw_init()` implementation contains Vangogh Lite-specific topology and PIO queue mapping. The generic AMDGPU CS parser obtains the context scheduler entity for the submitted `(ip_type, ip_instance, ring)` tuple. The context layer creates entities based on the AMDGPU per-IP entity counts, while actual scheduling requires corresponding scheduler instances to have been initialized and ready.

Consequently, debugfs filenames are not a required prerequisite for a future CS test. The more useful next read-only evidence is the kernel's DRM/sysfs-visible device and driver metadata plus the SGPU initialization logs, if exposed to the shell. A failed or unavailable source must be reported as unavailable, not interpreted as a negative hardware result.

## Status

- GFX/COMPUTE IP discovery: passed (one instance each; nonzero advertised ring masks).
- GEM/context/GPUVA lifecycle: passed for one bounded 4 KiB object.
- Host binary/timeline syncobj: passed.
- DebugFS ring filename inventory: no entries visible; inconclusive.
- GPU CS submission and GPU-produced completion fence: not tested.
