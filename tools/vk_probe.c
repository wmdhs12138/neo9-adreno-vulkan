#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Minimal Vulkan 1.0~1.4 ABI definitions (no external headers required) */
typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef int32_t  VkResult;
typedef void*    VkInstance;
typedef void*    VkPhysicalDevice;
typedef void*    VkDevice;
typedef void*    VkQueue;
typedef void*    VkCommandPool;
typedef void*    VkCommandBuffer;
typedef void*    VkShaderModule;
typedef void*    VkPipelineLayout;
typedef void*    VkPipeline;
typedef void*    VkPipelineCache;

#define VK_SUCCESS 0
#define VK_STRUCTURE_TYPE_APPLICATION_INFO 0
#define VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO 1
#define VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO 2
#define VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO 3
#define VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO 16
#define VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO 29
#define VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO 30
#define VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO 18
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2 1000059001
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES 1000196000
#define VK_SHADER_STAGE_COMPUTE_BIT 0x00000020

#define VK_MAKE_API_VERSION(variant, major, minor, patch) \
    ((((uint32_t)(variant)) << 29U) | (((uint32_t)(major)) << 22U) | (((uint32_t)(minor)) << 12U) | ((uint32_t)(patch)))
#define VK_API_VERSION_MAJOR(v) (((uint32_t)(v) >> 22U) & 0x7FU)
#define VK_API_VERSION_MINOR(v) (((uint32_t)(v) >> 12U) & 0x3FFU)
#define VK_API_VERSION_PATCH(v) ((uint32_t)(v) & 0xFFFU)

typedef struct {
    int32_t     sType;
    const void* pNext;
    const char* pApplicationName;
    uint32_t    applicationVersion;
    const char* pEngineName;
    uint32_t    engineVersion;
    uint32_t    apiVersion;
} VkApplicationInfo;

typedef struct {
    int32_t                  sType;
    const void*              pNext;
    VkFlags                  flags;
    const VkApplicationInfo* pApplicationInfo;
    uint32_t                 enabledLayerCount;
    const char* const*       ppEnabledLayerNames;
    uint32_t                 enabledExtensionCount;
    const char* const*       ppEnabledExtensionNames;
} VkInstanceCreateInfo;

typedef struct {
    char     extensionName[256];
    uint32_t specVersion;
} VkExtensionProperties;

typedef struct {
    uint32_t apiVersion;
    uint32_t driverVersion;
    uint32_t vendorID;
    uint32_t deviceID;
    int32_t  deviceType;
    char     deviceName[256];
    uint8_t  pipelineCacheUUID[16];
    uint8_t  limits[504];
    uint8_t  sparseProperties[20];
} VkPhysicalDeviceProperties;

typedef struct {
    int32_t  sType;
    void*    pNext;
    uint32_t driverID;
    char     driverName[256];
    char     driverInfo[256];
    uint8_t  conformanceVersion[4];
} VkPhysicalDeviceDriverProperties;

typedef struct {
    int32_t                    sType;
    void*                      pNext;
    VkPhysicalDeviceProperties properties;
} VkPhysicalDeviceProperties2;

typedef struct {
    VkFlags  queueFlags;
    uint32_t queueCount;
    uint32_t timestampValidBits;
    uint32_t minImageTransferGranularity[3];
} VkQueueFamilyProperties;

typedef struct {
    int32_t      sType;
    const void*  pNext;
    VkFlags      flags;
    uint32_t     queueFamilyIndex;
    uint32_t     queueCount;
    const float* pQueuePriorities;
} VkDeviceQueueCreateInfo;

typedef struct {
    int32_t                        sType;
    const void*                    pNext;
    VkFlags                        flags;
    uint32_t                       queueCreateInfoCount;
    const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    uint32_t                       enabledLayerCount;
    const char* const*             ppEnabledLayerNames;
    uint32_t                       enabledExtensionCount;
    const char* const*             ppEnabledExtensionNames;
    const void*                    pEnabledFeatures;
} VkDeviceCreateInfo;

typedef struct {
    int32_t         sType;
    const void*     pNext;
    VkFlags         flags;
    size_t          codeSize;
    const uint32_t* pCode;
} VkShaderModuleCreateInfo;

