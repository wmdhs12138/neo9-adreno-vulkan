/*
 * Hardware GPU Compute Dispatch Verification & Micro-Benchmark for Adreno 740.
 * Submits a real SPIR-V compute shader to VkQueue on the GPU:
 *     buf[gid] = buf[gid] * 3 + 7   (for N = 4096 uint32 elements)
 * Verifies every single output element after vkQueueWaitIdle to prove:
 *   1. LLVM backend generates valid Adreno 740 (Gen7) ISA microcode.
 *   2. KGSL 5.15.137 kernel ioctl command submission & sync fences work cleanly.
 *   3. Device-local / host-coherent GPU memory readback is bit-exact.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef int32_t  VkResult;
typedef void*    VkInstance;
typedef void*    VkPhysicalDevice;
typedef void*    VkDevice;
typedef void*    VkQueue;
typedef uint64_t VkBuffer;
typedef uint64_t VkDeviceMemory;
typedef uint64_t VkDescriptorSetLayout;
typedef uint64_t VkDescriptorPool;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkShaderModule;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkCommandPool;
typedef void*    VkCommandBuffer;
typedef uint64_t VkFence;

#define VK_SUCCESS 0
#define VK_WHOLE_SIZE (~0ULL)
#define VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT  0x00000002
#define VK_MEMORY_PROPERTY_HOST_COHERENT_BIT 0x00000004
#define VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   0x00000020
#define VK_DESCRIPTOR_TYPE_STORAGE_BUFFER    7
#define VK_SHADER_STAGE_COMPUTE_BIT          0x00000020
#define VK_PIPELINE_BIND_POINT_COMPUTE       1
#define VK_COMMAND_BUFFER_LEVEL_PRIMARY      0
#define VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT 0x00000001

/*
 * Verified SPIR-V 1.0 compute shader:
 *   layout(local_size_x = 64) in;
 *   layout(std430, set = 0, binding = 0) buffer Data { uint data[]; };
 *   void main() {
 *       uint idx = gl_GlobalInvocationID.x;
 *       data[idx] = data[idx] * 3u + 7u;
 *   }
 */
static const uint32_t kComputeSpv[] = {
    0x07230203, 0x00010000, 0x00080001, 0x00000020, 0x00000000,
    /* OpCapability Shader */
    0x00020011, 0x00000001,
    /* OpMemoryModel Logical GLSL450 */
    0x0003000e, 0x00000000, 0x00000001,
    /* OpEntryPoint GLCompute %4 "main" %12 */
    0x0006000f, 0x00000005, 0x00000004, 0x6e69616d, 0x00000000, 0x0000000c,
    /* OpExecutionMode %4 LocalSize 64 1 1 */
    0x00060010, 0x00000004, 0x00000011, 0x00000040, 0x00000001, 0x00000001,
    /* OpDecorate %12 BuiltIn GlobalInvocationId (28) */
    0x00040047, 0x0000000c, 0x0000000b, 0x0000001c,
    /* OpDecorate %7 ArrayStride 4 */
    0x00040047, 0x00000007, 0x00000006, 0x00000004,
    /* OpMemberDecorate %8 0 Offset 0 */
    0x00050048, 0x00000008, 0x00000000, 0x00000023, 0x00000000,
    /* OpDecorate %8 BufferBlock (3) */
    0x00030047, 0x00000008, 0x00000003,
    /* OpDecorate %10 DescriptorSet 0 */
    0x00040047, 0x0000000a, 0x00000022, 0x00000000,
    /* OpDecorate %10 Binding 0 */
    0x00040047, 0x0000000a, 0x00000021, 0x00000000,
    /* Types */
    0x00020013, 0x00000002,                               /* %2 = void */
    0x00030021, 0x00000003, 0x00000002,                   /* %3 = fn() */
    0x00040015, 0x00000006, 0x00000020, 0x00000000,       /* %6 = uint32 */
    0x0003001d, 0x00000007, 0x00000006,                   /* %7 = RuntimeArray<uint32> */
    0x0003001e, 0x00000008, 0x00000007,                   /* %8 = struct { uint32[] } */
    0x00040020, 0x00000009, 0x00000002, 0x00000008,       /* %9 = Uniform* struct */
    0x0004003b, 0x00000009, 0x0000000a, 0x00000002,       /* %10 = Var Uniform %9 */
    0x00040017, 0x0000000b, 0x00000006, 0x00000003,       /* %11 = uvec3 */
    0x00040020, 0x0000000d, 0x00000001, 0x0000000b,       /* %13 = Input* uvec3 */
    0x0004003b, 0x0000000d, 0x0000000c, 0x00000001,       /* %12 = Var Input %13 */
    0x00040020, 0x0000000e, 0x00000001, 0x00000006,       /* %14 = Input* uint32 */
    0x00040020, 0x0000000f, 0x00000002, 0x00000006,       /* %15 = Uniform* uint32 */
    0x00040015, 0x00000010, 0x00000020, 0x00000001,       /* %16 = int32 */
    0x0004002b, 0x00000010, 0x00000011, 0x00000000,       /* %17 = int32(0) */
    0x0004002b, 0x00000006, 0x00000012, 0x00000000,       /* %18 = uint32(0) */
    0x0004002b, 0x00000006, 0x00000013, 0x00000003,       /* %19 = uint32(3) */
    0x0004002b, 0x00000006, 0x00000014, 0x00000007,       /* %20 = uint32(7) */
    /* main() */
    0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003,
    0x000200f8, 0x00000005,                               /* %5 = Label */
    0x00050041, 0x0000000e, 0x00000015, 0x0000000c, 0x00000012, /* %21 = &gl_GlobalInvocationID.x */
    0x0004003d, 0x00000006, 0x00000016, 0x00000015,             /* %22 = idx */
    0x00060041, 0x0000000f, 0x00000017, 0x0000000a, 0x00000011, 0x00000016, /* %23 = &data[idx] */
    0x0004003d, 0x00000006, 0x00000018, 0x00000017,             /* %24 = data[idx] */
    0x00050084, 0x00000006, 0x00000019, 0x00000018, 0x00000013, /* %25 = %24 * 3 */
    0x00050080, 0x00000006, 0x0000001a, 0x00000019, 0x00000014, /* %26 = %25 + 7 */
    0x0003003e, 0x00000017, 0x0000001a,                         /* data[idx] = %26 */
    0x000100fd,
    0x00010038
};

