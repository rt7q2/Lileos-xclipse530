# Independent MGFX1 identity and compiler-reference profile

## Existing implementation

The profile is implemented in `src/mgfx1_profile.h` and `src/mgfx1_profile.c`. It accepts the complete observed SM-A556E tuple:

- DRM driver: `amdgpu`, DRM `3.42` or newer within major version 3
- device ID: `0x73a0`
- family ID: `147`
- chip revision: `0x01300100`
- GFX IP: `10.0`
- COMPUTE IP: `10.0`

It also records the observed topology, both conflicting wavefront observations (kernel 32 and stock Vulkan 64), subgroup range 32–64, and queue observations. It does not collapse conflicting observations into one invented setting.

## New reference-derived fields

The profile now records the independent RADV Xclipse implementation's published TITAN compiler model as a **reference hypothesis**:

- reference codename: `TITAN`
- shader-core candidate: GFX11.0
- register-interface candidate: GFX10.3
- verified on this SM-A556E: **false**

These values are provenance metadata only. They are deliberately separate from the active hardware profile and do not select ACO, wave mode, descriptors, register emission, or Vulkan features. The active `shader_isa_known` field remains false.

## Regression tests

`tests/test_mgfx1_profile.c` validates the exact identity and all profile observations. It checks rejection for mismatched chip revision, family, GFX IP, DRM minor, DRM driver name, COMPUTE IP, null arguments, and wrong DRM major. Rejection must leave the caller's output structure unchanged, including the new reference-hypothesis fields.

The existing `validate-a55-cs-probe` workflow compiles and runs this test for Linux and compiles it for Android ARM64.

## Boundary

This is still a discovery/profile component, not an RADV ICD. The next actual driver integration gate is to connect this profile to pinned official Mesa discovery, resolve the non-PCI bus-info requirement, and independently validate the compiler/register model. No third-party Xclipse source or binary is imported.
