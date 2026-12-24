#include "mgfx1_profile.h"

#include <stddef.h>
#include <string.h>

/*
 * Exact A55 observations:
 *   DRM name amdgpu, DRM 3.42
 *   device 0x73a0, family 147, chip_rev 0x01300100
 *   GFX and COMPUTE IP 10.0
 *
 * Samsung's matching SGPU kernel identifies this as CHIP_VANGOGH_LITE /
 * MGFX1_MID EVT0. The kernel scheduler reserves compute queue 0 for the ACE
 * tunnel and queue 3 for TMZ, leaving two ordinary compute queues. Stock
 * Vulkan reports four graphics queues and two compute-only queues.
 *
 * No shader ISA mapping is made here. In particular, this profile must not
 * be interpreted as permission to compile for gfx1030/gfx10.3.
 */
enum lileos_profile_result
lileos_mgfx1_identify(const struct lileos_drm_identity *id,
                      struct lileos_mgfx1_profile *out)
{
   static const struct lileos_mgfx1_profile mgfx1_mid_evt0 = {
      .marketing_name = "Samsung Xclipse 530",
      .kernel_asic_name = "VANGOGH_LITE",
      .reference_codename = "TITAN",
      .reference_shader_core_gfx_major = 11,
      .reference_shader_core_gfx_minor = 0,
      .reference_register_interface_gfx_major = 10,
      .reference_register_interface_gfx_minor = 3,
      .kernel_register_header_gfx_major = 10,
      .kernel_register_header_gfx_minor = 4,
      .kernel_register_header_gfx_revision = 0,
      .reference_architecture_hypothesis_verified = false,
      .shader_engines = 1,
      .shader_arrays_per_engine = 1,
      .compute_units_per_array = 2,
      .kernel_reported_wavefront_size = 32,
      .stock_vulkan_reported_wavefront_size = 64,
      .stock_vulkan_subgroup_size_min = 32,
      .stock_vulkan_subgroup_size_max = 64,
      .stock_vulkan_graphics_queues = 4,
      .stock_vulkan_compute_queues = 2,
      .kernel_compute_ring_count = 3,
      .reserved_ace_queue = 0,
      .reserved_tmz_queue = 3,
      .ordinary_compute_scheduler_count = 2,
      .shader_isa_known = false,
   };

   if (!id || !out || !id->driver_name)
      return LILEOS_PROFILE_UNSUPPORTED;

   if (strcmp(id->driver_name, "amdgpu") != 0 ||
       id->drm_major != 3 || id->drm_minor < 42 ||
       id->device_id != 0x73a0 ||
       id->family_id != 147 ||
       id->chip_rev != 0x01300100 ||
       id->gfx_ip_major != 10 || id->gfx_ip_minor != 0 ||
       id->compute_ip_major != 10 || id->compute_ip_minor != 0)
      return LILEOS_PROFILE_UNSUPPORTED;

   *out = mgfx1_mid_evt0;
   return LILEOS_PROFILE_MGFX1_MID_EVT0;
}
