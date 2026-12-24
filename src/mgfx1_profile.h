#ifndef LILEOS_MGFX1_PROFILE_H
#define LILEOS_MGFX1_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

/*
 * LILEOS hardware profile for the exact SM-A556E MGFX1_MID EVT0 tuple.
 *
 * This is discovery data only. It deliberately does not select an ACO/ISA
 * target or advertise Vulkan features. Those remain unsupported until
 * instruction-level and runtime validation exists.
 */
struct lileos_drm_identity {
   const char *driver_name;
   uint32_t drm_major;
   uint32_t drm_minor;
   uint32_t device_id;
   uint32_t family_id;
   uint32_t chip_rev;
   uint32_t gfx_ip_major;
   uint32_t gfx_ip_minor;
   uint32_t compute_ip_major;
   uint32_t compute_ip_minor;
};

struct lileos_mgfx1_profile {
   const char *marketing_name;
   const char *kernel_asic_name;
   const char *reference_codename;
   /*
    * Candidate model reported by the independent RADV Xclipse reference.
    * These fields are provenance only and must never drive ACO selection
    * until verified against this device's ISA and register behavior.
    */
   uint32_t reference_shader_core_gfx_major;
   uint32_t reference_shader_core_gfx_minor;
   uint32_t reference_register_interface_gfx_major;
   uint32_t reference_register_interface_gfx_minor;
   /* Samsung SGPU source includes gc_10_4_0 register headers. This is the
    * kernel register-definition revision, not a shader ISA or ACO target.
    */
   uint32_t kernel_register_header_gfx_major;
   uint32_t kernel_register_header_gfx_minor;
   uint32_t kernel_register_header_gfx_revision;
   bool reference_architecture_hypothesis_verified;
   uint32_t shader_engines;
   uint32_t shader_arrays_per_engine;
   uint32_t compute_units_per_array;
   /* Separate raw observations; neither selects an ACO wave mode. */
   uint32_t kernel_reported_wavefront_size;
   uint32_t stock_vulkan_reported_wavefront_size;
   uint32_t stock_vulkan_subgroup_size_min;
   uint32_t stock_vulkan_subgroup_size_max;
   uint32_t stock_vulkan_graphics_queues;
   uint32_t stock_vulkan_compute_queues;
   uint32_t kernel_compute_ring_count;
   uint32_t reserved_ace_queue;
   uint32_t reserved_tmz_queue;
   uint32_t ordinary_compute_scheduler_count;
   bool shader_isa_known;
};

enum lileos_profile_result {
   LILEOS_PROFILE_UNSUPPORTED = 0,
   LILEOS_PROFILE_MGFX1_MID_EVT0 = 1,
};

enum lileos_profile_result
lileos_mgfx1_identify(const struct lileos_drm_identity *identity,
                      struct lileos_mgfx1_profile *out);

#endif
