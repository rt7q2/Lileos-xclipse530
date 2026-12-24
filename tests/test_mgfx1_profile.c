#include "../src/mgfx1_profile.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static struct lileos_drm_identity a55_identity(void)
{
   return (struct lileos_drm_identity) {
      .driver_name = "amdgpu",
      .drm_major = 3,
      .drm_minor = 42,
      .device_id = 0x73a0,
      .family_id = 147,
      .chip_rev = 0x01300100,
      .gfx_ip_major = 10,
      .gfx_ip_minor = 0,
      .compute_ip_major = 10,
      .compute_ip_minor = 0,
   };
}

int main(void)
{
   struct lileos_drm_identity id = a55_identity();
   struct lileos_mgfx1_profile profile = {0};

   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_MGFX1_MID_EVT0);
   assert(strcmp(profile.marketing_name, "Samsung Xclipse 530") == 0);
   assert(strcmp(profile.kernel_asic_name, "VANGOGH_LITE") == 0);
   assert(profile.shader_engines == 1);
   assert(profile.shader_arrays_per_engine == 1);
   assert(profile.compute_units_per_array == 2);
   assert(profile.wavefront_size == 64);
   assert(profile.stock_vulkan_graphics_queues == 4);
   assert(profile.stock_vulkan_compute_queues == 2);
   assert(profile.kernel_compute_ring_count == 3);
   assert(profile.reserved_ace_queue == 0);
   assert(profile.reserved_tmz_queue == 3);
   assert(profile.ordinary_compute_scheduler_count == 2);
   assert(!profile.shader_isa_known);

   id.chip_rev++;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   id = a55_identity();
   id.family_id = 141;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   id = a55_identity();
   id.gfx_ip_minor = 3;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   id = a55_identity();
   id.drm_minor = 41;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   id = a55_identity();
   id.driver_name = "sgpu";
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   id = a55_identity();
   id.compute_ip_minor = 1;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   id = a55_identity();
   id.gfx_ip_major = 9;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);

   assert(lileos_mgfx1_identify(NULL, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   id = a55_identity();
   assert(lileos_mgfx1_identify(&id, NULL) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_MGFX1_MID_EVT0);

   puts("MGFX1_PROFILE_TEST=PASS");
   puts("SHADER_ISA=UNKNOWN");
   return 0;
}
