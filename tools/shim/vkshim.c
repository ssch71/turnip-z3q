// vkshim.c — 진짜 Turnip(vulkan.turnip.so) 앞에 끼워서 vkCreateDevice 입력/결과를 logcat에 덤프
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 ssch71
// logcat 태그: VKSHIM
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <vulkan/vulkan.h>

int __android_log_print(int prio, const char *tag, const char *fmt, ...);
#define LOG(...) __android_log_print(4, "VKSHIM", __VA_ARGS__)
#define REAL_DRIVER "/vendor/lib64/hw/vulkan.turnip.so"

struct hw_module_t;
struct hw_device_t;
struct hw_module_methods_t {
    int (*open)(const struct hw_module_t *module, const char *id, struct hw_device_t **device);
};
struct hw_module_t {
    uint32_t tag; uint16_t module_api_version; uint16_t hal_api_version;
    const char *id; const char *name; const char *author;
    struct hw_module_methods_t *methods; void *dso; uint64_t reserved[32 - 7];
};
struct hw_device_t {
    uint32_t tag; uint32_t version; struct hw_module_t *module;
    uint64_t reserved[12]; int (*close)(struct hw_device_t *device);
};
typedef struct {
    struct hw_device_t common;
    PFN_vkEnumerateInstanceExtensionProperties EnumerateInstanceExtensionProperties;
    PFN_vkCreateInstance CreateInstance;
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
} hwvulkan_device_t;
#define MAKE_TAG(A, B, C, D) (((A) << 24) | ((B) << 16) | ((C) << 8) | (D))

static struct hw_module_t *real_hmi;
static hwvulkan_device_t *real_dev;
static hwvulkan_device_t shim_dev;
static PFN_vkCreateDevice real_create_device;
static void *real_so;
static PFN_vkGetInstanceProcAddr real_gipa;

static int load_real(void)
{
    if (real_so) return 0;
    real_so = dlopen(REAL_DRIVER, RTLD_NOW | RTLD_LOCAL);
    if (!real_so) { LOG("dlopen(%s) failed: %s", REAL_DRIVER, dlerror()); return -1; }
    return 0;
}

static void dump_chain(const char *what, const void *pnext)
{
    const VkBaseInStructure *s = pnext;
    for (int i = 0; s && i < 64; s = s->pNext, i++)
        LOG("  %s pNext[%d] sType=%d", what, i, (int)s->sType);
}

