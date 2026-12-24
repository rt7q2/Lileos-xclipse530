#include <vulkan/vulkan.h>

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VK_CHECK(call) do { \
   VkResult _r = (call); \
   if (_r != VK_SUCCESS) { \
      fprintf(stderr, "%s failed: VkResult=%d\n", #call, (int)_r); \
      goto cleanup; \
   } \
} while (0)

static void dump_shader_disassembly(VkDevice device, VkPipeline pipeline)
{
   PFN_vkGetShaderInfoAMD get_shader_info =
      (PFN_vkGetShaderInfoAMD)vkGetDeviceProcAddr(device, "vkGetShaderInfoAMD");
   if (!get_shader_info) {
      puts("AMD_SHADER_INFO_PROC=UNAVAILABLE");
      return;
   }

   size_t required = 0;
   VkResult result = get_shader_info(device, pipeline,
      VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_DISASSEMBLY_AMD,
      &required, NULL);
   if (result != VK_SUCCESS || required == 0 || required > 4u * 1024u * 1024u) {
      printf("AMD_SHADER_DISASSEMBLY=UNAVAILABLE result=%d size=%zu\n",
             (int)result, required);
      return;
   }

   char *text = calloc(required + 1, 1);
   if (!text) {
      puts("AMD_SHADER_DISASSEMBLY=ALLOC_FAIL");
      return;
   }
   size_t written = required;
   result = get_shader_info(device, pipeline,
      VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_DISASSEMBLY_AMD,
      &written, text);
   if (result == VK_SUCCESS || result == VK_INCOMPLETE) {
      if (written > required) written = required;
      text[written] = '\0';
      puts("AMD_SHADER_DISASSEMBLY_BEGIN");
      fputs(text, stdout);
      if (written && text[written - 1] != '\n') putchar('\n');
      puts("AMD_SHADER_DISASSEMBLY_END");
   } else {
      printf("AMD_SHADER_DISASSEMBLY=FAIL result=%d\n", (int)result);
   }
   free(text);
}

static void dump_shader_stats_and_binary(VkDevice device, VkPipeline pipeline)
{
   PFN_vkGetShaderInfoAMD get_shader_info =
      (PFN_vkGetShaderInfoAMD)vkGetDeviceProcAddr(device, "vkGetShaderInfoAMD");
   if (!get_shader_info) return;

   VkShaderStatisticsInfoAMD stats;
   memset(&stats, 0, sizeof(stats));
   size_t stats_size = sizeof(stats);
   VkResult sr = get_shader_info(device, pipeline, VK_SHADER_STAGE_COMPUTE_BIT,
      VK_SHADER_INFO_TYPE_STATISTICS_AMD, &stats_size, &stats);
   printf("AMD_SHADER_STATS_RESULT=%d SIZE=%zu\n", (int)sr, stats_size);
   if (sr == VK_SUCCESS) {
      printf("SHADER_VGPR_USED=%u SGPR_USED=%u LDS_BYTES=%zu SCRATCH_BYTES=%zu\n",
         stats.resourceUsage.numUsedVgprs, stats.resourceUsage.numUsedSgprs,
         stats.resourceUsage.ldsUsageSizeInBytes,
         stats.resourceUsage.scratchMemUsageInBytes);
      printf("SHADER_VGPR_PHYSICAL=%u SGPR_PHYSICAL=%u VGPR_AVAILABLE=%u SGPR_AVAILABLE=%u\n",
         stats.numPhysicalVgprs, stats.numPhysicalSgprs,
         stats.numAvailableVgprs, stats.numAvailableSgprs);
      printf("SHADER_WG_SIZE=%u,%u,%u\n",
         stats.computeWorkGroupSize[0], stats.computeWorkGroupSize[1],
         stats.computeWorkGroupSize[2]);
   }

   size_t binary_size = 0;
   VkResult br = get_shader_info(device, pipeline, VK_SHADER_STAGE_COMPUTE_BIT,
      VK_SHADER_INFO_TYPE_BINARY_AMD, &binary_size, NULL);
   printf("AMD_SHADER_BINARY_QUERY=%d SIZE=%zu\n", (int)br, binary_size);
   if ((br == VK_SUCCESS || br == VK_INCOMPLETE) &&
       binary_size > 0 && binary_size <= 16u * 1024u * 1024u) {
      unsigned char *binary = malloc(binary_size);
      if (!binary) return;
      size_t written = binary_size;
      br = get_shader_info(device, pipeline, VK_SHADER_STAGE_COMPUTE_BIT,
         VK_SHADER_INFO_TYPE_BINARY_AMD, &written, binary);
      printf("AMD_SHADER_BINARY_READ=%d WRITTEN=%zu\n", (int)br, written);
      if (br == VK_SUCCESS || br == VK_INCOMPLETE) {
         const char *home = getenv("HOME");
         char path[1024];
         snprintf(path, sizeof(path), "%s/a55_stock_shader.bin",
                  home ? home : ".");
         FILE *out = fopen(path, "wb");
         if (out) {
            size_t saved = fwrite(binary, 1, written, out);
            fclose(out);
            printf("AMD_SHADER_BINARY_SAVED=%s BYTES=%zu\n", path, saved);
         } else {
            puts("AMD_SHADER_BINARY_SAVE=FAILED");
         }
         printf("AMD_SHADER_BINARY_HEAD=");
         size_t n = written < 32 ? written : 32;
         for (size_t i = 0; i < n; ++i) printf("%02x", binary[i]);
         putchar('\n');
      }
      free(binary);
   }
}

static void dump_pipeline_executable_info(VkDevice device, VkPipeline pipeline)
{
   PFN_vkGetPipelineExecutablePropertiesKHR get_props =
      (PFN_vkGetPipelineExecutablePropertiesKHR)vkGetDeviceProcAddr(
         device, "vkGetPipelineExecutablePropertiesKHR");
   PFN_vkGetPipelineExecutableStatisticsKHR get_stats =
      (PFN_vkGetPipelineExecutableStatisticsKHR)vkGetDeviceProcAddr(
         device, "vkGetPipelineExecutableStatisticsKHR");
   PFN_vkGetPipelineExecutableInternalRepresentationsKHR get_ir =
      (PFN_vkGetPipelineExecutableInternalRepresentationsKHR)vkGetDeviceProcAddr(
         device, "vkGetPipelineExecutableInternalRepresentationsKHR");
   if (!get_props) {
      puts("KHR_PIPELINE_EXECUTABLE_PROC=UNAVAILABLE");
      return;
   }
   VkPipelineInfoKHR pi = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = pipeline,
   };
   uint32_t count = 0;
   VkResult r = get_props(device, &pi, &count, NULL);
   printf("KHR_EXECUTABLE_PROPERTIES_QUERY=%d COUNT=%u\n", (int)r, count);
   if (r != VK_SUCCESS || count == 0 || count > 32) return;
   VkPipelineExecutablePropertiesKHR *p = calloc(count, sizeof(*p));
   if (!p) return;
   for (uint32_t i = 0; i < count; ++i)
      p[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR;
   r = get_props(device, &pi, &count, p);
   printf("KHR_EXECUTABLE_PROPERTIES_RESULT=%d\n", (int)r);
   if (r != VK_SUCCESS) { free(p); return; }
   for (uint32_t i = 0; i < count; ++i) {
      printf("EXECUTABLE[%u]=%s STAGES=0x%x SUBGROUP=%u\n",
             i, p[i].name, p[i].stages, p[i].subgroupSize);
      VkPipelineExecutableInfoKHR ei = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR,
         .pipeline = pipeline, .executableIndex = i,
      };
      if (get_stats) {
         uint32_t n = 0;
         VkResult sr = get_stats(device, &ei, &n, NULL);
         printf("EXEC_STATS_QUERY=%d COUNT=%u\n", (int)sr, n);
         if (sr == VK_SUCCESS && n && n <= 128) {
            VkPipelineExecutableStatisticKHR *s = calloc(n, sizeof(*s));
            if (s) {
               for (uint32_t j = 0; j < n; ++j)
                  s[j].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR;
               sr = get_stats(device, &ei, &n, s);
               if (sr == VK_SUCCESS) for (uint32_t j = 0; j < n; ++j) {
                  printf("EXEC_STAT[%u]=%s VALUE=", j, s[j].name);
                  switch (s[j].format) {
                  case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR:
                     printf("%s", s[j].value.b32 ? "true" : "false"); break;
                  case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR:
                     printf("%" PRId64, s[j].value.i64); break;
                  case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR:
                     printf("%" PRIu64, s[j].value.u64); break;
                  case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_FLOAT64_KHR:
                     printf("%.6f", s[j].value.f64); break;
                  default: printf("FORMAT_%d", (int)s[j].format); break;
                  }
                  putchar('\n');
               }
               free(s);
            }
         }
      }
      if (get_ir) {
         uint32_t n = 0;
         VkResult ir = get_ir(device, &ei, &n, NULL);
         printf("EXEC_IR_QUERY=%d COUNT=%u\n", (int)ir, n);
         if (ir == VK_SUCCESS && n && n <= 32) {
            VkPipelineExecutableInternalRepresentationKHR *v =
               calloc(n, sizeof(*v));
            if (v) {
               for (uint32_t j = 0; j < n; ++j)
                  v[j].sType =
                     VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INTERNAL_REPRESENTATION_KHR;
               ir = get_ir(device, &ei, &n, v);
               printf("EXEC_IR_RESULT=%d\n", (int)ir);
               if (ir == VK_SUCCESS) for (uint32_t j = 0; j < n; ++j)
                  printf("EXEC_IR[%u]=%s TEXT=%u SIZE=%zu DESC=%s\n",
                         j, v[j].name, v[j].isText ? 1u : 0u,
                         v[j].dataSize, v[j].description);
               free(v);
            }
         }
      }
   }
   free(p);
}