typedef struct {
    int32_t     sType;
    const void* pNext;
    VkFlags     flags;
    uint32_t    setLayoutCount;
    const void* pSetLayouts;
    uint32_t    pushConstantRangeCount;
    const void* pPushConstantRanges;
} VkPipelineLayoutCreateInfo;

typedef struct {
    int32_t        sType;
    const void*    pNext;
    VkFlags        flags;
    uint32_t       stage;
    VkShaderModule module;
    const char*    pName;
    const void*    pSpecializationInfo;
} VkPipelineShaderStageCreateInfo;

typedef struct {
    int32_t                         sType;
    const void*                     pNext;
    VkFlags                         flags;
    VkPipelineShaderStageCreateInfo stage;
    VkPipelineLayout                layout;
    VkPipeline                      basePipelineHandle;
    int32_t                         basePipelineIndex;
} VkComputePipelineCreateInfo;

/* Minimal valid SPIR-V 1.0 compute shader: void main() {} with LocalSize(1,1,1) */
static const uint32_t kMinimalComputeSpv[] = {
    0x07230203, /* Magic */
    0x00010000, /* Version 1.0 */
    0x00080001, /* Generator */
    0x00000006, /* Bound = 6 */
    0x00000000, /* Schema */
    0x00020011, 0x00000001, /* OpCapability Shader */
    0x0003000e, 0x00000000, 0x00000001, /* OpMemoryModel Logical GLSL450 */
    0x0005000f, 0x00000005, 0x00000004, 0x6e69616d, 0x00000000, /* OpEntryPoint GLCompute %4 "main" */
    0x00060010, 0x00000004, 0x00000011, 0x00000001, 0x00000001, 0x00000001, /* OpExecutionMode %4 LocalSize 1 1 1 */
    0x00020013, 0x00000002, /* %2 = OpTypeVoid */
    0x00030021, 0x00000003, 0x00000002, /* %3 = OpTypeFunction %2 */
    0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003, /* %4 = OpFunction %2 None %3 */
    0x000200f8, 0x00000005, /* %5 = OpLabel */
    0x000100fd, /* OpReturn */
    0x00010038  /* OpFunctionEnd */
};

typedef void* (*PFN_vkGetInstanceProcAddr)(VkInstance, const char*);
typedef VkResult (*PFN_vkEnumerateInstanceVersion)(uint32_t*);
typedef VkResult (*PFN_vkCreateInstance)(const VkInstanceCreateInfo*, const void*, VkInstance*);
typedef void (*PFN_vkDestroyInstance)(VkInstance, const void*);
typedef VkResult (*PFN_vkEnumeratePhysicalDevices)(VkInstance, uint32_t*, VkPhysicalDevice*);
typedef void (*PFN_vkGetPhysicalDeviceProperties)(VkPhysicalDevice, VkPhysicalDeviceProperties*);
typedef void (*PFN_vkGetPhysicalDeviceProperties2)(VkPhysicalDevice, VkPhysicalDeviceProperties2*);
typedef VkResult (*PFN_vkEnumerateDeviceExtensionProperties)(VkPhysicalDevice, const char*, uint32_t*, VkExtensionProperties*);
typedef void (*PFN_vkGetPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, uint32_t*, VkQueueFamilyProperties*);
typedef VkResult (*PFN_vkCreateDevice)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*);
typedef void (*PFN_vkDestroyDevice)(VkDevice, const void*);
typedef VkResult (*PFN_vkCreateShaderModule)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*);
typedef void (*PFN_vkDestroyShaderModule)(VkDevice, VkShaderModule, const void*);
typedef VkResult (*PFN_vkCreatePipelineLayout)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*);
typedef void (*PFN_vkDestroyPipelineLayout)(VkDevice, VkPipelineLayout, const void*);
typedef VkResult (*PFN_vkCreateComputePipelines)(VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo*, const void*, VkPipeline*);
typedef void (*PFN_vkDestroyPipeline)(VkDevice, VkPipeline, const void*);

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static int has_ext(const VkExtensionProperties* exts, uint32_t count, const char* name) {
    for (uint32_t i = 0; i < count; i++) {
        if (strcmp(exts[i].extensionName, name) == 0) return 1;
    }
    return 0;
}

