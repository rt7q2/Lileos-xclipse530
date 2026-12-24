# First controlled A55 userspace command submission

## Purpose

`tools/a55_cs_probe.c` is the first real userspace `DRM_IOCTL_AMDGPU_CS` probe in this project. It performs one GFX submission and one COMPUTE submission, each containing one 32-byte indirect buffer. Each IB performs a bounded four-word write into a user-owned 4 KiB GTT buffer and is followed by a 10-second fence wait.

It does **not** run a shader, draw, dispatch, write a register, alter driver settings, or install an ICD. It does not claim Vulkan support.

## Why this packet is grounded

The matching SM-A556E kernel source is `unthenamed/A556EXXUIEZJ1`, commit `f4f399eaa166483ff58258ae409fefe6ab222e05`.

In SGPU-local `gfx_v10_0_ring_test_ib()`, Samsung's kernel builds an IB with:
- `PACKET3_WRITE_DATA`;
- `WRITE_DATA_DST_SEL(5) | WR_CONFIRM`;
- a 64-bit GPU virtual address;
- a test value written to the kernel's own writeback BO.

That same `test_ib` callback is installed for both the GFX and COMPUTE ring functions. The probe uses the same packet opcode, memory destination selector, and write-confirm bit, but directs four known words to an offset inside its own GTT BO. The four-word form is a single variable-length WRITE_DATA packet and makes the IB exactly 32 bytes, matching the device's reported IB size alignment.

The packet is not a guessed register write. The target address is within the only BO in the submitted residency list and is mapped readable, writable, and executable in the current process VM.

## Submission details

1. Create one 4 KiB GTT BO with CPU write-combined mapping.
2. Obtain its mmap offset and map it into the process.
3. Create one normal-priority DRM context.
4. Map the BO at the already lifecycle-tested VA `0x08010000`, with READ/WRITE/EXEC flags.
5. Create one BO residency list containing that BO.
6. Submit one GFX IB using IP type GFX, instance 0, context entity ring 0; wait for its completion fence and verify four output words.
7. Submit one COMPUTE IB using IP type COMPUTE, instance 0, context entity ring 0; wait and verify a different four-word pattern.
8. Unmap the VA, destroy the BO list/context, close the GEM handle, and close the DRM fd.

**Ring-index note:** the userspace `ring=0` field selects a context entity slot. In the matching SGPU context code, normal-priority entities receive the priority's scheduler array; the DRM scheduler chooses an actual physical ring. This probe does not assume that entity ring 0 is physical queue 0. The normal compute scheduler pool uses the non-reserved compute queues described in [the queue audit](a55-command-submission-audit.md).

## Timeout behavior

If a CS ioctl succeeds but its wait fails or times out, the probe does not unmap the GPU VA or destroy the BO/context while the job may still be in flight. It unmaps the CPU mapping, closes the DRM fd, and delegates remaining teardown to the kernel's file-release path. No retry loop is performed.

## Interpretation

- `GFX_CS_SUBMIT=PASS` plus `GFX_WAIT=PASS` proves the kernel accepted a GFX userspace CS and its completion fence signaled.
- `GFX_WRITEBACK=PASS` proves the GPU executed the WRITE_DATA packet and wrote the expected values to the mapped GTT BO.
- The equivalent COMPUTE lines prove the same for the normal userspace compute scheduler path.
- Only when both paths and both writebacks pass does the probe print `GPU_SUBMISSION=PASS GFX=PASS COMPUTE=PASS`.

Even a full pass does **not** prove shader ISA compatibility, ACO code generation, descriptor handling, graphics pipeline state, texture sampling, rendering, or RADV/Vulkan enumeration. It only closes the first userspace submission/fence/writeback milestone.

## Build

CI compiles the source for Linux host and Android arm64. On the phone, the one-shot command is:

```sh
curl -fsSL "https://raw.githubusercontent.com/rt7q2/Lileos-xclipse530/mesa-independent-bootstrap/tools/a55_cs_probe.c" -o "$HOME/a55_cs_probe.c" &&
clang -std=c11 -O2 -Wall -Wextra -Werror "$HOME/a55_cs_probe.c" -o "$HOME/a55-cs-probe" &&
su -c "$HOME/a55-cs-probe /dev/dri/renderD128"
```

Do not run this probe on another GPU or a different driver. It is specific to the A55 SGPU UAPI path and the source-audited packet semantics above.

## Kernel timeout cross-check

The matching SGPU source's `amdgpu_gem_timeout()` treats the WAIT_CS timeout as an absolute monotonic nanosecond deadline and subtracts `ktime_get()`. Its `sgpu_no_timeout` module parameter is initialized to 0 and exposed read-only, so the probe's 10-second absolute deadline is honored by the source default. The probe uses `CLOCK_MONOTONIC`, matching the kernel clock basis.

## Exact-target safety gate

Before allocating a BO, the probe queries `AMDGPU_INFO_DEV_INFO` and both GFX/COMPUTE IP info records. It aborts without submitting if the device does not match family 147, device ID `0x73a0`, chip revision `0x01300100`, external revision 10, one GFX and one COMPUTE IP instance, IP version 10.0, 32-byte IB alignments, and the audited masks GFX `0x0f` / COMPUTE `0x07`. This makes the binary self-reject on another GPU or a changed kernel queue profile.

## SM-A556E on-device result (user-provided)

The user ran the identity-gated probe on the target handset. Device 0x73a0, chip revision 0x01300100, external revision 10, family 147; GFX 10.0 mask 0x0f and COMPUTE 10.0 mask 0x07, both 32/32 alignment. Both preflights passed.

GTT allocation, mmap, context creation, GPU VA mapping and BO list creation passed. GFX and COMPUTE each accepted one CS, completed the fence wait and returned all four expected writeback words. All reported cleanup steps passed. Final result: `GPU_SUBMISSION=PASS GFX=PASS COMPUTE=PASS`.

This is evidence of userspace command submission and GPU memory writeback on both paths, not shader execution or Vulkan compatibility. `SHADER_EXECUTION=NOT_TESTED`. Next milestone: establish the MGFX shader target and validate a minimal shader before enabling RADV.
