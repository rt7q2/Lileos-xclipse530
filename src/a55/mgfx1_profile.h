#ifndef LILEOS_MGFX1_PROFILE_H
#define LILEOS_MGFX1_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Independent, fail-closed identity profile for the observed SM-A556E
 * Xclipse 530 (MGFX1_MID EVT0) tuple.
 *
 * Identity is deliberately separate from compiler ISA selection. This
 * profile does NOT authorize an ACO target, register programming, or RADV
 * feature exposure.
 */

enum lileos_gpu_model {
   LILEOS_GPU_UNKNOWN = 0,
   LILEOS_GPU_XCLIPSE_530_MGFX1_MID_EVT0,
};

struct lileos_amdgpu_identity {
   uint32_t device_id;
   uint32_t family_id;
   uint32_t chip_rev;
};

struct lileos_gpu_profile {
   enum lileos_gpu_model model;
   const char *marketing_name;
   const char *codename;
   const char *variant;
   bool compiler_target_verified;
   bool register_map_verified;
   bool radv_support_enabled;
};

const struct lileos_gpu_profile *
lileos_mgfx1_identify(const struct lileos_amdgpu_identity *identity);

#endif