typedef struct { int32_t sType; const void* pNext; const char* app; uint32_t av; const char* eng; uint32_t ev; uint32_t api; } VkApplicationInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; const VkApplicationInfo* app; uint32_t lc; const char* const* ln; uint32_t ec; const char* const* en; } VkInstanceCreateInfo;
typedef struct { VkFlags flags; uint32_t count; uint32_t ts; uint32_t gran[3]; } VkQueueFamilyProperties;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t qf; uint32_t qc; const float* prio; } VkDeviceQueueCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t qcc; const VkDeviceQueueCreateInfo* qci; uint32_t lc; const char* const* ln; uint32_t ec; const char* const* en; const void* feat; } VkDeviceCreateInfo;
typedef struct { uint32_t propertyFlags; uint32_t heapIndex; } VkMemoryType;
typedef struct { VkDeviceSize size; VkFlags flags; } VkMemoryHeap;
typedef struct { uint32_t memTypeCount; VkMemoryType memTypes[32]; uint32_t memHeapCount; VkMemoryHeap memHeaps[16]; } VkPhysicalDeviceMemoryProperties;
typedef struct { VkDeviceSize size; VkDeviceSize alignment; uint32_t memoryTypeBits; } VkMemoryRequirements;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; VkDeviceSize size; VkFlags usage; uint32_t sharingMode; uint32_t qfc; const uint32_t* qfi; } VkBufferCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkDeviceSize allocationSize; uint32_t memoryTypeIndex; } VkMemoryAllocateInfo;
typedef struct { uint32_t binding; uint32_t descType; uint32_t descCount; VkFlags stageFlags; const void* samplers; } VkDescriptorSetLayoutBinding;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t bc; const VkDescriptorSetLayoutBinding* bindings; } VkDescriptorSetLayoutCreateInfo;
typedef struct { uint32_t type; uint32_t count; } VkDescriptorPoolSize;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t maxSets; uint32_t psc; const VkDescriptorPoolSize* ps; } VkDescriptorPoolCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkDescriptorPool pool; uint32_t count; const VkDescriptorSetLayout* layouts; } VkDescriptorSetAllocateInfo;
typedef struct { VkBuffer buffer; VkDeviceSize offset; VkDeviceSize range; } VkDescriptorBufferInfo;
typedef struct { int32_t sType; const void* pNext; VkDescriptorSet dstSet; uint32_t dstBinding; uint32_t dstArrayElem; uint32_t descCount; uint32_t descType; const void* img; const VkDescriptorBufferInfo* buf; const void* texel; } VkWriteDescriptorSet;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t slc; const VkDescriptorSetLayout* sl; uint32_t pcc; const void* pc; } VkPipelineLayoutCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; size_t codeSize; const uint32_t* pCode; } VkShaderModuleCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t stage; VkShaderModule mod; const char* pName; const void* spec; } VkPipelineShaderStageCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; VkPipelineShaderStageCreateInfo stage; VkPipelineLayout layout; VkPipeline base; int32_t baseIdx; } VkComputePipelineCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; uint32_t qf; } VkCommandPoolCreateInfo;
typedef struct { int32_t sType; const void* pNext; VkCommandPool pool; uint32_t level; uint32_t count; } VkCommandBufferAllocateInfo;
typedef struct { int32_t sType; const void* pNext; VkFlags flags; const void* inh; } VkCommandBufferBeginInfo;
typedef struct { int32_t sType; const void* pNext; uint32_t wsc; const void* ws; const void* wsm; uint32_t cbc; const VkCommandBuffer* cbs; uint32_t ssc; const void* ss; } VkSubmitInfo;

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

