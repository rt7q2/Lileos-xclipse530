# A55 RADV bring-up patches

This directory is reserved for patches applied to the pinned official Mesa source:
`a65089dfcee7f9d36fe1f0a72aacd8bfa4562bb8`.

The Android ARM64 pipeline builds the upstream RADV target as a reproducible baseline. It is deliberately not an A55-support claim.

The current A55 hardware identity is MGFX1_MID EVT0 (DRM family 147, GFX/COMPUTE IP 10.0). The pinned Mesa source has no MGFX1 family mapping and no GFX 10.0 compiler target. No family alias, IP-version rewrite, ACO target, register model, or shader ISA is introduced here.

Patch acceptance rules:
- Every patch must apply cleanly to the pinned Mesa SHA and compile in the Android ARM64 job.
- Discovery changes must use the exact MGFX1 tuple, not device ID alone.
- Non-PCI Android platform devices must not be dereferenced as PCI bus-info records.
- The reported zero-VRAM / nonzero-GTT memory layout must not be converted into fabricated VRAM.
- Queue policy must retain four graphics schedulers and two ordinary compute schedulers; the ACE tunnel and TMZ queue are reserved.
- Shader compilation and Vulkan feature exposure stay disabled for MGFX1 until ISA and hardware behavior are established from primary sources and runtime tests.

A successful baseline build proves only that upstream RADV can be cross-compiled for Android ARM64. It does not prove that the A55 can initialize or execute shaders.
