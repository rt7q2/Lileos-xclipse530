# Independent MGFX1 identity profile

## Implemented

`src/a55/mgfx1_profile.c` recognizes only the exact tuple observed on the SM-A556E through `AMDGPU_INFO_DEV_INFO`:

- device ID: `0x73a0`
- family ID: `147`
- chip revision: `0x01300100`
- variant: `MGFX1_MID_EVT0` / Xclipse 530 / TITAN

All three fields must match. Null input or any mismatch returns no profile.

## Deliberately disabled

The profile explicitly reports compiler target verified=false, register map verified=false, and RADV support enabled=false. Identity matching cannot silently enable shader compilation or hardware access. This does not resolve the conflicting wavefront observations or independently prove the GFX11 shader-core / GFX10.3 register-interface model described by the external reference implementation.

## Tests

`tests/test_mgfx1_profile.c` tests the exact tuple and fail-closed behavior for null input and each individual tuple mismatch. The `test-mgfx1-profile` workflow compiles with C11, pedantic diagnostics, and warnings-as-errors, then runs those tests.

## Boundary

This is a reusable device-identification component, not an RADV ICD and not proof of GPU execution. It is the first safe layer to connect to Mesa discovery after the pinned source's initialization gates have been implemented and reviewed.