static const uint32_t compute_spv[] = {
   0x07230203, 0x00010300, 0, 14, 0,
   0x00020011, 1,                         /* OpCapability Shader */
   0x0003000e, 0, 1,                     /* OpMemoryModel Logical GLSL450 */
   0x0005000f, 5, 11, 0x6e69616d, 0,    /* OpEntryPoint GLCompute %11 "main" */
   0x00060010, 11, 17, 1, 1, 1,          /* OpExecutionMode LocalSize 1 1 1 */
   0x00040047, 4, 6, 4,                  /* ArrayStride 4 */
   0x00050048, 5, 0, 35, 0,              /* MemberDecorate Offset 0 */
   0x00030047, 5, 2,                     /* Block */
   0x00040047, 10, 34, 0,                /* DescriptorSet 0 */
   0x00040047, 10, 33, 0,                /* Binding 0 */
   0x00020013, 1,                        /* TypeVoid */
   0x00030021, 2, 1,                     /* TypeFunction */
   0x00040015, 3, 32, 0,                 /* TypeInt 32 unsigned */
   0x0003001d, 4, 3,                     /* TypeRuntimeArray uint */
   0x0003001e, 5, 4,                     /* TypeStruct runtime-array */
   0x00040020, 6, 12, 5,                 /* TypePointer StorageBuffer struct */
   0x00040020, 7, 12, 3,                 /* TypePointer StorageBuffer uint */
   0x0004002b, 3, 8, 0,                  /* Constant uint 0 */
   0x0004002b, 3, 9, 0x00c0ffee,         /* Constant uint 0x00c0ffee */
   0x0004003b, 6, 10, 12,                /* Variable StorageBuffer */
   0x00050036, 1, 11, 0, 2,              /* Function */
   0x000200f8, 12,                       /* Label */
   0x00060041, 7, 13, 10, 8, 8,          /* AccessChain %buffer.member0[0] */
   0x0003003e, 13, 9,                    /* Store 0x00c0ffee */
   0x000100fd,                           /* Return */
   0x00010038                            /* FunctionEnd */
};

