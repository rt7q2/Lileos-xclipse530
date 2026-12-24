#include <assert.h>
#include <stdio.h>
#include "../src/a55/mgfx1_profile.h"
int main(void)
{
   const struct lileos_amdgpu_identity exact = {0x73a0, 147, 0x01300100};
   const struct lileos_amdgpu_identity bad_device = {0x73a1, 147, 0x01300100};
   const struct lileos_amdgpu_identity bad_family = {0x73a0, 144, 0x01300100};
   const struct lileos_amdgpu_identity bad_revision = {0x73a0, 147, 0x01300200};
   const struct lileos_gpu_profile *p = lileos_mgfx1_identify(&exact);
   assert(p && p->model == LILEOS_GPU_XCLIPSE_530_MGFX1_MID_EVT0);
   assert(!p->compiler_target_verified && !p->register_map_verified && !p->radv_support_enabled);
   assert(!lileos_mgfx1_identify(0));
   assert(!lileos_mgfx1_identify(&bad_device));
   assert(!lileos_mgfx1_identify(&bad_family));
   assert(!lileos_mgfx1_identify(&bad_revision));
   puts("MGFX1_EXACT_TUPLE=PASS");
   puts("MGFX1_NULL_AND_MISMATCH_REJECTION=PASS");
   puts("ACO_TARGET=UNSELECTED");
   puts("RADV_SUPPORT=DISABLED");
   return 0;
}
