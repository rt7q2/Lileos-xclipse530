/*
 * Read-only Vulkan shader-core profile probe for Samsung Galaxy A55.
 *
 * Queries the installed system Vulkan driver. It does not create a device,
 * queue, buffer, shader, pipeline, or submit GPU work.
 *
 * Purpose: capture the stock driver's own shader-core and subgroup
 * properties on the exact SM-A556E before selecting an ACO target.
 */
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *result_name(VkResult r)
{
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_INCOMPLETE: return "VK_INCOMPLETE";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    default: return "VK_OTHER";
    }
}

static int has_extension(const VkExtensionProperties *exts, uint32_t count,
                         const char *name)
{
    for (uint32_t i = 0; i < count; ++i)
        if (strcmp(exts[i].extensionName, name) == 0)
            return 1;
    return 0;
}

static void print_version(const char *label, uint32_t v)
{
    printf("%s=%u.%u.%u\n", label, VK_VERSION_MAJOR(v),
           VK_VERSION_MINOR(v), VK_VERSION_PATCH(v));
}

int main(void)
{
    void *lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        printf("VULKAN_LOADER=FAIL reason=%s\n", dlerror());
        return 2;
    }

    PFN_vkGetInstanceProcAddr gipa =
        (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    if (!gipa) {
        puts("VULKAN_GIPA=FAIL");
        dlclose(lib);
        return 3;
    }
    puts("VULKAN_LOADER=PASS");

    PFN_vkCreateInstance create_instance =
        (PFN_vkCreateInstance)gipa(VK_NULL_HANDLE, "vkCreateInstance");
    if (!create_instance) {
        puts("VK_CREATE_INSTANCE_PROC=FAIL");
        dlclose(lib);
        return 4;
    }

    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "A55 Vulkan shader-core profile",
        .applicationVersion = 1,
        .pEngineName = "Lileos probe",
        .engineVersion = 1,
        .apiVersion = VK_API_VERSION_1_1,
    };
    VkInstanceCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
    };
    VkInstance instance = VK_NULL_HANDLE;
    VkResult vr = create_instance(&ci, NULL, &instance);
    printf("VK_CREATE_INSTANCE=%s code=%d\n", result_name(vr), vr);
    if (vr != VK_SUCCESS) {
        dlclose(lib);
        return 5;
    }

    PFN_vkDestroyInstance destroy_instance =
        (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");
    PFN_vkEnumeratePhysicalDevices enumerate_devices =
        (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties get_properties =
        (PFN_vkGetPhysicalDeviceProperties)gipa(instance, "vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceProperties2 get_properties2 =
        (PFN_vkGetPhysicalDeviceProperties2)gipa(instance, "vkGetPhysicalDeviceProperties2");
    if (!get_properties2)
        get_properties2 = (PFN_vkGetPhysicalDeviceProperties2)
            gipa(instance, "vkGetPhysicalDeviceProperties2KHR");
    PFN_vkEnumerateDeviceExtensionProperties enumerate_extensions =
        (PFN_vkEnumerateDeviceExtensionProperties)gipa(instance, "vkEnumerateDeviceExtensionProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties get_queue_properties =
        (PFN_vkGetPhysicalDeviceQueueFamilyProperties)gipa(instance, "vkGetPhysicalDeviceQueueFamilyProperties");

    if (!destroy_instance || !enumerate_devices || !get_properties ||
        !enumerate_extensions || !get_queue_properties) {
        puts("VULKAN_INSTANCE_PROCS=FAIL");
        if (destroy_instance)
            destroy_instance(instance, NULL);
        dlclose(lib);
        return 6;
    }
    puts("VULKAN_INSTANCE_PROCS=PASS");

    uint32_t device_count = 0;
    vr = enumerate_devices(instance, &device_count, NULL);
    printf("PHYSICAL_DEVICE_COUNT_QUERY=%s count=%u\n", result_name(vr), device_count);
    if (vr != VK_SUCCESS || !device_count || device_count > 16) {
        destroy_instance(instance, NULL);
        dlclose(lib);
        return 7;
    }

    VkPhysicalDevice devices[16];
    vr = enumerate_devices(instance, &device_count, devices);
    printf("PHYSICAL_DEVICE_ENUMERATE=%s count=%u\n", result_name(vr), device_count);
    if (vr != VK_SUCCESS) {
        destroy_instance(instance, NULL);
        dlclose(lib);
        return 8;
    }

    for (uint32_t d = 0; d < device_count; ++d) {
        VkPhysicalDeviceProperties props;
        memset(&props, 0, sizeof(props));
        get_properties(devices[d], &props);
        printf("\nDEVICE_INDEX=%u\n", d);
        printf("DEVICE_NAME=%s\n", props.deviceName);
        printf("VENDOR_ID=0x%04x\nDEVICE_ID=0x%08x\n",
               props.vendorID, props.deviceID);
        print_version("API_VERSION", props.apiVersion);
        print_version("DRIVER_VERSION", props.driverVersion);
        printf("DEVICE_TYPE=%u\n", (unsigned)props.deviceType);
        printf("PIPELINE_CACHE_UUID=");
        for (unsigned i = 0; i < VK_UUID_SIZE; ++i)
            printf("%02x", props.pipelineCacheUUID[i]);
        putchar('\n');

        uint32_t ext_count = 0;
        vr = enumerate_extensions(devices[d], NULL, &ext_count, NULL);
        if (vr != VK_SUCCESS || ext_count > 1024) {
            printf("DEVICE_EXTENSIONS=FAIL code=%d count=%u\n", vr, ext_count);
            continue;
        }
        VkExtensionProperties *exts =
            (VkExtensionProperties *)calloc(ext_count ? ext_count : 1, sizeof(*exts));
        if (!exts) {
            puts("DEVICE_EXTENSIONS=ALLOC_FAIL");
            continue;
        }
        vr = enumerate_extensions(devices[d], NULL, &ext_count, exts);
        printf("DEVICE_EXTENSIONS=%s count=%u\n", result_name(vr), ext_count);
        const int amd_core = has_extension(exts, ext_count, VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME);
        const int amd_shader_info = has_extension(exts, ext_count, VK_AMD_SHADER_INFO_EXTENSION_NAME);
        const int pipeline_exec = has_extension(exts, ext_count, VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);
        const int subgroup_control = has_extension(exts, ext_count, VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME);
        const int props2_ext = has_extension(exts, ext_count, VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
        const int driver_props_ext = has_extension(exts, ext_count, VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME);
        printf("EXT_AMD_SHADER_CORE_PROPERTIES=%s\n", amd_core ? "YES" : "NO");
        printf("EXT_AMD_SHADER_INFO=%s\n", amd_shader_info ? "YES" : "NO");
        printf("EXT_KHR_PIPELINE_EXECUTABLE_PROPERTIES=%s\n", pipeline_exec ? "YES" : "NO");
        printf("EXT_SUBGROUP_SIZE_CONTROL=%s\n", subgroup_control ? "YES" : "NO");
        printf("EXT_GET_PHYSICAL_DEVICE_PROPERTIES2=%s\n", props2_ext ? "YES" : "NO");
        printf("EXT_DRIVER_PROPERTIES=%s\n", driver_props_ext ? "YES" : "NO");

        if (get_properties2) {
            VkPhysicalDeviceSubgroupProperties subgroup = {
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
            };
            VkPhysicalDeviceDriverProperties driver = {
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES,
            };
            VkPhysicalDeviceProperties2 p2 = {
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
                .pNext = &subgroup,
            };
            if (VK_VERSION_MAJOR(props.apiVersion) > 1 ||
                (VK_VERSION_MAJOR(props.apiVersion) == 1 && VK_VERSION_MINOR(props.apiVersion) >= 2) ||
                driver_props_ext) {
                driver.pNext = p2.pNext;
                p2.pNext = &driver;
            }
            get_properties2(devices[d], &p2);
            if (p2.pNext == &driver) {
                printf("DRIVER_NAME=%s\n", driver.driverName);
                printf("DRIVER_INFO=%s\n", driver.driverInfo);
                printf("DRIVER_ID=%u\n", (unsigned)driver.driverID);
                printf("CONFORMANCE_VERSION=%u.%u.%u.%u\n",
                       driver.conformanceVersion.major, driver.conformanceVersion.minor,
                       driver.conformanceVersion.subminor, driver.conformanceVersion.patch);
            }
            printf("SUBGROUP_SIZE=%u\n", subgroup.subgroupSize);
            printf("SUBGROUP_SUPPORTED_STAGES=0x%08x\n", subgroup.supportedStages);
            printf("SUBGROUP_SUPPORTED_OPERATIONS=0x%08x\n", subgroup.supportedOperations);
            printf("SUBGROUP_QUAD_ALL_STAGES=%u\n", subgroup.quadOperationsInAllStages);

            if (amd_core) {
                VkPhysicalDeviceShaderCorePropertiesAMD core = {
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CORE_PROPERTIES_AMD,
                };
                p2.pNext = &core;
                get_properties2(devices[d], &p2);
                puts("AMD_SHADER_CORE_PROPERTIES=PASS");
                printf("SHADER_ENGINE_COUNT=%u\n", core.shaderEngineCount);
                printf("SHADER_ARRAYS_PER_ENGINE=%u\n", core.shaderArraysPerEngineCount);
                printf("COMPUTE_UNITS_PER_SHADER_ARRAY=%u\n", core.computeUnitsPerShaderArray);
                printf("SIMD_PER_COMPUTE_UNIT=%u\n", core.simdPerComputeUnit);
                printf("WAVEFRONTS_PER_SIMD=%u\n", core.wavefrontsPerSimd);
                printf("WAVEFRONT_SIZE=%u\n", core.wavefrontSize);
                printf("SGPRS_PER_SIMD=%u\n", core.sgprsPerSimd);
                printf("MIN_SGPR_ALLOCATION=%u\n", core.minSgprAllocation);
                printf("MAX_SGPR_ALLOCATION=%u\n", core.maxSgprAllocation);
                printf("SGPR_ALLOCATION_GRANULARITY=%u\n", core.sgprAllocationGranularity);
                printf("VGPRS_PER_SIMD=%u\n", core.vgprsPerSimd);
                printf("MIN_VGPR_ALLOCATION=%u\n", core.minVgprAllocation);
                printf("MAX_VGPR_ALLOCATION=%u\n", core.maxVgprAllocation);
                printf("VGPR_ALLOCATION_GRANULARITY=%u\n", core.vgprAllocationGranularity);
            } else {
                puts("AMD_SHADER_CORE_PROPERTIES=UNSUPPORTED");
            }

            if (subgroup_control) {
                VkPhysicalDeviceSubgroupSizeControlProperties subgroup_ctl = {
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES,
                };
                VkPhysicalDeviceProperties2 p3 = {
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
                    .pNext = &subgroup_ctl,
                };
                get_properties2(devices[d], &p3);
                printf("MIN_SUBGROUP_SIZE=%u\n", subgroup_ctl.minSubgroupSize);
                printf("MAX_SUBGROUP_SIZE=%u\n", subgroup_ctl.maxSubgroupSize);
                printf("MAX_COMPUTE_WORKGROUP_SUBGROUPS=%u\n",
                       subgroup_ctl.maxComputeWorkgroupSubgroups);
                printf("REQUIRED_SUBGROUP_SIZE_STAGES=0x%08x\n",
                       subgroup_ctl.requiredSubgroupSizeStages);
            }
        } else {
            puts("PROPERTIES2=UNAVAILABLE");
        }

        uint32_t qcount = 0;
        get_queue_properties(devices[d], &qcount, NULL);
        VkQueueFamilyProperties *queues =
            (VkQueueFamilyProperties *)calloc(qcount ? qcount : 1, sizeof(*queues));
        if (queues) {
            get_queue_properties(devices[d], &qcount, queues);
            printf("QUEUE_FAMILY_COUNT=%u\n", qcount);
            for (uint32_t q = 0; q < qcount; ++q)
                printf("QUEUE_FAMILY_%u=COUNT:%u FLAGS:0x%x TIMESTAMP_BITS:%u\n",
                       q, queues[q].queueCount, queues[q].queueFlags,
                       queues[q].timestampValidBits);
            free(queues);
        } else {
            puts("QUEUE_FAMILY_PROPERTIES=ALLOC_FAIL");
        }
        free(exts);
    }

    destroy_instance(instance, NULL);
    dlclose(lib);
    puts("\nPROBE_MODE=VULKAN_PROPERTIES_ONLY");
    return 0;
}
