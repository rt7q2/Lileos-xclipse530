<div align="center">

# Lileos-xclipse530

**Unofficial RADV Vulkan driver for Samsung Xclipse 530**

![GPU](https://img.shields.io/badge/GPU-Xclipse_530-red)
![Platform](https://img.shields.io/badge/Android-14+-green)
![API](https://img.shields.io/badge/API-Vulkan-A41E22)
![Status](https://img.shields.io/badge/Status-Experimental-orange)

[**⬇️ Download**](https://github.com/rt7q2/Osman-xclipse530/releases) ·
[**🎮 Compatibility**](#-compatibility) ·
[**🐞 Report a bug**](https://github.com/rt7q2/Osman-xclipse530/issues)

</div>

---

> [!NOTE]
> Derived from [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse),
> a port of [Mesa](https://mesa3d.org) RADV to Samsung Xclipse GPUs.
> The driver work belongs to the upstream authors.
> This project is not affiliated with or endorsed by them, Samsung or AMD.

## 📱 Target device
| Component | Details |
|---|---|
| **Phone** | Samsung Galaxy A55 (SM-A556E) |
| **SoC** | Exynos 1480 (s5e8845) |
| **GPU** | Xclipse 530 (TITAN) |

## ⚡ What's different
| Change | Purpose |
|---|---|
| `-O3` optimization | Aims to lower driver CPU overhead |
| `-mtune=cortex-a78` | Tuned for the performance cores |
| VRS 2x2 by default (VRS variant) | Less GPU work in heavy scenes, at some loss of sharpness |

Performance gains over upstream have not been measured yet.

## 📦 Downloads
| File | Best for |
|---|---|
| `radv-xclipse530-perf.zip` | Image quality |
| `radv-xclipse530-perf-vrs.zip` | Higher frame rates in GPU-heavy games |

## 🛠️ Installation
1. Download a zip from [Releases](https://github.com/rt7q2/Osman-xclipse530/releases). **Do not extract it.**
2. Open the GPU driver settings in your emulator (Winlator, Eden, etc.).
3. Remove older RADV Xclipse entries.
4. Import the zip and select it.
5. Clear the game's shader cache.
6. In Winlator, turn off **BCn emulation**.

## ⚙️ Runtime switches
Set with `adb shell setprop <name> <value>`, then restart the app.

| Property | Effect |
|---|---|
| `debug.radv_xclipse_vrs` | `2x2`, `2x1` or `off` |
| `debug.radv_xclipse_log` | `1` enables driver logging |
| `debug.radv_xclipse_perf` | `1` logs whether CPU or GPU limits frame time |
| `debug.radv_xclipse_dcc` | `0` helps with corrupted textures |
| `debug.radv_xclipse_mesh` | `0` hides `VK_EXT_mesh_shader` |
| `debug.radv_debug` | `hang` records a GPU hang report |

## ⚠️ Known limitations
- No hardware ray tracing on the Xclipse 530.
- Mesh and task shaders have had limited upstream testing.
- GPU hangs can occur. Reboot the phone before trying again.

## 🎮 Compatibility

Tested on **Galaxy A55 (SM-A556E)**

| Game | FPS | Status | Build | Resolution |
|---|:---:|:---:|:---:|:---:|
| The Witcher 3 | 20–30 | 🟡 Playable | — | — |

<details>
<summary><b>Status legend</b></summary>

| Status | Meaning |
|---|---|
| 🟢 Great | Smooth, no notable issues |
| 🟡 Playable | Playable with lower frame rates or minor issues |
| 🟠 Poor | Runs, but with serious problems |
| 🔴 Broken | Crashes or does not start |

</details>

<details>
<summary><b>➕ Submit your result</b></summary>

Open an [issue](https://github.com/rt7q2/Osman-xclipse530/issues/new) with:

- Game and graphics API (DX11 / DX12 / Vulkan)
- Emulator and version
- Build used (`perf` / `perf-vrs`)
- Resolution and graphics settings
- Average FPS and any problems

</details>

> Informal results, not compared against the upstream driver.

## 🐞 Bug reports
Report problems with this build **in this repository**, not upstream.
Include the game, emulator, file used and a log.

## 🙏 Credits
- [JimVulkan](https://github.com/JimVulkan): radv-xclipse
- [Mesa](https://mesa3d.org) developers: RADV, ACO and NIR
- Build changes prepared with me 😄

## 📄 License
Upstream Xclipse changes are MIT licensed, Copyright 2026 JimVulkan.
Mesa files keep their own licenses. Changes in this repository are MIT licensed.
Full notices are in `NOTICE.txt` inside each zip.