int main(int argc, char** argv) {
    const char* lib_path = (argc > 1) ? argv[1] : "/system/lib64/libvulkan.so";
    int dump_all_exts = (argc > 2 && strcmp(argv[2], "--exts") == 0);

    printf("[vk_probe] loading: %s\n", lib_path);
    void* lib = dlopen(lib_path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        fprintf(stderr, "[vk_probe] dlopen failed: %s\n", dlerror());
        return 1;
    }

    PFN_vkGetInstanceProcAddr get_ipa =
        (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    if (!get_ipa) {
        get_ipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vk_icdGetInstanceProcAddr");
    }
    if (!get_ipa) {
        /* Android Vulkan HAL module entrypoint: HMI -> methods->open(..., "vk0", &dev) */
        struct hw_module_methods_t {
            int (*open)(const void* module, const char* id, void** device);
        };
        struct hw_module_t {
            uint32_t tag;
            uint16_t module_api_version;
            uint16_t hal_api_version;
            const char* id;
            const char* name;
            const char* author;
            struct hw_module_methods_t* methods;
        };
        struct hwvulkan_device_t {
            uint32_t tag;
            uint32_t version;
            void* module;
            uint64_t reserved[12];
            int (*close)(void* device);
            void* EnumerateInstanceExtensionProperties;
            void* CreateInstance;
            PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
        };
        struct hw_module_t* hmi = (struct hw_module_t*)dlsym(lib, "HMI");
        if (hmi && hmi->methods && hmi->methods->open) {
            void* dev_ptr = NULL;
            int rc = hmi->methods->open(hmi, "vk0", &dev_ptr);
            if (rc == 0 && dev_ptr) {
                struct hwvulkan_device_t* vdev = (struct hwvulkan_device_t*)dev_ptr;
                printf("HAL Module Name     : %s (author: %s)\n",
                       hmi->name ? hmi->name : "?", hmi->author ? hmi->author : "?");
                get_ipa = vdev->GetInstanceProcAddr;
            }
        }
    }
    if (!get_ipa) {
        get_ipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "_ZN11qglinternal21vkGetInstanceProcAddrEP12VkInstance_TPKc");
    }
    if (!get_ipa) {
        fprintf(stderr, "[vk_probe] vkGetInstanceProcAddr not found in %s\n", lib_path);
        return 2;
    }

    PFN_vkEnumerateInstanceVersion enum_inst_ver =
        (PFN_vkEnumerateInstanceVersion)get_ipa(NULL, "vkEnumerateInstanceVersion");
    uint32_t inst_ver = VK_MAKE_API_VERSION(0, 1, 0, 0);
    if (enum_inst_ver && enum_inst_ver(&inst_ver) == VK_SUCCESS) {
        printf("Loader Instance API : %u.%u.%u\n",
               VK_API_VERSION_MAJOR(inst_ver),
               VK_API_VERSION_MINOR(inst_ver),
               VK_API_VERSION_PATCH(inst_ver));
    }

    PFN_vkCreateInstance create_inst = (PFN_vkCreateInstance)get_ipa(NULL, "vkCreateInstance");
    if (!create_inst) {
        fprintf(stderr, "[vk_probe] vkCreateInstance missing\n");
        return 3;
    }

    VkApplicationInfo app = {0};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "neo9-vk-probe";
    app.apiVersion = inst_ver;

    VkInstanceCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &app;

    VkInstance inst = NULL;
    VkResult r = create_inst(&ici, NULL, &inst);
    if (r != VK_SUCCESS) {
        fprintf(stderr, "[vk_probe] vkCreateInstance failed: %d\n", r);
        return 4;
    }

    PFN_vkDestroyInstance destroy_inst = (PFN_vkDestroyInstance)get_ipa(inst, "vkDestroyInstance");
    PFN_vkEnumeratePhysicalDevices enum_devs =
        (PFN_vkEnumeratePhysicalDevices)get_ipa(inst, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties get_props =
        (PFN_vkGetPhysicalDeviceProperties)get_ipa(inst, "vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceProperties2 get_props2 =
        (PFN_vkGetPhysicalDeviceProperties2)get_ipa(inst, "vkGetPhysicalDeviceProperties2");
    PFN_vkEnumerateDeviceExtensionProperties enum_exts =
        (PFN_vkEnumerateDeviceExtensionProperties)get_ipa(inst, "vkEnumerateDeviceExtensionProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties get_qfam =
        (PFN_vkGetPhysicalDeviceQueueFamilyProperties)get_ipa(inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    PFN_vkCreateDevice create_dev = (PFN_vkCreateDevice)get_ipa(inst, "vkCreateDevice");
    PFN_vkDestroyDevice destroy_dev = (PFN_vkDestroyDevice)get_ipa(inst, "vkDestroyDevice");
    PFN_vkCreateShaderModule create_sm = (PFN_vkCreateShaderModule)get_ipa(inst, "vkCreateShaderModule");
    PFN_vkDestroyShaderModule destroy_sm = (PFN_vkDestroyShaderModule)get_ipa(inst, "vkDestroyShaderModule");
    PFN_vkCreatePipelineLayout create_pl = (PFN_vkCreatePipelineLayout)get_ipa(inst, "vkCreatePipelineLayout");
    PFN_vkDestroyPipelineLayout destroy_pl = (PFN_vkDestroyPipelineLayout)get_ipa(inst, "vkDestroyPipelineLayout");
    PFN_vkCreateComputePipelines create_cp = (PFN_vkCreateComputePipelines)get_ipa(inst, "vkCreateComputePipelines");
    PFN_vkDestroyPipeline destroy_pipe = (PFN_vkDestroyPipeline)get_ipa(inst, "vkDestroyPipeline");

    uint32_t dev_count = 0;
    enum_devs(inst, &dev_count, NULL);
    printf("Physical Devices    : %u\n", dev_count);
    if (dev_count == 0) {
        destroy_inst(inst, NULL);
        return 5;
    }

    VkPhysicalDevice* devs = calloc(dev_count, sizeof(VkPhysicalDevice));
    enum_devs(inst, &dev_count, devs);
    VkPhysicalDevice pd = devs[0];

    VkPhysicalDeviceDriverProperties drv_props = {0};
    drv_props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
    VkPhysicalDeviceProperties2 props2 = {0};
    props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    props2.pNext = &drv_props;

    if (get_props2) {
        get_props2(pd, &props2);
    } else {
        get_props(pd, &props2.properties);
    }

    const VkPhysicalDeviceProperties* p = &props2.properties;
    printf("Device Name         : %s\n", p->deviceName);
    printf("Vendor / Device ID  : 0x%04x / 0x%08x\n", p->vendorID, p->deviceID);
    printf("Device Vulkan API   : %u.%u.%u (0x%08x)\n",
           VK_API_VERSION_MAJOR(p->apiVersion),
           VK_API_VERSION_MINOR(p->apiVersion),
           VK_API_VERSION_PATCH(p->apiVersion),
           p->apiVersion);
    printf("Driver Version Raw  : 0x%08x (%u.%u.%u)\n",
           p->driverVersion,
           (p->driverVersion >> 22) & 0x3ff,
           (p->driverVersion >> 12) & 0x3ff,
           p->driverVersion & 0xfff);
    if (drv_props.driverName[0]) {
        printf("Driver Name         : %s\n", drv_props.driverName);
        printf("Driver Info         : %s\n", drv_props.driverInfo);
        printf("Conformance Version : %u.%u.%u.%u\n",
               drv_props.conformanceVersion[0], drv_props.conformanceVersion[1],
               drv_props.conformanceVersion[2], drv_props.conformanceVersion[3]);
    }

    uint32_t ext_count = 0;
    enum_exts(pd, NULL, &ext_count, NULL);
    VkExtensionProperties* exts = calloc(ext_count ? ext_count : 1, sizeof(VkExtensionProperties));
    if (ext_count) enum_exts(pd, NULL, &ext_count, exts);
    printf("Device Extensions   : %u\n", ext_count);

    static const char* kKeyExts[] = {
        "VK_KHR_dynamic_rendering",
        "VK_KHR_dynamic_rendering_local_read",
        "VK_KHR_push_descriptor",
        "VK_KHR_maintenance5",
        "VK_KHR_maintenance6",
        "VK_KHR_line_rasterization",
        "VK_KHR_index_type_uint8",
        "VK_KHR_global_priority",
        "VK_EXT_graphics_pipeline_library",
        "VK_EXT_extended_dynamic_state3",
        "VK_EXT_shader_object",
        "VK_EXT_host_image_copy",
        "VK_KHR_ray_query",
        "VK_KHR_acceleration_structure",
        "VK_QCOM_render_pass_shader_resolve",
        "VK_QCOM_tile_properties",
        "VK_QCOM_fragment_density_map_offset",
    };
    printf("Key Feature Check   :\n");
    for (size_t i = 0; i < sizeof(kKeyExts) / sizeof(kKeyExts[0]); i++) {
        printf("  %-40s : %s\n", kKeyExts[i], has_ext(exts, ext_count, kKeyExts[i]) ? "YES" : "no");
    }

    if (dump_all_exts) {
        printf("All Extensions:\n");
        for (uint32_t i = 0; i < ext_count; i++) {
            printf("  %s (v%u)\n", exts[i].extensionName, exts[i].specVersion);
        }
    }

    /* Smoke test: create logical device & compile minimal compute pipeline via libllvm-qgl */
    uint32_t qf_count = 0;
    get_qfam(pd, &qf_count, NULL);
    VkQueueFamilyProperties* qfs = calloc(qf_count ? qf_count : 1, sizeof(VkQueueFamilyProperties));
    if (qf_count) get_qfam(pd, &qf_count, qfs);

    uint32_t compute_qf = 0;
    for (uint32_t i = 0; i < qf_count; i++) {
        if (qfs[i].queueFlags & 0x2) { compute_qf = i; break; }
    }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo dqci = {0};
    dqci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    dqci.queueFamilyIndex = compute_qf;
    dqci.queueCount = 1;
    dqci.pQueuePriorities = &prio;

    VkDeviceCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &dqci;

    VkDevice dev = NULL;
    double t0 = now_ms();
    r = create_dev(pd, &dci, NULL, &dev);
    double t1 = now_ms();
    if (r != VK_SUCCESS) {
        fprintf(stderr, "[vk_probe] vkCreateDevice failed: %d\n", r);
        free(qfs); free(exts); free(devs);
        destroy_inst(inst, NULL);
        return 6;
    }
    printf("vkCreateDevice      : OK (%.2f ms)\n", t1 - t0);

    VkShaderModuleCreateInfo smci = {0};
    smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smci.codeSize = sizeof(kMinimalComputeSpv);
    smci.pCode = kMinimalComputeSpv;

    VkShaderModule sm = NULL;
    VkPipelineLayout pl = NULL;
    VkPipeline pipe = NULL;

    r = create_sm(dev, &smci, NULL, &sm);
    if (r == VK_SUCCESS) {
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        r = create_pl(dev, &plci, NULL, &pl);
    }
    if (r == VK_SUCCESS) {
        VkComputePipelineCreateInfo cpci = {0};
        cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        cpci.stage.module = sm;
        cpci.stage.pName = "main";
        cpci.layout = pl;

        double c0 = now_ms();
        r = create_cp(dev, NULL, 1, &cpci, NULL, &pipe);
        double c1 = now_ms();
        if (r == VK_SUCCESS) {
            printf("Compute Shader LLVM : OK (compiled in %.2f ms)\n", c1 - c0);
        } else {
            fprintf(stderr, "[vk_probe] vkCreateComputePipelines failed: %d\n", r);
        }
    }

    if (pipe) destroy_pipe(dev, pipe, NULL);
    if (pl) destroy_pl(dev, pl, NULL);
    if (sm) destroy_sm(dev, sm, NULL);
    destroy_dev(dev, NULL);
    free(qfs);
    free(exts);
    free(devs);
    destroy_inst(inst, NULL);
    dlclose(lib);
    return (r == VK_SUCCESS) ? 0 : 7;
}
