<div align="center">Lileos-xclipse530

Unofficial RADV Vulkan Driver for Samsung Xclipse 530

"Release" (https://img.shields.io/github/v/release/rt7q2/Lileos-xclipse530?include_prereleases)
"Downloads" (https://img.shields.io/github/downloads/rt7q2/Lileos-xclipse530/total)
"GPU" (https://img.shields.io/badge/GPU-Xclipse_530-red)
"Platform" (https://img.shields.io/badge/Android-14+-green)

"⬇️ Download" (https://github.com/rt7q2/Lileos-xclipse530/releases) ·
"📝 Changelog" (CHANGELOG.md) ·
"🎮 Compatibility" (COMPATIBILITY.md) ·
"🐞 Report a Bug" (https://github.com/rt7q2/Lileos-xclipse530/issues)

</div>---

«[!NOTE]
Lileos is an unofficial project derived from "JimVulkan/radv-xclipse" (https://github.com/JimVulkan/radv-xclipse), a port of Mesa RADV to Samsung Xclipse GPUs.

This project is not affiliated with or endorsed by Samsung, AMD, Mesa developers, or upstream contributors.»

📱 Target Device

Component| Specification
Device| Samsung Galaxy A55 (SM-A556E)
SoC| Exynos 1480
GPU| Samsung Xclipse 530
Android| 14+

🛠️ Installation

1. Download the desired driver ZIP from "Releases" (https://github.com/rt7q2/Lileos-xclipse530/releases).
2. Do not extract the ZIP file.
3. Open your emulator's GPU driver settings.
4. Remove any previously installed driver version.
5. Import the downloaded ZIP and select it.
6. Clear the shader cache before launching games.

Winlator users: Disable BCn emulation.

Driver Variants

- PERF: Full-resolution rendering.
- PERF-VRS: Uses 2×2 Variable Rate Shading, trading some image sharpness for reduced GPU shading workload.

⚠️ Project Status

Experimental — Use at your own risk.

- GPU hangs may occur.
- Device stability is not guaranteed.
- A device reboot may be necessary after a GPU hang.

🙏 Credits

- "JimVulkan" (https://github.com/JimVulkan/radv-xclipse) — RADV Xclipse port and upstream Xclipse modifications.
- "Mesa" (https://mesa3d.org) developers — RADV, ACO, and NIR.
- Lileos — Project-specific build configuration and modifications.

📄 License

- Upstream Xclipse modifications: MIT License, Copyright 2026 JimVulkan.
- Mesa components retain their respective licenses and copyright notices.
- Original modifications in this repository: MIT License.

See "NOTICE.txt" included in each release ZIP for full license notices.
