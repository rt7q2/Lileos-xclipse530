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


static void assert_rejection_preserves_output(struct lileos_drm_identity *id)
{
   struct lileos_mgfx1_profile before = {
      .marketing_name = "sentinel-name",
      .kernel_asic_name = "sentinel-asic",
      .shader_engines = 0x11111111,
      .shader_arrays_per_engine = 0x22222222,
      .compute_units_per_array = 0x33333333,
      .kernel_reported_wavefront_size = 0x44444444,
      .stock_vulkan_reported_wavefront_size = 0x45454545,
      .stock_vulkan_subgroup_size_min = 0x46464646,
      .stock_vulkan_subgroup_size_max = 0x47474747,
      .stock_vulkan_graphics_queues = 0x55555555,
      .stock_vulkan_compute_queues = 0x66666666,
      .kernel_compute_ring_count = 0x77777777,
      .reserved_ace_queue = 0x88888888,
      .reserved_tmz_queue = 0x99999999,
      .ordinary_compute_scheduler_count = 0xaaaaaaaa,
      .shader_isa_known = true,
   };
   struct lileos_mgfx1_profile after = before;

   assert(lileos_mgfx1_identify(id, &after) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert(after.marketing_name == before.marketing_name);
   assert(after.kernel_asic_name == before.kernel_asic_name);
   assert(after.reference_codename == before.reference_codename);
   assert(after.reference_shader_core_gfx_major == before.reference_shader_core_gfx_major);
   assert(after.reference_shader_core_gfx_minor == before.reference_shader_core_gfx_minor);
   assert(after.reference_register_interface_gfx_major == before.reference_register_interface_gfx_major);
   assert(after.reference_register_interface_gfx_minor == before.reference_register_interface_gfx_minor);
   assert(after.kernel_register_header_gfx_major == before.kernel_register_header_gfx_major);
   assert(after.kernel_register_header_gfx_minor == before.kernel_register_header_gfx_minor);
   assert(after.kernel_register_header_gfx_revision == before.kernel_register_header_gfx_revision);
   assert(after.reference_architecture_hypothesis_verified ==
          before.reference_architecture_hypothesis_verified);
   assert(after.shader_engines == before.shader_engines);
   assert(after.shader_arrays_per_engine == before.shader_arrays_per_engine);
   assert(after.compute_units_per_array == before.compute_units_per_array);
   assert(after.kernel_reported_wavefront_size == before.kernel_reported_wavefront_size);
   assert(after.stock_vulkan_reported_wavefront_size == before.stock_vulkan_reported_wavefront_size);
   assert(after.stock_vulkan_subgroup_size_min == before.stock_vulkan_subgroup_size_min);
   assert(after.stock_vulkan_subgroup_size_max == before.stock_vulkan_subgroup_size_max);
   assert(after.stock_vulkan_graphics_queues == before.stock_vulkan_graphics_queues);
   assert(after.stock_vulkan_compute_queues == before.stock_vulkan_compute_queues);
   assert(after.kernel_compute_ring_count == before.kernel_compute_ring_count);
   assert(after.reserved_ace_queue == before.reserved_ace_queue);
   assert(after.reserved_tmz_queue == before.reserved_tmz_queue);
   assert(after.ordinary_compute_scheduler_count ==
          before.ordinary_compute_scheduler_count);
   assert(after.shader_isa_known == before.shader_isa_known);
}

int main(void)
{
   struct lileos_drm_identity id = a55_identity();
   struct lileos_mgfx1_profile profile = {0};

   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_MGFX1_MID_EVT0);
   assert(strcmp(profile.marketing_name, "Samsung Xclipse 530") == 0);
   assert(strcmp(profile.kernel_asic_name, "VANGOGH_LITE") == 0);
   assert(strcmp(profile.reference_codename, "TITAN") == 0);
   assert(profile.reference_shader_core_gfx_major == 11);
   assert(profile.reference_shader_core_gfx_minor == 0);
   assert(profile.reference_register_interface_gfx_major == 10);
   assert(profile.reference_register_interface_gfx_minor == 3);
   assert(profile.kernel_register_header_gfx_major == 10);
   assert(profile.kernel_register_header_gfx_minor == 4);
   assert(profile.kernel_register_header_gfx_revision == 0);
   assert(!profile.reference_architecture_hypothesis_verified);
   assert(profile.shader_engines == 1);
   assert(profile.shader_arrays_per_engine == 1);
   assert(profile.compute_units_per_array == 2);
   assert(profile.kernel_reported_wavefront_size == 32);
   assert(profile.stock_vulkan_reported_wavefront_size == 64);
   assert(profile.stock_vulkan_subgroup_size_min == 32);
   assert(profile.stock_vulkan_subgroup_size_max == 64);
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
   assert_rejection_preserves_output(&id);

   id = a55_identity();
   id.family_id = 141;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);

   id = a55_identity();
   id.gfx_ip_minor = 3;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);

   id = a55_identity();
   id.drm_minor = 41;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);

   id = a55_identity();
   id.driver_name = "sgpu";
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);

   id = a55_identity();
   id.compute_ip_minor = 1;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);

   id = a55_identity();
   id.gfx_ip_major = 9;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);

   assert(lileos_mgfx1_identify(NULL, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   id = a55_identity();
   assert(lileos_mgfx1_identify(&id, NULL) ==
          LILEOS_PROFILE_UNSUPPORTED);
   id.driver_name = NULL;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);
   id = a55_identity();
   id.drm_major = 4;
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_UNSUPPORTED);
   assert_rejection_preserves_output(&id);
   id = a55_identity();
   assert(lileos_mgfx1_identify(&id, &profile) ==
          LILEOS_PROFILE_MGFX1_MID_EVT0);

   puts("MGFX1_PROFILE_TEST=PASS");
   puts("SHADER_ISA=UNKNOWN");
   return 0;
}
