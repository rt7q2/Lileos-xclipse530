#include "mgfx1_profile.h"

/* Exact tuple observed through AMDGPU_INFO_DEV_INFO on SM-A556E. */
#define LILEOS_MGFX1_MID_EVT0_DEVICE_ID 0x73a0u
#define LILEOS_MGFX1_MID_EVT0_FAMILY_ID 147u
#define LILEOS_MGFX1_MID_EVT0_CHIP_REV  0x01300100u

static const struct lileos_gpu_profile mgfx1_mid_evt0 = {
   .model = LILEOS_GPU_XCLIPSE_530_MGFX1_MID_EVT0,
   .marketing_name = "Samsung Xclipse 530",
   .codename = "TITAN",
   .variant = "MGFX1_MID_EVT0",
   /* Identity evidence does not establish compiler or register safety. */
   .compiler_target_verified = false,
   .register_map_verified = false,
   .radv_support_enabled = false,
};

const struct lileos_gpu_profile *
lileos_mgfx1_identify(const struct lileos_amdgpu_identity *identity)
{
   if (!identity)
      return 0;

   if (identity->device_id != LILEOS_MGFX1_MID_EVT0_DEVICE_ID ||
       identity->family_id != LILEOS_MGFX1_MID_EVT0_FAMILY_ID ||
       identity->chip_rev != LILEOS_MGFX1_MID_EVT0_CHIP_REV)
      return 0;

   return &mgfx1_mid_evt0;
}
