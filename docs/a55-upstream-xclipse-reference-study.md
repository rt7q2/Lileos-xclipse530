# Study of the independent RADV Xclipse implementation

Reference inspected: https://github.com/JimVulkan/radv-xclipse
Reference revision: 1fb017bd6fd0509b82f08463b89b53d05409b35f
Purpose: extract engineering lessons for Lileos without copying its implementation or binaries.

## High-value findings

1. The reference explicitly lists Xclipse 530 / TITAN / Galaxy A55 as supported. This is not merely a generic Xclipse claim.
2. It models TITAN as a distinct ASIC (CHIP_TITAN) and Xclipse model (AC_XCLIPSE_530), rather than aliasing the A55 to retail Van Gogh or Navi.
3. Its compiler model separates the hardware shader-core ISA from the register-interface gfx level. The source comments state that TITAN has a GFX11 shader core while retaining a GFX10.3 register interface; ACO compilation and descriptor encoding therefore use a distinct desc_gfx_level / shader-core concept. This is materially better than inferring ISA from kernel IP version or Vulkan subgroup size.
4. TITAN has a dedicated register remapping model (ac_titan_regmap.h / ac_titan_kmap.h). The reference says the register layout differs per block and cannot be expressed by a single gfx_level. It validates the mapping for out-of-range entries and collisions, and supports a diagnostic split-run check.
5. A55 context initialization is special: the reference says the SGPU kernel skips the RLC clear-state buffer for MGFX, making PKT3_CLEAR_STATE a no-op. It provides a context-init table generated from a PAL init-IB capture on an A55, observed at runtime. This is a major missing item in a generic RADV bootstrap.
6. Device identification is model-aware. The reference explains that PCI device ID 0x73A0 is shared across Xclipse devices; it uses SoC model information with chip revision as corroboration, rather than relying on PCI ID alone.
7. The implementation contains many hardware-specific fixes beyond discovery: shader prologues, scratch-base handling, NGG geometry/streamout, cache/barrier behavior, descriptor encoding, format emulation, memory mapping, and queue behavior. A successful device init alone is far from feature completeness.

## Critical compatibility warning for Lileos

The inspected reference revision is based on Mesa 27.0.0-devel. Its amd_family.h declares a minimum AMDGPU DRM version 3.59. Lileos currently pins Mesa commit a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8 and the A55 handset reports DRM 3.42.0.

Therefore this reference is an engineering map, not a drop-in patch or binary for the current Lileos baseline. Before porting any subsystem, compare the exact Mesa source ancestry and DRM UAPI requirements. The 3.59 requirement is a likely compatibility blocker against the currently observed 3.42 kernel unless the relevant code is carefully backported or the kernel interface is extended.

## Revised Lileos work order

1. Rebase or selectively port against a Mesa revision compatible with the device DRM ABI; first resolve the 3.59 versus 3.42 mismatch.
2. Implement exact Xclipse/TITAN identity as a separate model, using SoC model plus chip revision; do not alias to retail ASICs.
3. Port and independently validate the dual compiler model: GFX10.3 register interface versus GFX11 shader-core ISA / descriptor encoding. Keep feature exposure conservative until tests pass.
4. Port the TITAN per-block register mapping as a separately validated subsystem. Add exhaustive range, collision, and split-run tests before enabling it.
5. Reproduce the A55 context-init requirement from an auditable hardware capture; do not copy a generated table blindly without validating capture provenance and device revision.
6. Only then proceed to memory, winsys, queue, synchronization, barriers, descriptors, formats, and graphics feature validation.
7. Use the reference's per-feature test evidence and known failure notes as a checklist, while retaining Lileos' own independent source history and tests.

## Evidence boundary

This study is based on source comments and code structure in the referenced public repository. It establishes what that implementation claims and how it structures its port; it does not independently prove every hardware claim or establish that its current binary is compatible with the A55's installed DRM 3.42 kernel. No code or binary was copied into Lileos.