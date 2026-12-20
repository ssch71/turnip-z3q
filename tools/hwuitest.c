// hwuitest.c — HWUI vkCreateDevice 조합 매트릭스 (확장 x 큐 개수 x priority x protected)
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 ssch71
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>

static VkPhysicalDevice pd;

static VkResult go(const char **ext, uint32_t ne, uint32_t qc, int prio, int prot)
{
    VkPhysicalDeviceProtectedMemoryFeatures pm = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROTECTED_MEMORY_FEATURES };
    VkPhysicalDeviceFeatures2 f2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &pm };
    vkGetPhysicalDeviceFeatures2(pd, &f2);
    f2.features.robustBufferAccess = VK_FALSE;
    if (!prot) pm.protectedMemory = VK_FALSE;

    float qp[2] = { 1.0f, 1.0f };
    VkDeviceQueueGlobalPriorityCreateInfoKHR gp = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_GLOBAL_PRIORITY_CREATE_INFO_KHR,
        .globalPriority = VK_QUEUE_GLOBAL_PRIORITY_HIGH_KHR };
    VkDeviceQueueCreateInfo q = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .pNext = prio ? &gp : NULL,
        .flags = prot ? VK_DEVICE_QUEUE_CREATE_PROTECTED_BIT : 0,
        .queueFamilyIndex = 0, .queueCount = qc, .pQueuePriorities = qp };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &f2, .queueCreateInfoCount = 1, .pQueueCreateInfos = &q,
        .enabledExtensionCount = ne, .ppEnabledExtensionNames = ext };
    VkDevice d;
    VkResult r = vkCreateDevice(pd, &dci, NULL, &d);
    if (!r) vkDestroyDevice(d, NULL);
    return r;
}

int main(void)
{
    VkApplicationInfo ai = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .apiVersion = VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &ai };
    VkInstance inst;
    if (vkCreateInstance(&ici, NULL, &inst)) return 1;
    uint32_t n = 1;
    vkEnumeratePhysicalDevices(inst, &n, &pd);

    VkPhysicalDeviceProtectedMemoryFeatures pm = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROTECTED_MEMORY_FEATURES };
    VkPhysicalDeviceFeatures2 f2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &pm };
    vkGetPhysicalDeviceFeatures2(pd, &f2);
    VkQueueFamilyProperties qf; uint32_t nf = 1;
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &nf, &qf);
    printf("protectedMemory=%u  family0 flags=0x%x queueCount=%u\n",
           pm.protectedMemory, qf.queueFlags, qf.queueCount);

    uint32_t ne = 0;
    vkEnumerateDeviceExtensionProperties(pd, NULL, &ne, NULL);
    VkExtensionProperties *e = calloc(ne, sizeof(*e));
    vkEnumerateDeviceExtensionProperties(pd, NULL, &ne, e);
    const char **all = calloc(ne, sizeof(char *));
    for (uint32_t i = 0; i < ne; i++) all[i] = e[i].extensionName;

    puts("ext  qc prio prot -> result");
    for (int ex = 0; ex < 2; ex++)
     for (uint32_t qc = 1; qc <= 2; qc++)
      for (int pr = 0; pr < 2; pr++)
       for (int pt = 0; pt < 2; pt++) {
           VkResult r = go(ex ? all : NULL, ex ? ne : 0, qc, pr, pt);
           printf("%-4s %2u %4d %4d -> %d%s\n", ex ? "all" : "none", qc, pr, pt, r,
                  r ? "   <== FAIL" : "");
       }
    vkDestroyInstance(inst, NULL);
    return 0;
}
