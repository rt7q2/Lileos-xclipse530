#ifndef LILEOS_MGFX1_PROFILE_H
#define LILEOS_MGFX1_PROFILE_H
#include <stdbool.h>
#include <stdint.h>
/* Exact identity only; this does not select an ISA or enable RADV. */
enum lileos_gpu_model { LILEOS_GPU_UNKNOWN = 0, LILEOS_GPU_XCLIPSE_530_MGFX1_MID_EVT0 };
struct lileos_amdgpu_identity { uint32_t device_id, family_id, chip_rev; };
struct lileos_gpu_profile {
   enum lileos_gpu_model model;
   const char *marketing_name, *codename, *variant;
   bool compiler_target_verified, register_map_verified, radv_support_enabled;
};
const struct lileos_gpu_profile *lileos_mgfx1_identify(const struct lileos_amdgpu_identity *identity);
#endif