static VKAPI_ATTR VkResult VKAPI_CALL
shim_CreateDevice(VkPhysicalDevice pd, const VkDeviceCreateInfo *ci,
                  const VkAllocationCallbacks *alloc, VkDevice *out)
{
    LOG("vkCreateDevice: flags=0x%x queueCreateInfoCount=%u extCount=%u pEnabledFeatures=%p",
        ci->flags, ci->queueCreateInfoCount, ci->enabledExtensionCount,
        (const void *)ci->pEnabledFeatures);
    dump_chain("device", ci->pNext);
    for (uint32_t i = 0; i < ci->queueCreateInfoCount; i++) {
        const VkDeviceQueueCreateInfo *q = &ci->pQueueCreateInfos[i];
        LOG(" queue[%u] family=%u count=%u flags=0x%x", i, q->queueFamilyIndex,
            q->queueCount, q->flags);
        for (uint32_t k = 0; k < q->queueCount && q->pQueuePriorities; k++)
            LOG("  queue[%u] priority[%u]=%f", i, k, q->pQueuePriorities[k]);
        const VkBaseInStructure *s = q->pNext;
        for (int j = 0; s && j < 16; s = s->pNext, j++) {
            LOG("  queue[%u] pNext[%d] sType=%d", i, j, (int)s->sType);
            if (s->sType == VK_STRUCTURE_TYPE_DEVICE_QUEUE_GLOBAL_PRIORITY_CREATE_INFO_KHR)
                LOG("   globalPriority=%d",
                    (int)((const VkDeviceQueueGlobalPriorityCreateInfoKHR *)s)->globalPriority);
        }
    }
    for (uint32_t i = 0; i < ci->enabledExtensionCount; i++)
        LOG(" ext[%u] %s", i, ci->ppEnabledExtensionNames[i]);
    VkResult r = real_create_device(pd, ci, alloc, out);
    LOG("vkCreateDevice RESULT = %d", (int)r);
    return r;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
shim_GetInstanceProcAddr(VkInstance inst, const char *name)
{
    PFN_vkVoidFunction f = real_gipa(inst, name);
    LOG("GIPA(%p, %s) -> %p", (void *)inst, name ? name : "(null)", (void *)f);
    if (name && !strcmp(name, "vkCreateDevice") && f) {
        real_create_device = (PFN_vkCreateDevice)f;
        return (PFN_vkVoidFunction)shim_CreateDevice;
    }
    if (name && !strcmp(name, "vkGetInstanceProcAddr"))
        return (PFN_vkVoidFunction)shim_GetInstanceProcAddr;
    return f;
}

static int shim_close(struct hw_device_t *d)
{
    (void)d;
    return real_dev->common.close(&real_dev->common);
}

static int shim_open(const struct hw_module_t *mod, const char *id, struct hw_device_t **out)
{
    if (!real_hmi) {
        if (load_real()) return -1;
        real_hmi = dlsym(real_so, "HMI");
        if (!real_hmi) { LOG("dlsym(HMI) failed"); return -1; }
    }
    struct hw_device_t *d = NULL;
    int ret = real_hmi->methods->open(real_hmi, id, &d);
    if (ret || !d) { LOG("real open failed: %d", ret); return ret ? ret : -1; }
    real_dev = (hwvulkan_device_t *)d;
    real_gipa = real_dev->GetInstanceProcAddr;
    shim_dev = *real_dev;
    shim_dev.common.module = (struct hw_module_t *)mod;
    shim_dev.common.close = shim_close;
    shim_dev.GetInstanceProcAddr = shim_GetInstanceProcAddr;
    *out = &shim_dev.common;
    LOG("shim loaded, forwarding to %s", REAL_DRIVER);
    return 0;
}

__attribute__((visibility("default"))) VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vk_icdGetInstanceProcAddr(VkInstance inst, const char *name)
{
    LOG("ICD vk_icdGetInstanceProcAddr(%s)", name ? name : "(null)");
    if (load_real()) return NULL;
    if (!real_gipa) real_gipa = (PFN_vkGetInstanceProcAddr)dlsym(real_so, "vk_icdGetInstanceProcAddr");
    if (!real_gipa) real_gipa = (PFN_vkGetInstanceProcAddr)dlsym(real_so, "vkGetInstanceProcAddr");
    return real_gipa ? shim_GetInstanceProcAddr(inst, name) : NULL;
}

__attribute__((visibility("default"))) VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vkGetInstanceProcAddr(VkInstance inst, const char *name)
{
    LOG("ICD vkGetInstanceProcAddr(%s)", name ? name : "(null)");
    return vk_icdGetInstanceProcAddr(inst, name);
}

__attribute__((visibility("default"))) VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vk_icdGetPhysicalDeviceProcAddr(VkInstance inst, const char *name)
{
    LOG("ICD vk_icdGetPhysicalDeviceProcAddr(%s)", name ? name : "(null)");
    if (load_real()) return NULL;
    PFN_vkGetInstanceProcAddr f = (PFN_vkGetInstanceProcAddr)dlsym(real_so, "vk_icdGetPhysicalDeviceProcAddr");
    if (name && !strcmp(name, "vkCreateDevice")) return shim_GetInstanceProcAddr(inst, name);
    return f ? f(inst, name) : NULL;
}

__attribute__((visibility("default"))) VKAPI_ATTR VkResult VKAPI_CALL
vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t *ver)
{
    LOG("ICD negotiate(%u)", ver ? *ver : 0);
    if (load_real()) return VK_ERROR_INCOMPATIBLE_DRIVER;
    VkResult (*f)(uint32_t *) =
        (VkResult (*)(uint32_t *))dlsym(real_so, "vk_icdNegotiateLoaderICDInterfaceVersion");
    return f ? f(ver) : VK_ERROR_INCOMPATIBLE_DRIVER;
}

static struct hw_module_methods_t shim_methods = { .open = shim_open };

__attribute__((visibility("default")))
struct hw_module_t HMI = {
    .tag = MAKE_TAG('H', 'W', 'M', 'T'),
    .module_api_version = 0x0001,
    .hal_api_version = 0x0100,
    .id = "vulkan",
    .name = "Turnip debug shim (ssch71)",
    .author = "ssch71",
    .methods = &shim_methods,
};
