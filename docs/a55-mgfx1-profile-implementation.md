# Independent MGFX1 identity profile

## Existing implementation

The independent profile is implemented in:

- `src/mgfx1_profile.h`
- `src/mgfx1_profile.c`
- `tests/test_mgfx1_profile.c`

It accepts the complete observed SM-A556E tuple, not one identifier in isolation:

- DRM driver name: `amdgpu`
- DRM version: `3.42` or newer within the accepted major version `3`
- device ID: `0x73a0`
- family ID: `147`
- chip revision: `0x01300100`
- GFX IP: `10.0`
- COMPUTE IP: `10.0`

The profile records the observed one-SE / one-SA / two-CU topology, both conflicting wavefront observations (kernel 32 and stock Vulkan 64), the stock Vulkan subgroup range 32–64, and the queue observations. It does not collapse conflicting observations into one invented hardware setting.

## What the JimVulkan reference changes in our investigation

The inspected RADV Xclipse source identifies its Xclipse 530/TITAN model with a GFX11 shader-core model while retaining a GFX10.3 register interface. This is an important implementation hypothesis to investigate in official Mesa/ACO, not yet a locally verified fact for our exact SM-A556E kernel/firmware combination.

The profile therefore continues to set `shader_isa_known = false`. It does not select ACO wave mode, compiler target, descriptor encoding, register map, or expose Vulkan features.

## Regression coverage

The existing test validates the exact identity and profile fields, then checks rejection for mismatched chip revision, family, GFX IP, DRM minor, DRM driver name, COMPUTE IP, null arguments, and wrong DRM major. Rejection must leave the caller's output structure unchanged.

The existing `validate-a55-cs-probe` workflow compiles and runs this test for Linux and compiles it for Android ARM64.

## Boundary

This module is a real device-discovery/profile component, not an RADV ICD. The next implementation gate is to connect this profile to the pinned official Mesa discovery path while separately resolving the non-PCI bus-info gate and compiler/register-model evidence. No third-party Xclipse code or binary is imported.
