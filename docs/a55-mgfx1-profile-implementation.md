# Independent MGFX1 identity profile

## Implemented

The first independent source component is `src/a55/mgfx1_profile.c`. It recognizes only the exact tuple observed on the SM-A556E through `AMDGPU_INFO_DEV_INFO`:

- device ID: `0x73a0`
- family ID: `147`
- chip revision: `0x01300100`
- identified variant: `MGFX1_MID_EVT0` / Xclipse 530 / TITAN

All three fields must match. Null input, a different device ID, family, or chip revision returns no profile.

## Deliberately not enabled

The profile explicitly reports:
- compiler target verified: false
- register map verified: false
- RADV support enabled: false

This prevents a successful identity match from silently enabling shader compilation or hardware access. In particular, this component does not resolve the differing wavefront observations or prove the GFX11 shader-core / GFX10.3 register-interface model described by the external reference implementation.

## Tests

`tests/test_mgfx1_profile.c` checks the exact tuple and fail-closed behavior for null input and each individual tuple mismatch. The `test-mgfx1-profile` workflow compiles with C11, pedantic diagnostics, and warnings-as-errors, then runs those tests.

## Boundary

This is a real reusable device-identification component, not an RADV ICD and not proof of GPU execution. It is the first safe layer to connect to Mesa discovery after the pinned source's initialization gates have been implemented and reviewed.
