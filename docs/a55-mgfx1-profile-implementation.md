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


## Samsung kernel register-definition evidence

The exact A556E SGPU kernel source used for this hardware audit includes the
`gc_10_4_0_offset.h`, `gc_10_4_0_sh_mask.h`, and
`gc_10_4_0_default.h` register-definition headers in its GFX 10.0
implementation. The profile now records this as kernel register-header
revision GFX 10.4.0, separately from the external reference's unverified
GFX 10.3 register-interface hypothesis.

These are **not interchangeable claims**: the included header revision does
not prove the full hardware register interface is identical to a retail
GFX10.4 part, and it says nothing conclusive about shader ISA. The disagreement
is retained explicitly; `shader_isa_known` remains false and no ACO target
or wave mode is selected.

Source inspected (read-only, exact A556E kernel commit):
`unthenamed/A556EXXUIEZJ1` / `f4f399eaa166483ff58258ae409fefe6ab222e05` /
`workspace/kernel/drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c`.
