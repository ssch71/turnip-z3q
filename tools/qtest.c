// qtest.c — 큐 패밀리 확인 + 큐 2개 요청 테스트 (HWUI AHB 업로드 큐 의심)
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 ssch71
#include <vulkan/vulkan.h>
#include <stdio.h>

static VkPhysicalDevice pd;

static void try_q(uint32_t fam, uint32_t count, int prio)
{
    float qp[2] = { 1.0f, 1.0f };
    VkDeviceQueueGlobalPriorityCreateInfoKHR gp = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_GLOBAL_PRIORITY_CREATE_INFO_KHR,
        .globalPriority = VK_QUEUE_GLOBAL_PRIORITY_HIGH_KHR };
    VkDeviceQueueCreateInfo q = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .pNext = prio ? &gp : NULL, .queueFamilyIndex = fam,
        .queueCount = count, .pQueuePriorities = qp };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &q };
    VkDevice dev;
    VkResult r = vkCreateDevice(pd, &dci, NULL, &dev);
    if (!r) vkDestroyDevice(dev, NULL);
    printf("  family %u, queueCount %u, prio %s -> %d\n", fam, count, prio ? "HIGH" : "none", r);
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

    VkQueueFamilyProperties qf[8];
    uint32_t nf = 8;
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &nf, qf);
    for (uint32_t i = 0; i < nf; i++)
        printf("family %u: flags 0x%x queueCount %u\n", i, qf[i].queueFlags, qf[i].queueCount);

    puts("\n[tests]");
    for (uint32_t i = 0; i < nf; i++) {
        try_q(i, 1, 0);
        try_q(i, 1, 1);
        try_q(i, 2, 0);
        try_q(i, 2, 1);
    }
    vkDestroyInstance(inst, NULL);
    return 0;
}