int main(void)
{
   VkInstance instance = VK_NULL_HANDLE;
   VkDevice device = VK_NULL_HANDLE;
   VkBuffer buffer = VK_NULL_HANDLE;
   VkDeviceMemory memory = VK_NULL_HANDLE;
   VkShaderModule shader = VK_NULL_HANDLE;
   VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
   VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
   VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
   VkPipeline pipeline = VK_NULL_HANDLE;
   VkCommandPool command_pool = VK_NULL_HANDLE;
   VkFence fence = VK_NULL_HANDLE;
   VkQueue queue = VK_NULL_HANDLE;
   VkCommandBuffer command = VK_NULL_HANDLE;
   void *mapped = NULL;
   int exit_code = 1;
   uint32_t physical_count = 0, queue_count = 0;
   VkPhysicalDevice *physical_devices = NULL;
   VkPhysicalDevice physical = VK_NULL_HANDLE;
   VkPhysicalDeviceSubgroupProperties subgroup_properties = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
   };
   VkPhysicalDeviceSubgroupSizeControlProperties subgroup_size_properties = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES,
   };
   subgroup_properties.pNext = &subgroup_size_properties;
   VkPhysicalDeviceProperties2 properties2 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
      .pNext = &subgroup_properties,
   };
   vkGetPhysicalDeviceProperties2(physical, &properties2);
   printf("SUBGROUP_SIZE=%u SUPPORTED_STAGES=0x%x SUPPORTED_OPS=0x%x\\n",
          subgroup_properties.subgroupSize,
          subgroup_properties.supportedStages,
          subgroup_properties.supportedOperations);
   printf("SUBGROUP_SIZE_CONTROL_MIN=%u MAX=%u REQUIRED_STAGES=0x%x\\n",
          subgroup_size_properties.minSubgroupSize,
          subgroup_size_properties.maxSubgroupSize,
          subgroup_size_properties.requiredSubgroupSizeStages);
   printf("LIMIT_MAX_COMPUTE_WORKGROUP_INVOCATIONS=%u\\n",
          properties2.properties.limits.maxComputeWorkGroupInvocations);
   VkPhysicalDeviceProperties properties;
   VkPhysicalDeviceMemoryProperties memory_properties;
   uint32_t queue_family = UINT32_MAX, memory_type = UINT32_MAX;
   VkDeviceSize allocation_size = 0;
   VkMemoryPropertyFlags selected_memory_flags = 0;

   VkApplicationInfo app = {
      .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName = "Lileos A55 shader execution probe",
      .applicationVersion = 1,
      .pEngineName = "Lileos",
      .engineVersion = 1,
      .apiVersion = VK_API_VERSION_1_1,
   };
   VkInstanceCreateInfo instance_info = {
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &app,
   };
   VK_CHECK(vkCreateInstance(&instance_info, NULL, &instance));

   VK_CHECK(vkEnumeratePhysicalDevices(instance, &physical_count, NULL));
   if (!physical_count) {
      fprintf(stderr, "No Vulkan physical device found\n");
      goto cleanup;
   }
   physical_devices = calloc(physical_count, sizeof(*physical_devices));
   if (!physical_devices)
      goto cleanup;
   VK_CHECK(vkEnumeratePhysicalDevices(instance, &physical_count, physical_devices));
   physical = physical_devices[0];
   vkGetPhysicalDeviceProperties(physical, &properties);
   vkGetPhysicalDeviceMemoryProperties(physical, &memory_properties);
   printf("GPU=%s\n", properties.deviceName);
   printf("VULKAN_API=%u.%u.%u\n",
          VK_VERSION_MAJOR(properties.apiVersion),
          VK_VERSION_MINOR(properties.apiVersion),
          VK_VERSION_PATCH(properties.apiVersion));

   vkGetPhysicalDeviceQueueFamilyProperties(physical, &queue_count, NULL);
   if (!queue_count) {
      fprintf(stderr, "No Vulkan queue families\n");
      goto cleanup;
   }
   VkQueueFamilyProperties *queue_properties =
      calloc(queue_count, sizeof(*queue_properties));
   if (!queue_properties)
      goto cleanup;
   vkGetPhysicalDeviceQueueFamilyProperties(physical, &queue_count, queue_properties);
   for (uint32_t i = 0; i < queue_count; ++i) {
      if ((queue_properties[i].queueFlags & VK_QUEUE_COMPUTE_BIT) &&
          queue_properties[i].queueCount) {
         queue_family = i;
         break;
      }
   }
   free(queue_properties);
   if (queue_family == UINT32_MAX) {
      fprintf(stderr, "No compute queue family\n");
      goto cleanup;
   }

   const float priority = 1.0f;
   VkDeviceQueueCreateInfo queue_info = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
      .queueFamilyIndex = queue_family,
      .queueCount = 1,
      .pQueuePriorities = &priority,
   };
   uint32_t device_extension_count = 0;
   VK_CHECK(vkEnumerateDeviceExtensionProperties(physical, NULL,
                                                 &device_extension_count, NULL));
   VkExtensionProperties *device_extensions =
      calloc(device_extension_count ? device_extension_count : 1,
             sizeof(*device_extensions));
   if (!device_extensions)
      goto cleanup;
   VK_CHECK(vkEnumerateDeviceExtensionProperties(physical, NULL,
                                                 &device_extension_count,
                                                 device_extensions));
   int has_amd_shader_info = 0;
   int has_pipeline_executable = 0;
   for (uint32_t i = 0; i < device_extension_count; ++i) {
      if (strcmp(device_extensions[i].extensionName,
                 VK_AMD_SHADER_INFO_EXTENSION_NAME) == 0)
         has_amd_shader_info = 1;
      if (strcmp(device_extensions[i].extensionName,
                 VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME) == 0)
         has_pipeline_executable = 1;
   }
   free(device_extensions);
   printf("EXT_AMD_SHADER_INFO=%s\n", has_amd_shader_info ? "YES" : "NO");
   printf("EXT_KHR_PIPELINE_EXECUTABLE_PROPERTIES=%s\n",
          has_pipeline_executable ? "YES" : "NO");

   VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR exec_features = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR,
   };
   VkPhysicalDeviceFeatures2 features2 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
      .pNext = &exec_features,
   };
   if (has_pipeline_executable) {
      vkGetPhysicalDeviceFeatures2(physical, &features2);
      printf("PIPELINE_EXECUTABLE_INFO_FEATURE=%s\n",
             exec_features.pipelineExecutableInfo ? "YES" : "NO");
   }
   has_pipeline_executable = has_pipeline_executable &&
                             exec_features.pipelineExecutableInfo;
   const char *enabled_extensions[2];
   uint32_t enabled_extension_count = 0;
   if (has_amd_shader_info)
      enabled_extensions[enabled_extension_count++] = VK_AMD_SHADER_INFO_EXTENSION_NAME;
   if (has_pipeline_executable) {
      enabled_extensions[enabled_extension_count++] =
         VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME;
      exec_features.pipelineExecutableInfo = VK_TRUE;
   }
   VkDeviceCreateInfo device_info = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
      .pNext = has_pipeline_executable ? &exec_features : NULL,
      .queueCreateInfoCount = 1,
      .pQueueCreateInfos = &queue_info,
      .enabledExtensionCount = enabled_extension_count,
      .ppEnabledExtensionNames = enabled_extension_count ? enabled_extensions : NULL,
   };
   VK_CHECK(vkCreateDevice(physical, &device_info, NULL, &device));
   vkGetDeviceQueue(device, queue_family, 0, &queue);

   VkBufferCreateInfo buffer_info = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = sizeof(uint32_t),
      .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
   };
   VK_CHECK(vkCreateBuffer(device, &buffer_info, NULL, &buffer));
   VkMemoryRequirements requirements;
   vkGetBufferMemoryRequirements(device, buffer, &requirements);
   allocation_size = requirements.size;
   for (uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
      if ((requirements.memoryTypeBits & (1u << i)) &&
          (memory_properties.memoryTypes[i].propertyFlags &
           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
         memory_type = i;
         selected_memory_flags =
            memory_properties.memoryTypes[i].propertyFlags;
         if (selected_memory_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            break;
      }
   }
   if (memory_type == UINT32_MAX) {
      fprintf(stderr, "No host-visible memory type for output buffer\n");
      goto cleanup;
   }
   VkMemoryAllocateInfo allocation_info = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = allocation_size,
      .memoryTypeIndex = memory_type,
   };
   VK_CHECK(vkAllocateMemory(device, &allocation_info, NULL, &memory));
   VK_CHECK(vkBindBufferMemory(device, buffer, memory, 0));
   VK_CHECK(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped));
   *(volatile uint32_t *)mapped = 0;

   VkDescriptorSetLayoutBinding binding = {
      .binding = 0,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
   };
   VkDescriptorSetLayoutCreateInfo set_layout_info = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 1,
      .pBindings = &binding,
   };
   VK_CHECK(vkCreateDescriptorSetLayout(device, &set_layout_info, NULL, &set_layout));

   VkDescriptorPoolSize pool_size = {
      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
   };
   VkDescriptorPoolCreateInfo pool_info = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .maxSets = 1,
      .poolSizeCount = 1,
      .pPoolSizes = &pool_size,
   };
   VK_CHECK(vkCreateDescriptorPool(device, &pool_info, NULL, &descriptor_pool));
   VkDescriptorSetAllocateInfo set_allocate = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = descriptor_pool,
      .descriptorSetCount = 1,
      .pSetLayouts = &set_layout,
   };
   VkDescriptorSet descriptor_set;
   VK_CHECK(vkAllocateDescriptorSets(device, &set_allocate, &descriptor_set));
   VkDescriptorBufferInfo descriptor_buffer = {
      .buffer = buffer,
      .offset = 0,
      .range = sizeof(uint32_t),
   };
   VkWriteDescriptorSet write = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = descriptor_set,
      .dstBinding = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .pBufferInfo = &descriptor_buffer,
   };
   vkUpdateDescriptorSets(device, 1, &write, 0, NULL);

   VkShaderModuleCreateInfo shader_info = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = sizeof(compute_spv),
      .pCode = compute_spv,
   };
   VK_CHECK(vkCreateShaderModule(device, &shader_info, NULL, &shader));
   VkPipelineLayoutCreateInfo pipeline_layout_info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &set_layout,
   };
   VK_CHECK(vkCreatePipelineLayout(device, &pipeline_layout_info, NULL,
                                   &pipeline_layout));
   VkPipelineShaderStageCreateInfo stage = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
      .stage = VK_SHADER_STAGE_COMPUTE_BIT,
      .module = shader,
      .pName = "main",
   };
   VkComputePipelineCreateInfo pipeline_info = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = stage,
      .layout = pipeline_layout,
   };
   VK_CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline_info,
                                     NULL, &pipeline));
   if (has_amd_shader_info) {
      dump_shader_disassembly(device, pipeline);
      dump_shader_stats_and_binary(device, pipeline);
   }
   if (has_pipeline_executable)
      dump_pipeline_executable_info(device, pipeline);
   else
      puts("KHR_PIPELINE_EXECUTABLE_PROPERTIES=UNAVAILABLE");

   VkCommandPoolCreateInfo command_pool_info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
      .queueFamilyIndex = queue_family,
   };
   VK_CHECK(vkCreateCommandPool(device, &command_pool_info, NULL, &command_pool));
   VkCommandBufferAllocateInfo command_allocate = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = command_pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
   };
   VK_CHECK(vkAllocateCommandBuffers(device, &command_allocate, &command));
   VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
   };
   VK_CHECK(vkBeginCommandBuffer(command, &begin));
   vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
   vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE,
                           pipeline_layout, 0, 1, &descriptor_set, 0, NULL);
   vkCmdDispatch(command, 1, 1, 1);
   VK_CHECK(vkEndCommandBuffer(command));

   if (!(selected_memory_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
      VkMappedMemoryRange flush = {
         .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
         .memory = memory,
         .offset = 0,
         .size = VK_WHOLE_SIZE,
      };
      VK_CHECK(vkFlushMappedMemoryRanges(device, 1, &flush));
   }
   VkFenceCreateInfo fence_info = {
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
   };
   VK_CHECK(vkCreateFence(device, &fence_info, NULL, &fence));
   VkSubmitInfo submit = {
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .commandBufferCount = 1,
      .pCommandBuffers = &command,
   };
   VK_CHECK(vkQueueSubmit(queue, 1, &submit, fence));
   VK_CHECK(vkWaitForFences(device, 1, &fence, VK_TRUE, 10000000000ull));
   if (!(selected_memory_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
      VkMappedMemoryRange invalidate = {
         .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
         .memory = memory,
         .offset = 0,
         .size = VK_WHOLE_SIZE,
      };
      VK_CHECK(vkInvalidateMappedMemoryRanges(device, 1, &invalidate));
   }

   const uint32_t actual = *(volatile uint32_t *)mapped;
   printf("COMPUTE_SHADER_EXPECTED=0x00c0ffee\n");
   printf("COMPUTE_SHADER_ACTUAL=0x%08" PRIx32 "\n", actual);
   if (actual != 0x00c0ffee) {
      fprintf(stderr, "COMPUTE_SHADER=FAIL\n");
      goto cleanup;
   }
   puts("COMPUTE_SHADER=PASS");
   puts("NOTE=This tests the selected Vulkan ICD; it does not validate RADV or identify ISA.");
   exit_code = 0;

cleanup:
   if (device != VK_NULL_HANDLE)
      vkDeviceWaitIdle(device);
   if (mapped && device != VK_NULL_HANDLE)
      vkUnmapMemory(device, memory);
   if (fence != VK_NULL_HANDLE) vkDestroyFence(device, fence, NULL);
   if (command_pool != VK_NULL_HANDLE) vkDestroyCommandPool(device, command_pool, NULL);
   if (pipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, pipeline, NULL);
   if (pipeline_layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, pipeline_layout, NULL);
   if (shader != VK_NULL_HANDLE) vkDestroyShaderModule(device, shader, NULL);
   if (descriptor_pool != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, descriptor_pool, NULL);
   if (set_layout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(device, set_layout, NULL);
   if (buffer != VK_NULL_HANDLE) vkDestroyBuffer(device, buffer, NULL);
   if (memory != VK_NULL_HANDLE) vkFreeMemory(device, memory, NULL);
   if (device != VK_NULL_HANDLE) vkDestroyDevice(device, NULL);
   if (instance != VK_NULL_HANDLE) vkDestroyInstance(instance, NULL);
   free(physical_devices);
   return exit_code;
}
