# Osman-xclipse530

Unofficial performance build of the RADV Vulkan driver for the
**Xclipse 530** (Galaxy A55, Exynos 1480).

## Based on
Derived from [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse),
a port of [Mesa](https://mesa3d.org) RADV to Samsung Xclipse GPUs.
All the real driver work belongs to their authors.
This project is not affiliated with or endorsed by them.

## Changes
- Built with `-O3` and tuned for Cortex-A78.
- Optional variant with VRS 2x2 on by default: faster in heavy scenes, less sharp.

## Downloads
| File | Description |
|---|---|
| `radv-xclipse530-perf.zip` | Full resolution shading |
| `radv-xclipse530-perf-vrs.zip` | VRS 2x2 (disable: `debug.radv_xclipse_vrs=off`) |

## Status
Experimental and not yet benchmarked. Use at your own risk.
Please report problems with this build here, not to the original project.

## License
The upstream Xclipse changes are MIT licensed, Copyright 2026 JimVulkan.
Mesa files keep their own licenses. See the upstream repository and the
`NOTICE.txt` inside each zip. My changes are also MIT licensed.
