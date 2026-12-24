<div align="center">

# Lileos-xclipse530

**Unofficial RADV Vulkan driver for Samsung Xclipse 530**

![Release](https://img.shields.io/github/v/release/rt7q2/Osman-xclipse530?include_prereleases)
![Downloads](https://img.shields.io/github/downloads/rt7q2/Osman-xclipse530/total)
![GPU](https://img.shields.io/badge/GPU-Xclipse_530-red)
![Platform](https://img.shields.io/badge/Android-14+-green)

[**⬇️ Download**](https://github.com/rt7q2/Osman-xclipse530/releases) ·
[**📝 Changelog**](CHANGELOG.md) ·
[**🎮 Compatibility**](COMPATIBILITY.md) ·
[**🐞 Report a bug**](https://github.com/rt7q2/Osman-xclipse530/issues)

</div>

---

> [!NOTE]
> Derived from [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse),
> a port of [Mesa](https://mesa3d.org) RADV to Samsung Xclipse GPUs.
> Not affiliated with or endorsed by the upstream authors, Samsung or AMD.

## 📱 Target device
Samsung Galaxy A55 (SM-A556E), Exynos 1480, Xclipse 530.

## 🛠️ Installation
1. Download a zip from [Releases](https://github.com/rt7q2/Osman-xclipse530/releases). **Do not extract it.**
2. Open the GPU driver settings in your emulator.
3. Remove older versions, then import the zip and select it.
4. Clear the shader cache.
5. In Winlator, turn off **BCn emulation**.

Files ending in `-vrs` trade some sharpness for less GPU work.

## ⚠️ Status
Experimental. GPU hangs can occur; reboot the phone before trying again.

## 🙏 Credits
- [JimVulkan](https://github.com/JimVulkan): radv-xclipse
- [Mesa](https://mesa3d.org) developers: RADV, ACO and NIR
- Build changes prepared with me 😄

## 📄 License
Upstream Xclipse changes are MIT licensed, Copyright 2026 JimVulkan.
Mesa files keep their own licenses. Changes in this repository are MIT licensed.
Full notices are in `NOTICE.txt` inside each zip.
