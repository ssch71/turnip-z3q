// hwuirepl.c — AOSP HWUI VulkanManager::setupDevice()를 그대로 재현 (+ 실패 시 범인 찾기)
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 ssch71
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *kEnable[] = {
    "VK_KHR_bind_memory2", "VK_KHR_dedicated_allocation", "VK_KHR_external_memory_capabilities",
    "VK_KHR_external_memory", "VK_KHR_get_memory_requirements2",
    "VK_KHR_get_physical_device_properties2", "VK_KHR_maintenance1", "VK_KHR_maintenance2",
    "VK_KHR_maintenance3", "VK_KHR_sampler_ycbcr_conversion", "VK_KHR_surface",
    "VK_KHR_swapchain", "VK_EXT_blend_operation_advanced", "VK_KHR_image_format_list",
    "VK_EXT_image_drm_format_modifier", "VK_ANDROID_external_memory_android_hardware_buffer",
    "VK_EXT_queue_family_foreign", "VK_KHR_external_semaphore_fd", "VK_KHR_android_surface",
    "VK_EXT_global_priority", "VK_EXT_global_priority_query", "VK_KHR_global_priority",
    "VK_EXT_device_fault",
};

static int allowed(const char *n)
{
    for (size_t i = 0; i < sizeof(kEnable) / sizeof(*kEnable); i++)
        if (!strcmp(kEnable[i], n)) return 1;
    return 0;
}

static int has(const char **l, uint32_t n, const char *e)
{
    for (uint32_t i = 0; i < n; i++) if (!strcmp(l[i], e)) return 1;
    return 0;
}

static VkInstance inst;
static VkPhysicalDevice pd;
static const char *dext[64];
static uint32_t n_dext;

static VkResult make_device(int skip_ext, int no_gpq, int prio, int verbose)
{
    const char *ext[64];
    uint32_t ne = 0;
    for (uint32_t i = 0; i < n_dext; i++) if ((int)i != skip_ext) ext[ne++] = dext[i];

    VkPhysicalDeviceFeatures2 f = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
    void **tail = &f.pNext;
    VkPhysicalDeviceBlendOperationAdvancedFeaturesEXT blend = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BLEND_OPERATION_ADVANCED_FEATURES_EXT };
    VkPhysicalDeviceSamplerYcbcrConversionFeatures ycbcr = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES };
    VkPhysicalDeviceFaultFeaturesEXT fault = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT };
    VkPhysicalDeviceGlobalPriorityQueryFeaturesEXT gpq = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GLOBAL_PRIORITY_QUERY_FEATURES_EXT };
    if (has(ext, ne, "VK_EXT_blend_operation_advanced")) { *tail = &blend; tail = &blend.pNext; }
    *tail = &ycbcr; tail = &ycbcr.pNext;
    if (has(ext, ne, "VK_EXT_device_fault")) { *tail = &fault; tail = &fault.pNext; }
    if (!no_gpq) { *tail = &gpq; tail = &gpq.pNext; }
    vkGetPhysicalDeviceFeatures2(pd, &f);
    f.features.robustBufferAccess = VK_FALSE;

    float qp[2] = { 0.0f, 0.0f };
    VkDeviceQueueGlobalPriorityCreateInfoEXT gp = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_GLOBAL_PRIORITY_CREATE_INFO_EXT,
        .globalPriority = VK_QUEUE_GLOBAL_PRIORITY_HIGH_EXT };
    VkDeviceQueueCreateInfo q = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .pNext = prio ? &gp : NULL, .queueFamilyIndex = 0, .queueCount = 2,
        .pQueuePriorities = qp };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &q,
        .enabledExtensionCount = ne, .ppEnabledExtensionNames = ext };
    VkDevice dev;
    VkResult r = vkCreateDevice(pd, &dci, NULL, &dev);
    if (!r) vkDestroyDevice(dev, NULL);
    if (verbose) printf("  vkCreateDevice = %d\n", r);
    return r;
}

int main(int argc, char **argv)
{
    int prio = argc > 1 && !strcmp(argv[1], "high");

    uint32_t n = 0;
    vkEnumerateInstanceExtensionProperties(NULL, &n, NULL);
    VkExtensionProperties *ie = calloc(n, sizeof(*ie));
    vkEnumerateInstanceExtensionProperties(NULL, &n, ie);
    const char *iext[32];
    uint32_t ni = 0;
    for (uint32_t i = 0; i < n && ni < 32; i++)
        if (allowed(ie[i].extensionName)) iext[ni++] = ie[i].extensionName;
    printf("instance ext (%u):", ni);
    for (uint32_t i = 0; i < ni; i++) printf(" %s", iext[i]);
    puts("");

    VkApplicationInfo ai = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "android framework", .pEngineName = "android framework",
        .apiVersion = VK_MAKE_VERSION(1, 1, 0) };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &ai, .enabledExtensionCount = ni, .ppEnabledExtensionNames = iext };
    VkResult r = vkCreateInstance(&ici, NULL, &inst);
    printf("vkCreateInstance = %d\n", r);
    if (r) return 1;

    n = 1;
    vkEnumeratePhysicalDevices(inst, &n, &pd);
    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(pd, &p);
    printf("GPU: %s\n", p.deviceName);

    VkQueueFamilyGlobalPriorityPropertiesEXT qgp = {
        .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_GLOBAL_PRIORITY_PROPERTIES_EXT };
    VkQueueFamilyProperties2 qf = { .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2,
        .pNext = &qgp };
    uint32_t nq = 1;
    vkGetPhysicalDeviceQueueFamilyProperties2(pd, &nq, &qf);
    printf("family0 flags=0x%x queueCount=%u priorityCount=%u\n",
           qf.queueFamilyProperties.queueFlags, qf.queueFamilyProperties.queueCount,
           qgp.priorityCount);

    vkEnumerateDeviceExtensionProperties(pd, NULL, &n, NULL);
    VkExtensionProperties *de = calloc(n, sizeof(*de));
    vkEnumerateDeviceExtensionProperties(pd, NULL, &n, de);
    for (uint32_t i = 0; i < n && n_dext < 64; i++)
        if (allowed(de[i].extensionName)) dext[n_dext++] = de[i].extensionName;
    printf("device ext (%u):\n", n_dext);
    for (uint32_t i = 0; i < n_dext; i++) printf("  [%u] %s\n", i, dext[i]);

    printf("\n[HWUI as-is] prio=%s\n", prio ? "HIGH" : "none");
    r = make_device(-1, 0, prio, 1);
    if (r == VK_SUCCESS) { puts("=> not reproduced (success)"); return 0; }

    puts("\n[culprit search]");
    if (make_device(-1, 1, prio, 0) == VK_SUCCESS)
        puts("  OK without globalPriorityQuery struct <== CULPRIT");
    if (prio && make_device(-1, 0, 0, 0) == VK_SUCCESS)
        puts("  OK without global priority <== CULPRIT");
    for (uint32_t i = 0; i < n_dext; i++)
        if (make_device((int)i, 0, prio, 0) == VK_SUCCESS)
            printf("  OK without %s <== CULPRIT\n", dext[i]);
    vkDestroyInstance(inst, NULL);
    return 0;
}
