// devtest.c — HWUI(VulkanManager)처럼 vkCreateDevice를 해보고 실패하면 범인 확장을 찾아냄
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 ssch71
// 빌드(Termux): clang -O1 -o devtest devtest.c -lvulkan
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static VkInstance inst;
static VkPhysicalDevice pd;
static VkExtensionProperties *exts;
static uint32_t n_exts;

static VkResult try_device(const char **names, uint32_t n, int prio, int verbose)
{
    VkPhysicalDeviceProtectedMemoryFeatures prot = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROTECTED_MEMORY_FEATURES };
    VkPhysicalDeviceFeatures2 f2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &prot };
    vkGetPhysicalDeviceFeatures2(pd, &f2);
    f2.features.robustBufferAccess = VK_FALSE;

    float qp = 1.0f;
    VkDeviceQueueGlobalPriorityCreateInfoKHR gp = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_GLOBAL_PRIORITY_CREATE_INFO_KHR,
        .globalPriority = VK_QUEUE_GLOBAL_PRIORITY_HIGH_KHR };
    VkDeviceQueueCreateInfo q = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .pNext = prio ? &gp : NULL,
        .queueFamilyIndex = 0, .queueCount = 1, .pQueuePriorities = &qp };
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f2,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &q,
        .enabledExtensionCount = n, .ppEnabledExtensionNames = names };
    VkDevice dev;
    VkResult r = vkCreateDevice(pd, &dci, NULL, &dev);
    if (r == VK_SUCCESS) vkDestroyDevice(dev, NULL);
    if (verbose) printf("  -> vkCreateDevice = %d\n", r);
    return r;
}

static int has_ext(const char *name)
{
    for (uint32_t i = 0; i < n_exts; i++)
        if (!strcmp(exts[i].extensionName, name)) return 1;
    return 0;
}

int main(void)
{
    VkApplicationInfo ai = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "devtest", .apiVersion = VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &ai };
    VkResult r = vkCreateInstance(&ici, NULL, &inst);
    printf("vkCreateInstance = %d\n", r);
    if (r) return 1;

    uint32_t n = 1;
    vkEnumeratePhysicalDevices(inst, &n, &pd);
    if (!n) { puts("no GPU"); return 1; }
    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(pd, &p);
    printf("GPU: %s  API %u.%u.%u\n", p.deviceName, VK_VERSION_MAJOR(p.apiVersion),
           VK_VERSION_MINOR(p.apiVersion), VK_VERSION_PATCH(p.apiVersion));

    vkEnumerateDeviceExtensionProperties(pd, NULL, &n_exts, NULL);
    exts = calloc(n_exts, sizeof(*exts));
    vkEnumerateDeviceExtensionProperties(pd, NULL, &n_exts, exts);
    const char **all = calloc(n_exts, sizeof(char *));
    for (uint32_t i = 0; i < n_exts; i++) all[i] = exts[i].extensionName;
    printf("device extensions: %u\n", n_exts);
    for (uint32_t i = 0; i < n_exts; i++) printf("  %s\n", all[i]);

    int prio = has_ext("VK_KHR_global_priority") || has_ext("VK_EXT_global_priority");

    puts("\n[1] no ext, no priority");
    try_device(NULL, 0, 0, 1);
    puts("[2] no ext, global priority HIGH");
    if (prio) try_device(NULL, 0, 1, 1); else puts("  (global_priority unsupported, skip)");
    puts("[3] all ext + all features (HWUI style)");
    VkResult all_r = try_device(all, n_exts, prio, 1);

    if (all_r != VK_SUCCESS) {
        puts("\n[4] drop one at a time");
        const char **sub = calloc(n_exts, sizeof(char *));
        int found = 0;
        for (uint32_t skip = 0; skip < n_exts; skip++) {
            uint32_t k = 0;
            for (uint32_t i = 0; i < n_exts; i++) if (i != skip) sub[k++] = all[i];
            if (try_device(sub, k, prio, 0) == VK_SUCCESS) {
                printf("  CULPRIT: %s\n", all[skip]);
                found = 1;
            }
        }
        if (!found) {
            puts("  no single culprit -> testing each ext alone");
            for (uint32_t i = 0; i < n_exts; i++) {
                VkResult rr = try_device(&all[i], 1, prio, 0);
                if (rr != VK_SUCCESS) printf("  FAIL alone: %s (%d)\n", all[i], rr);
            }
        }
    }
    vkDestroyInstance(inst, NULL);
    return 0;
}
