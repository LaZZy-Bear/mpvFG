#pragma once
#include <vulkan/vulkan.h>
#include <pthread.h>
#include <android/log.h>
#include <stdint.h>
#include <stdio.h>

#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

extern _Atomic int g_lsfg_log;
static inline int lsfg_log_on(void) {
    int v = atomic_load(&g_lsfg_log);
    if (v >= 0) return v;
    int en = 0;
    FILE *cf = fopen("/sdcard/mpv/mpvfg.conf", "r");
    if (cf) {
        char ln[128u];
        while (fgets(ln, sizeof(ln), cf)) {
            int lv = 0;
            if (sscanf(ln, "log=%d", &lv) == 1) en = lv ? 1 : 0;
        }
        fclose(cf);
    }
    atomic_store(&g_lsfg_log, en);
    return en;
}

#define VLOG(...) do { \
    if (lsfg_log_on()) { \
        __android_log_print(ANDROID_LOG_INFO, "MPVFG_LAYER", __VA_ARGS__); \
        FILE *lf_ = fopen("/sdcard/mpv/mpvfg_log.txt", "a"); \
        if (lf_) { fprintf(lf_, "[mpvFG] "); fprintf(lf_, __VA_ARGS__); fprintf(lf_, "\n"); fclose(lf_); } \
    } \
} while (0)
#define VRED(...) do { \
    if (lsfg_log_on()) { \
        __android_log_print(ANDROID_LOG_ERROR, "MPVFG_LAYER", __VA_ARGS__); \
        FILE *lf_ = fopen("/sdcard/mpv/mpvfg_log.txt", "a"); \
        if (lf_) { fprintf(lf_, "[mpvFG ERR] "); fprintf(lf_, __VA_ARGS__); fprintf(lf_, "\n"); fclose(lf_); } \
    } \
} while (0)

#define VKA_DECL(f) PFN_##f f;

typedef struct {
    VkInstance inst;
    VkPhysicalDevice pd;
    VkDevice dev;
    VkQueue q;
    uint32_t qf;
    pthread_mutex_t qmu;
    VkDeviceSize ub_align;
    int display_timing;
    VkPhysicalDeviceMemoryProperties mem_props;
} vka_state_t;

typedef struct {
    VKA_DECL(vkGetInstanceProcAddr)
    VKA_DECL(vkGetDeviceProcAddr)
    VKA_DECL(vkCreateImage)
    VKA_DECL(vkDestroyImage)
    VKA_DECL(vkGetImageMemoryRequirements)
    VKA_DECL(vkAllocateMemory)
    VKA_DECL(vkFreeMemory)
    VKA_DECL(vkBindImageMemory)
    VKA_DECL(vkCreateImageView)
    VKA_DECL(vkDestroyImageView)
    VKA_DECL(vkCreateSampler)
    VKA_DECL(vkDestroySampler)
    VKA_DECL(vkCreateBuffer)
    VKA_DECL(vkDestroyBuffer)
    VKA_DECL(vkGetBufferMemoryRequirements)
    VKA_DECL(vkBindBufferMemory)
    VKA_DECL(vkMapMemory)
    VKA_DECL(vkCreateDescriptorSetLayout)
    VKA_DECL(vkCreatePipelineLayout)
    VKA_DECL(vkCreateShaderModule)
    VKA_DECL(vkDestroyShaderModule)
    VKA_DECL(vkCreateComputePipelines)
    VKA_DECL(vkAllocateDescriptorSets)
    VKA_DECL(vkUpdateDescriptorSets)
    VKA_DECL(vkCreateDescriptorPool)
    VKA_DECL(vkCreateCommandPool)
    VKA_DECL(vkAllocateCommandBuffers)
    VKA_DECL(vkResetCommandBuffer)
    VKA_DECL(vkBeginCommandBuffer)
    VKA_DECL(vkEndCommandBuffer)
    VKA_DECL(vkCmdPipelineBarrier)
    VKA_DECL(vkCmdBindPipeline)
    VKA_DECL(vkCmdBindDescriptorSets)
    VKA_DECL(vkCmdDispatch)
    VKA_DECL(vkCmdBlitImage)
    VKA_DECL(vkCmdClearColorImage)
    VKA_DECL(vkQueueSubmit)
    VKA_DECL(vkQueueWaitIdle)
    VKA_DECL(vkDeviceWaitIdle)
    VKA_DECL(vkCreateFence)
    VKA_DECL(vkDestroyFence)
    VKA_DECL(vkWaitForFences)
    VKA_DECL(vkResetFences)
    VKA_DECL(vkCreateSemaphore)
    VKA_DECL(vkDestroySemaphore)
    VKA_DECL(vkCreateSwapchainKHR)
    VKA_DECL(vkDestroySwapchainKHR)
    VKA_DECL(vkGetSwapchainImagesKHR)
    VKA_DECL(vkAcquireNextImageKHR)
    VKA_DECL(vkQueuePresentKHR)
    VKA_DECL(vkGetRefreshCycleDurationGOOGLE)
} vka_vk_t;

extern vka_state_t V;
extern vka_vk_t vk;

uint32_t vka_mem_type(uint32_t bits, VkMemoryPropertyFlags flags, VkMemoryPropertyFlags avoid);
void vka_img_barrier(VkCommandBuffer cb, VkImage img, VkImageAspectFlags aspect, VkImageLayout old_ly, VkImageLayout new_ly);
int vka_queue_idle(void);
