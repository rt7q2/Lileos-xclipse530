# Osman-xclipse530

**Unofficial RADV Vulkan driver build for Samsung Xclipse 530**

![GPU](https://img.shields.io/badge/GPU-Xclipse_530-red)
![Platform](https://img.shields.io/badge/Platform-Android_14+-green)
![Status](https://img.shields.io/badge/Status-Experimental-orange)

> Derived from [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse),
> a port of [Mesa](https://mesa3d.org) RADV to Samsung Xclipse GPUs.
> The driver work belongs to the upstream authors.
> This project is not affiliated with or endorsed by them, Samsung or AMD.

## Target device
| | |
|---|---|
| Phone | Samsung Galaxy A55 (SM-A556E) |
| SoC | Exynos 1480 (s5e8845) |
| GPU | Xclipse 530 (TITAN) |

## What this build changes
| Change | Purpose |
|---|---|
| `-O3` optimization | Aims to lower driver CPU overhead |
| `-mtune=cortex-a78` | Tuned for the A55's performance cores |
| VRS 2x2 by default (VRS variant only) | Less GPU work in heavy scenes, at some loss of sharpness |

Performance gains over upstream have **not been measured yet**.

## Variants
| File | Shading |
|---|---|
| `radv-xclipse530-perf.zip` | Full rate |
| `radv-xclipse530-perf-vrs.zip` | VRS 2x2 |

## Build
1. Open the **Actions** tab.
2. Select **build-xclipse530**, then **Run workflow**.
3. Download the **xclipse530-drivers** artifact and unzip it once.

The workflow builds the upstream `main` branch by default, so results can
change as upstream changes. Set `ref` to a tag or commit to pin it.

## Install
1. In your emulator (Winlator, Eden, etc.), open the GPU driver settings.
2. Remove older RADV Xclipse entries.
3. Import one of the zip files without extracting it.
4. Clear the game's shader cache.
5. In Winlator, turn off BCn emulation.

## Runtime switches
Set with `adb shell setprop <name> <value>`, then restart the app.

| Property | Effect |
|---|---|
| `debug.radv_xclipse_vrs` | `2x2`, `2x1` or `off` |
| `debug.radv_xclipse_log` | `1` enables driver logging |
| `debug.radv_xclipse_perf` | `1` logs whether CPU or GPU limits frame time |
| `debug.radv_xclipse_dcc` | `0` disables color compression if textures corrupt |
| `debug.radv_xclipse_mesh` | `0` hides `VK_EXT_mesh_shader` |
| `debug.radv_debug` | `hang` records a GPU hang report |

See the upstream README for the full list.

## Known limitations
- No hardware ray tracing on the Xclipse 530.
- Mesh and task shaders have had limited testing upstream.
- GPU hangs can occur. Reboot the phone before testing again.

## Bug reports
Report problems with this build **here**, not to the upstream project.
Include the game, emulator, variant and a log.

## Credits
- [JimVulkan](https://github.com/JimVulkan): radv-xclipse
- [Mesa](https://mesa3d.org) developers: RADV, ACO, NIR
- Build changes prepared with AI assistance

## License
Upstream Xclipse changes are MIT licensed, Copyright 2026 JimVulkan.
Mesa files keep their own licenses. Changes in this repository are MIT licensed.
Full notices are in `NOTICE.txt` inside each zip.