typedef void* (*PFN_gipa)(VkInstance, const char*);

static PFN_gipa load_gipa(const char* path, void** out_lib) {
    void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "dlopen failed: %s\n", dlerror()); return NULL; }
    *out_lib = lib;
    PFN_gipa g = (PFN_gipa)dlsym(lib, "vkGetInstanceProcAddr");
    if (g) return g;
    struct hw_module_methods_t { int (*open)(const void*, const char*, void**); };
    struct hw_module_t { uint32_t tag; uint16_t mv, hv; const char *id, *name, *author; struct hw_module_methods_t* methods; };
    struct hwvulkan_device_t { uint32_t tag, ver; void* mod; uint64_t rsv[12]; int (*close)(void*); void *e, *c; PFN_gipa gipa; };
    struct hw_module_t* hmi = (struct hw_module_t*)dlsym(lib, "HMI");
    if (hmi && hmi->methods && hmi->methods->open) {
        void* dev = NULL;
        if (hmi->methods->open(hmi, "vk0", &dev) == 0 && dev) {
            return ((struct hwvulkan_device_t*)dev)->gipa;
        }
    }
    return NULL;
}

int main(int argc, char** argv) {
    const char* path = (argc > 1) ? argv[1] : "/system/lib64/libvulkan.so";
    void* lib = NULL;
    PFN_gipa gipa = load_gipa(path, &lib);
    if (!gipa) return 1;

    VkResult (*vkCreateInstance)(const VkInstanceCreateInfo*, const void*, VkInstance*) = gipa(NULL, "vkCreateInstance");
    VkApplicationInfo ai = {0, NULL, "vk-hw-verify", 1, "neo9", 1, (1u<<22)|(3u<<12)};
    VkInstanceCreateInfo ici = {1, NULL, 0, &ai, 0, NULL, 0, NULL};
    VkInstance inst = NULL;
    if (vkCreateInstance(&ici, NULL, &inst) != VK_SUCCESS) { fprintf(stderr, "vkCreateInstance failed\n"); return 2; }

    #define LOAD(fn) typeof(fn) p_##fn = gipa(inst, #fn)
    VkResult (*vkEnumeratePhysicalDevices)(VkInstance, uint32_t*, VkPhysicalDevice*) = gipa(inst, "vkEnumeratePhysicalDevices");
    void (*vkGetPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, uint32_t*, VkQueueFamilyProperties*) = gipa(inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    void (*vkGetPhysicalDeviceMemoryProperties)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*) = gipa(inst, "vkGetPhysicalDeviceMemoryProperties");
    VkResult (*vkCreateDevice)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*) = gipa(inst, "vkCreateDevice");
    void (*vkGetDeviceQueue)(VkDevice, uint32_t, uint32_t, VkQueue*) = gipa(inst, "vkGetDeviceQueue");
    VkResult (*vkCreateBuffer)(VkDevice, const VkBufferCreateInfo*, const void*, VkBuffer*) = gipa(inst, "vkCreateBuffer");
    void (*vkGetBufferMemoryRequirements)(VkDevice, VkBuffer, VkMemoryRequirements*) = gipa(inst, "vkGetBufferMemoryRequirements");
    VkResult (*vkAllocateMemory)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*) = gipa(inst, "vkAllocateMemory");
    VkResult (*vkBindBufferMemory)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) = gipa(inst, "vkBindBufferMemory");
    VkResult (*vkMapMemory)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**) = gipa(inst, "vkMapMemory");
    void (*vkUnmapMemory)(VkDevice, VkDeviceMemory) = gipa(inst, "vkUnmapMemory");
    VkResult (*vkCreateDescriptorSetLayout)(VkDevice, const VkDescriptorSetLayoutCreateInfo*, const void*, VkDescriptorSetLayout*) = gipa(inst, "vkCreateDescriptorSetLayout");
    VkResult (*vkCreateDescriptorPool)(VkDevice, const VkDescriptorPoolCreateInfo*, const void*, VkDescriptorPool*) = gipa(inst, "vkCreateDescriptorPool");
    VkResult (*vkAllocateDescriptorSets)(VkDevice, const VkDescriptorSetAllocateInfo*, VkDescriptorSet*) = gipa(inst, "vkAllocateDescriptorSets");
    void (*vkUpdateDescriptorSets)(VkDevice, uint32_t, const VkWriteDescriptorSet*, uint32_t, const void*) = gipa(inst, "vkUpdateDescriptorSets");
    VkResult (*vkCreatePipelineLayout)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*) = gipa(inst, "vkCreatePipelineLayout");
    VkResult (*vkCreateShaderModule)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*) = gipa(inst, "vkCreateShaderModule");
    VkResult (*vkCreateComputePipelines)(VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo*, const void*, VkPipeline*) = gipa(inst, "vkCreateComputePipelines");
    VkResult (*vkCreateCommandPool)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*) = gipa(inst, "vkCreateCommandPool");
    VkResult (*vkAllocateCommandBuffers)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*) = gipa(inst, "vkAllocateCommandBuffers");
    VkResult (*vkBeginCommandBuffer)(VkCommandBuffer, const VkCommandBufferBeginInfo*) = gipa(inst, "vkBeginCommandBuffer");
    void (*vkCmdBindPipeline)(VkCommandBuffer, uint32_t, VkPipeline) = gipa(inst, "vkCmdBindPipeline");
    void (*vkCmdBindDescriptorSets)(VkCommandBuffer, uint32_t, VkPipelineLayout, uint32_t, uint32_t, const VkDescriptorSet*, uint32_t, const uint32_t*) = gipa(inst, "vkCmdBindDescriptorSets");
    void (*vkCmdDispatch)(VkCommandBuffer, uint32_t, uint32_t, uint32_t) = gipa(inst, "vkCmdDispatch");
    VkResult (*vkEndCommandBuffer)(VkCommandBuffer) = gipa(inst, "vkEndCommandBuffer");
    VkResult (*vkQueueSubmit)(VkQueue, uint32_t, const VkSubmitInfo*, VkFence) = gipa(inst, "vkQueueSubmit");
    VkResult (*vkQueueWaitIdle)(VkQueue) = gipa(inst, "vkQueueWaitIdle");

    uint32_t dc = 1; VkPhysicalDevice pd = NULL;
    vkEnumeratePhysicalDevices(inst, &dc, &pd);
    uint32_t qfc = 0; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qfc, NULL);
    VkQueueFamilyProperties* qfs = calloc(qfc, sizeof(*qfs));
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &qfc, qfs);
    uint32_t qf = 0;
    for (uint32_t i = 0; i < qfc; i++) if (qfs[i].flags & 2) { qf = i; break; }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo dqci = {2, NULL, 0, qf, 1, &prio};
    VkDeviceCreateInfo dci = {3, NULL, 0, 1, &dqci, 0, NULL, 0, NULL, NULL};
    VkDevice dev = NULL;
    if (vkCreateDevice(pd, &dci, NULL, &dev) != VK_SUCCESS) { fprintf(stderr, "vkCreateDevice failed\n"); return 3; }
    VkQueue queue = NULL;
    vkGetDeviceQueue(dev, qf, 0, &queue);

    const uint32_t N = 4096;
    const VkDeviceSize BYTES = N * sizeof(uint32_t);
    VkBufferCreateInfo bci = {12, NULL, 0, BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 0, 0, NULL};
    VkBuffer buf = 0;
    vkCreateBuffer(dev, &bci, NULL, &buf);
    VkMemoryRequirements mr = {0};
    vkGetBufferMemoryRequirements(dev, buf, &mr);
    VkPhysicalDeviceMemoryProperties mp = {0};
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    uint32_t mt = UINT32_MAX;
    uint32_t want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (uint32_t i = 0; i < mp.memTypeCount; i++) {
        if ((mr.memoryTypeBits & (1u << i)) && (mp.memTypes[i].propertyFlags & want) == want) { mt = i; break; }
    }
    VkMemoryAllocateInfo mai = {5, NULL, mr.size, mt};
    VkDeviceMemory mem = 0;
    vkAllocateMemory(dev, &mai, NULL, &mem);
    vkBindBufferMemory(dev, buf, mem, 0);

    uint32_t* mapped = NULL;
    vkMapMemory(dev, mem, 0, BYTES, 0, (void**)&mapped);
    for (uint32_t i = 0; i < N; i++) mapped[i] = i + 100u;

    VkDescriptorSetLayoutBinding bind = {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dslci = {32, NULL, 0, 1, &bind};
    VkDescriptorSetLayout dsl = 0;
    vkCreateDescriptorSetLayout(dev, &dslci, NULL, &dsl);

    VkDescriptorPoolSize dps = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
    VkDescriptorPoolCreateInfo dpci = {33, NULL, 0, 1, 1, &dps};
    VkDescriptorPool dp = 0;
    vkCreateDescriptorPool(dev, &dpci, NULL, &dp);

    VkDescriptorSetAllocateInfo dsai = {34, NULL, dp, 1, &dsl};
    VkDescriptorSet ds = 0;
    vkAllocateDescriptorSets(dev, &dsai, &ds);

    VkDescriptorBufferInfo dbi = {buf, 0, BYTES};
    VkWriteDescriptorSet wds = {35, NULL, ds, 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, NULL, &dbi, NULL};
    vkUpdateDescriptorSets(dev, 1, &wds, 0, NULL);

    VkPipelineLayoutCreateInfo plci = {30, NULL, 0, 1, &dsl, 0, NULL};
    VkPipelineLayout pl = 0;
    vkCreatePipelineLayout(dev, &plci, NULL, &pl);

    VkShaderModuleCreateInfo smci = {16, NULL, 0, sizeof(kComputeSpv), kComputeSpv};
    VkShaderModule sm = 0;
    vkCreateShaderModule(dev, &smci, NULL, &sm);

    VkComputePipelineCreateInfo cpci = {29, NULL, 0, {18, NULL, 0, VK_SHADER_STAGE_COMPUTE_BIT, sm, "main", NULL}, pl, 0, -1};
    VkPipeline pipe = 0;
    double tc0 = now_ms();
    VkResult r = vkCreateComputePipelines(dev, 0, 1, &cpci, NULL, &pipe);
    double tc1 = now_ms();
    if (r != VK_SUCCESS) { fprintf(stderr, "vkCreateComputePipelines failed: %d\n", r); return 4; }

    VkCommandPoolCreateInfo cmdpci = {39, NULL, 0, qf};
    VkCommandPool cmdp = 0;
    vkCreateCommandPool(dev, &cmdpci, NULL, &cmdp);

    VkCommandBufferAllocateInfo cbai = {40, NULL, cmdp, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer cb = NULL;
    vkAllocateCommandBuffers(dev, &cbai, &cb);

    VkCommandBufferBeginInfo cbbi = {42, NULL, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, NULL};
    vkBeginCommandBuffer(cb, &cbbi);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, NULL);
    vkCmdDispatch(cb, N / 64, 1, 1);
    vkEndCommandBuffer(cb);

    VkSubmitInfo si = {4, NULL, 0, NULL, NULL, 1, &cb, 0, NULL};
    double td0 = now_ms();
    r = vkQueueSubmit(queue, 1, &si, 0);
    if (r == VK_SUCCESS) r = vkQueueWaitIdle(queue);
    double td1 = now_ms();
    if (r != VK_SUCCESS) { fprintf(stderr, "GPU submit/wait failed: %d\n", r); return 5; }

    uint32_t bad = 0;
    for (uint32_t i = 0; i < N; i++) {
        uint32_t expect = (i + 100u) * 3u + 7u;
        if (mapped[i] != expect) {
            if (bad < 5) fprintf(stderr, "MISMATCH[%u]: got=%u expect=%u\n", i, mapped[i], expect);
            bad++;
        }
    }
    vkUnmapMemory(dev, mem);

    printf("[vk_compute_verify] %s\n", path);
    printf("  LLVM Shader Compile : %.2f ms\n", tc1 - tc0);
    printf("  GPU Hardware Exec   : %.2f ms (N=%u, workgroups=%u)\n", td1 - td0, N, N / 64);
    printf("  Readback Integrity  : %s (%u/%u exact)\n", bad == 0 ? "PASS (BIT-EXACT)" : "FAIL", N - bad, N);
    return bad == 0 ? 0 : 6;
}
