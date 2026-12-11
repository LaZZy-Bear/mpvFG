#include "vka.h"
#include "lsfg/lsfg.h"
#include "svp/svp_chain.h"
#include "vka_fg_pace.h"
#include <vulkan/vk_layer.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#if __has_include(<jni.h>)
#include <jni.h>
#else
#include <stdint.h>
typedef void JNIEnv;
typedef void* jclass;
typedef uint8_t jboolean;
typedef int32_t jint;
#define JNIEXPORT __attribute__((visibility("default")))
#define JNICALL
#endif

#define LAYER_NAME "VK_LAYER_LSFG_framegen"
#define LAYER_DESC "Lossless Scaling Frame Generation Layer for mpvRx"
#define MAX_SW_IMAGES 16
#define NFG_SLOTS 8
#define FIRST_IDX 0
#define SAFE_WAIT_NS 80000000ull

vka_state_t V;
vka_vk_t vk = {0};

static PFN_vkGetInstanceProcAddr g_next_gipa = NULL;
static PFN_vkGetDeviceProcAddr   g_next_gdpa = NULL;
static PFN_vkQueueSubmit         g_real_QueueSubmit = NULL;
static PFN_vkQueueWaitIdle       g_real_QueueWaitIdle = NULL;
static PFN_vkDeviceWaitIdle      g_real_DeviceWaitIdle = NULL;

static _Atomic int g_cfg_init = 0;
static _Atomic int g_on       = 1;
static _Atomic int g_mult     = 2;
static _Atomic int g_target   = 60;
static _Atomic int g_flow     = 70;
#include "lsfg_hotconf.h"
#include "sub_shield_spv.h"

static void ensure_settings(void) {
    int exp = 0;
    if (!atomic_compare_exchange_strong(&g_cfg_init, &exp, 1)) return;
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&V.qmu, &attr);
    pthread_mutexattr_destroy(&attr);

    const char *e;
    if ((e = getenv("DM_LSFG")))        atomic_store(&g_on, atoi(e));
    if ((e = getenv("DM_LSFG_MULT")))   atomic_store(&g_mult, atoi(e));
    if ((e = getenv("DM_LSFG_TARGET"))) atomic_store(&g_target, atoi(e));
    if ((e = getenv("DM_LSFG_FLOW")))   atomic_store(&g_flow, atoi(e));
    VLOG("init settings: on=%d, mult=%d, target=%d, flow=%d%%",
         atomic_load(&g_on), atomic_load(&g_mult), atomic_load(&g_target), atomic_load(&g_flow));
}

JNIEXPORT void JNICALL
Java_is_xyz_mpv_MPVLib_setLsfgConfig(JNIEnv *env, jclass clazz, jboolean on, jint mult, jint target, jint flow) {
    (void)env; (void)clazz;
    ensure_settings();
    atomic_store(&g_on, on ? 1 : 0);
    atomic_store(&g_mult, mult < 2 ? 2 : (mult > 4 ? 4 : mult));
    atomic_store(&g_target, target < 0 ? 0 : target);
    atomic_store(&g_flow, flow < 20 ? 20 : (flow > 100 ? 100 : flow));
}

static double mono_s(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

uint32_t vka_mem_type(uint32_t bits, VkMemoryPropertyFlags flags, VkMemoryPropertyFlags avoid) {
    for (uint32_t i = 0; i < V.mem_props.memoryTypeCount; i++) {
        if ((bits & (1u << i)) &&
            (V.mem_props.memoryTypes[i].propertyFlags & flags) == flags &&
            !(V.mem_props.memoryTypes[i].propertyFlags & avoid)) return i;
    }
    for (uint32_t i = 0; i < V.mem_props.memoryTypeCount; i++) {
        if ((bits & (1u << i)) && (V.mem_props.memoryTypes[i].propertyFlags & flags) == flags) return i;
    }
    return UINT32_MAX;
}

void vka_img_barrier(VkCommandBuffer cb, VkImage img, VkImageAspectFlags aspect, VkImageLayout old_ly, VkImageLayout new_ly) {
    VkImageMemoryBarrier b = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT,
        .dstAccessMask = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT,
        .oldLayout = old_ly, .newLayout = new_ly,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = img, .subresourceRange = { aspect, 0, 1, 0, 1 }
    };
    vk.vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &b);
}

int vka_queue_idle(void) {
    if (!V.dev || !V.q || !g_real_QueueWaitIdle) return 0;
    pthread_mutex_lock(&V.qmu);
    VkResult r = g_real_QueueWaitIdle(V.q);
    pthread_mutex_unlock(&V.qmu);
    return r == VK_SUCCESS;
}
static struct {
    VkSwapchainKHR swap; VkExtent2D ext; VkExtent2D chain_ext; VkFormat fmt;
    uint32_t nimg; VkImage imgs[MAX_SW_IMAGES];
    VkSemaphore img_done_sem[MAX_SW_IMAGES];
    uint64_t refresh_ns;
    int dll_state; lsfg_modules mods; svp_chain *chain;
    int active_flow; int active_scale; VkExtent2D active_sw_ext; int logged_first_gen; int err_logs;
    VkImage orig_img[2u]; VkDeviceMemory orig_mem[2u]; VkImageView orig_view[2u];
    VkImage comp_img; VkDeviceMemory comp_mem; VkImageView comp_view;
    VkSampler sh_samp_lin, sh_samp_near;
    VkDescriptorPool sh_pool; VkDescriptorSetLayout sh_dsl; VkPipelineLayout sh_pl; VkPipeline sh_pipe;
    VkDescriptorSet sh_sets[LSFG_MAX_GENERATIONS][2u];
    VkImage out_img[LSFG_MAX_GENERATIONS];
    VkDeviceMemory out_mem[LSFG_MAX_GENERATIONS];
    VkImageView out_view[LSFG_MAX_GENERATIONS];
    VkImage hold_orig_img; VkDeviceMemory hold_orig_mem;
    VkCommandPool pool;
    struct { VkCommandBuffer cb; VkFence fence; VkSemaphore acq_sem; } slot[NFG_SLOTS];
    uint32_t slot_idx;
    lsfg_pacer pacer; uint64_t frame_count; uint32_t warm_streak;
    size_t prev_ng; double last_present_s;
    double stat_t0; uint32_t stat_in; uint32_t stat_out;
} G;

static int alloc_tex_2d(VkExtent2D ext, VkFormat fmt, VkImageUsageFlags usage, VkImage *out_im, VkDeviceMemory *out_mem, VkImageView *out_view) {
    VkImageCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
        .format = fmt, .extent = { ext.width, ext.height, 1 }, .mipLevels = 1, .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage
    };
    if (vk.vkCreateImage(V.dev, &ci, NULL, out_im) != VK_SUCCESS) return 0;
    VkMemoryRequirements mr = {0};
    vk.vkGetImageMemoryRequirements(V.dev, *out_im, &mr);
    uint32_t mt = vka_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    if (mt == UINT32_MAX) return 0;
    VkMemoryAllocateInfo ai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = mt };
    if (vk.vkAllocateMemory(V.dev, &ai, NULL, out_mem) != VK_SUCCESS) return 0;
    if (vk.vkBindImageMemory(V.dev, *out_im, *out_mem, 0) != VK_SUCCESS) return 0;
    if (out_view) {
        VkImageViewCreateInfo vi = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = *out_im,
            .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = fmt,
            .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 }
        };
        if (vk.vkCreateImageView(V.dev, &vi, NULL, out_view) != VK_SUCCESS) return 0;
    }
    return 1;
}

static void free_img_sems(void) {
    if (!V.dev) return;
    for (int i = 0; i < MAX_SW_IMAGES; i++) {
        if (G.img_done_sem[i]) {
            vk.vkDestroySemaphore(V.dev, G.img_done_sem[i], NULL);
            G.img_done_sem[i] = VK_NULL_HANDLE;
        }
    }
}


typedef struct {
    int32_t shield_mode;
    int32_t use_fsr;
    float   sharp;
} SubShieldPush;

static struct {
    PFN_vkDestroyPipeline DestroyPipeline;
    PFN_vkDestroyPipelineLayout DestroyPipelineLayout;
    PFN_vkDestroyDescriptorSetLayout DestroyDescriptorSetLayout;
    PFN_vkDestroyDescriptorPool DestroyDescriptorPool;
    PFN_vkCmdPushConstants CmdPushConstants;
    int ready;
} sh_fn;

static int load_sh_fns(void) {
    if (sh_fn.ready) return sh_fn.ready > 0;
    sh_fn.DestroyPipeline = (PFN_vkDestroyPipeline)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyPipeline");
    sh_fn.DestroyPipelineLayout = (PFN_vkDestroyPipelineLayout)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyPipelineLayout");
    sh_fn.DestroyDescriptorSetLayout = (PFN_vkDestroyDescriptorSetLayout)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyDescriptorSetLayout");
    sh_fn.DestroyDescriptorPool = (PFN_vkDestroyDescriptorPool)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyDescriptorPool");
    sh_fn.CmdPushConstants = (PFN_vkCmdPushConstants)vk.vkGetDeviceProcAddr(V.dev, "vkCmdPushConstants");
    sh_fn.ready = (sh_fn.DestroyPipeline && sh_fn.DestroyPipelineLayout && sh_fn.DestroyDescriptorSetLayout &&
                   sh_fn.DestroyDescriptorPool && sh_fn.CmdPushConstants) ? 1 : -1;
    return sh_fn.ready > 0;
}

static void free_sub_shield(void) {
    if (!V.dev) return;
    load_sh_fns();
    if (G.sh_pipe && sh_fn.DestroyPipeline) { sh_fn.DestroyPipeline(V.dev, G.sh_pipe, NULL); G.sh_pipe = VK_NULL_HANDLE; }
    if (G.sh_pl && sh_fn.DestroyPipelineLayout) { sh_fn.DestroyPipelineLayout(V.dev, G.sh_pl, NULL); G.sh_pl = VK_NULL_HANDLE; }
    if (G.sh_dsl && sh_fn.DestroyDescriptorSetLayout) { sh_fn.DestroyDescriptorSetLayout(V.dev, G.sh_dsl, NULL); G.sh_dsl = VK_NULL_HANDLE; }
    if (G.sh_pool && sh_fn.DestroyDescriptorPool) { sh_fn.DestroyDescriptorPool(V.dev, G.sh_pool, NULL); G.sh_pool = VK_NULL_HANDLE; }
    if (G.sh_samp_lin) { vk.vkDestroySampler(V.dev, G.sh_samp_lin, NULL); G.sh_samp_lin = VK_NULL_HANDLE; }
    if (G.sh_samp_near) { vk.vkDestroySampler(V.dev, G.sh_samp_near, NULL); G.sh_samp_near = VK_NULL_HANDLE; }
    for (uint32_t i = 0u; i < 2u; i++) {
        if (G.orig_view[i]) { vk.vkDestroyImageView(V.dev, G.orig_view[i], NULL); G.orig_view[i] = VK_NULL_HANDLE; }
        if (G.orig_img[i])  { vk.vkDestroyImage(V.dev, G.orig_img[i], NULL); G.orig_img[i] = VK_NULL_HANDLE; }
        if (G.orig_mem[i])  { vk.vkFreeMemory(V.dev, G.orig_mem[i], NULL); G.orig_mem[i] = VK_NULL_HANDLE; }
    }
    if (G.comp_view) { vk.vkDestroyImageView(V.dev, G.comp_view, NULL); G.comp_view = VK_NULL_HANDLE; }
    if (G.comp_img)  { vk.vkDestroyImage(V.dev, G.comp_img, NULL); G.comp_img = VK_NULL_HANDLE; }
    if (G.comp_mem)  { vk.vkFreeMemory(V.dev, G.comp_mem, NULL); G.comp_mem = VK_NULL_HANDLE; }
}

static int init_sub_shield(VkExtent2D ext) {
    if (!load_sh_fns()) return 0;
    for (uint32_t i = 0u; i < 2u; i++) {
        if (!alloc_tex_2d(ext, VK_FORMAT_R8G8B8A8_UNORM,
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                &G.orig_img[i], &G.orig_mem[i], &G.orig_view[i])) return 0;
    }
    if (!alloc_tex_2d(ext, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            &G.comp_img, &G.comp_mem, &G.comp_view)) return 0;

    VkSamplerCreateInfo slin = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
    };
    VkSamplerCreateInfo snear = slin;
    snear.magFilter = VK_FILTER_NEAREST; snear.minFilter = VK_FILTER_NEAREST;
    if (vk.vkCreateSampler(V.dev, &slin, NULL, &G.sh_samp_lin) != VK_SUCCESS) return 0;
    if (vk.vkCreateSampler(V.dev, &snear, NULL, &G.sh_samp_near) != VK_SUCCESS) return 0;

    VkDescriptorPoolSize ps[3u] = {
        { VK_DESCRIPTOR_TYPE_SAMPLER, 16u },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 24u },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 8u }
    };
    VkDescriptorPoolCreateInfo dpi = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 8u, .poolSizeCount = 3u, .pPoolSizes = ps };
    if (vk.vkCreateDescriptorPool(V.dev, &dpi, NULL, &G.sh_pool) != VK_SUCCESS) return 0;

    VkDescriptorSetLayoutBinding bs[6u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    VkDescriptorSetLayoutCreateInfo dli = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 6u, .pBindings = bs };
    if (vk.vkCreateDescriptorSetLayout(V.dev, &dli, NULL, &G.sh_dsl) != VK_SUCCESS) return 0;

    VkPushConstantRange pcr = { .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0u, .size = sizeof(SubShieldPush) };
    VkPipelineLayoutCreateInfo pli = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1u, .pSetLayouts = &G.sh_dsl, .pushConstantRangeCount = 1u, .pPushConstantRanges = &pcr };
    if (vk.vkCreatePipelineLayout(V.dev, &pli, NULL, &G.sh_pl) != VK_SUCCESS) return 0;

    VkShaderModule sm = VK_NULL_HANDLE;
    VkShaderModuleCreateInfo smi = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof(k_sub_shield_spv), .pCode = k_sub_shield_spv };
    if (vk.vkCreateShaderModule(V.dev, &smi, NULL, &sm) != VK_SUCCESS) return 0;
    VkComputePipelineCreateInfo cpi = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main" },
        .layout = G.sh_pl
    };
    VkResult pr = vk.vkCreateComputePipelines(V.dev, VK_NULL_HANDLE, 1u, &cpi, NULL, &G.sh_pipe);
    vk.vkDestroyShaderModule(V.dev, sm, NULL);
    if (pr != VK_SUCCESS) return 0;

    for (uint32_t g = 0u; g < LSFG_MAX_GENERATIONS; g++) {
        for (uint32_t c = 0u; c < 2u; c++) {
            VkDescriptorSetAllocateInfo sai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = G.sh_pool, .descriptorSetCount = 1u, .pSetLayouts = &G.sh_dsl };
            if (vk.vkAllocateDescriptorSets(V.dev, &sai, &G.sh_sets[g][c]) != VK_SUCCESS) return 0;
            VkDescriptorImageInfo ii[6u] = {
                { G.sh_samp_lin,  VK_NULL_HANDLE,      VK_IMAGE_LAYOUT_UNDEFINED },
                { G.sh_samp_near, VK_NULL_HANDLE,      VK_IMAGE_LAYOUT_UNDEFINED },
                { VK_NULL_HANDLE, G.out_view[g],       VK_IMAGE_LAYOUT_GENERAL },
                { VK_NULL_HANDLE, G.orig_view[1u - c], VK_IMAGE_LAYOUT_GENERAL },
                { VK_NULL_HANDLE, G.orig_view[c],      VK_IMAGE_LAYOUT_GENERAL },
                { VK_NULL_HANDLE, G.comp_view,         VK_IMAGE_LAYOUT_GENERAL }
            };
            VkWriteDescriptorSet ws[6u];
            for (uint32_t b = 0u; b < 6u; b++) {
                ws[b] = (VkWriteDescriptorSet){
                    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = G.sh_sets[g][c],
                    .dstBinding = b, .descriptorCount = 1u, .descriptorType = bs[b].descriptorType, .pImageInfo = &ii[b]
                };
            }
            vk.vkUpdateDescriptorSets(V.dev, 6u, ws, 0u, NULL);
        }
    }

    VkCommandBuffer cb = G.slot->cb;
    vk.vkResetCommandBuffer(cb, 0u);
    VkCommandBufferBeginInfo cbi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    vk.vkBeginCommandBuffer(cb, &cbi);
    VkClearColorValue zc = {0};
    VkImageSubresourceRange zr = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
    for (uint32_t i = 0u; i < 2u; i++) {
        vka_img_barrier(cb, G.orig_img[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
        vk.vkCmdClearColorImage(cb, G.orig_img[i], VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
    }
    vka_img_barrier(cb, G.comp_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
    vk.vkCmdClearColorImage(cb, G.comp_img, VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
    vk.vkEndCommandBuffer(cb);
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1u, .pCommandBuffers = &cb };
    pthread_mutex_lock(&V.qmu);
    vk.vkQueueSubmit(V.q, 1u, &si, VK_NULL_HANDLE);
    pthread_mutex_unlock(&V.qmu);
    vka_queue_idle();
    return 1;
}

static void run_sub_shield(VkCommandBuffer cb, size_t gen_idx, uint32_t cur_o, int shield_mode, int use_fsr, float sharp_val) {
    VkMemoryBarrier mb1 = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };
    vk.vkCmdPipelineBarrier(cb,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb1, 0u, NULL, 0u, NULL);

    SubShieldPush pc_data = {
        .shield_mode = (int32_t)shield_mode,
        .use_fsr     = (int32_t)use_fsr,
        .sharp       = sharp_val
    };
    vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, G.sh_pipe);
    vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, G.sh_pl, 0u, 1u, &G.sh_sets[gen_idx][cur_o], 0u, NULL);
    sh_fn.CmdPushConstants(cb, G.sh_pl, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(pc_data), &pc_data);
    vk.vkCmdDispatch(cb, (G.ext.width + 15u) / 16u, (G.ext.height + 15u) / 16u, 1u);

    VkMemoryBarrier mb2 = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT
    };
    vk.vkCmdPipelineBarrier(cb,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 1u, &mb2, 0u, NULL, 0u, NULL);
}

static void destroy_fg_chain(void) {
    if (!V.dev) return;
    vka_queue_idle();
    if (G.chain) { svp_chain_free(G.chain); G.chain = NULL; }
    for (int i = 0; i < LSFG_MAX_GENERATIONS; i++) {
        if (G.out_view[i]) { vk.vkDestroyImageView(V.dev, G.out_view[i], NULL); G.out_view[i] = VK_NULL_HANDLE; }
        if (G.out_img[i])  { vk.vkDestroyImage(V.dev, G.out_img[i], NULL); G.out_img[i] = VK_NULL_HANDLE; }
        if (G.out_mem[i])  { vk.vkFreeMemory(V.dev, G.out_mem[i], NULL); G.out_mem[i] = VK_NULL_HANDLE; }
    }
    free_sub_shield();
    if (G.hold_orig_img) { vk.vkDestroyImage(V.dev, G.hold_orig_img, NULL); G.hold_orig_img = VK_NULL_HANDLE; }
    if (G.hold_orig_mem) { vk.vkFreeMemory(V.dev, G.hold_orig_mem, NULL); G.hold_orig_mem = VK_NULL_HANDLE; }
    lsfg_pacer_reset(&G.pacer);
    G.chain_ext = (VkExtent2D){0, 0};
    G.frame_count = 0; G.warm_streak = 0; G.prev_ng = 0; G.logged_first_gen = 0;
    G.stat_t0 = 0; G.stat_in = 0; G.stat_out = 0;
}

static int rebuild_fg_chain(VkExtent2D ext, int flow, int scale_pct) {
    destroy_fg_chain();
    if (G.dll_state == 0) {
        const char *dll = getenv("DM_LSFG_DLL");
        if (!dll || !*dll) dll = (access("MEMC-Vulkan-Builtin", R_OK) == 0 ? "MEMC-Vulkan-Builtin" : "MEMC-Vulkan-Builtin");
        int r = lsfg_dll_load(dll, &G.mods);
        if (r != LSFG_OK) {
            VRED("Failed to load MEMC-Vulkan at %s: %s", dll, lsfg_status_name(r));
            G.dll_state = -1; return 0;
        }
        VLOG("Loaded %d shaders from %s", G.mods.n, dll);
        G.dll_state = 1;
    }
    if (G.dll_state < 0) return 0;
    VkExtent2D proc_ext = {
        ((ext.width  * (uint32_t)scale_pct) / 100u) & ~1u,
        ((ext.height * (uint32_t)scale_pct) / 100u) & ~1u
    };
    if (proc_ext.width  < 64u) proc_ext.width  = 64u;
    if (proc_ext.height < 64u) proc_ext.height = 64u;

    VkImageUsageFlags out_u = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    for (int i = 0; i < LSFG_MAX_GENERATIONS; i++) {
        if (!alloc_tex_2d(proc_ext, VK_FORMAT_R8G8B8A8_UNORM, out_u, &G.out_img[i], &G.out_mem[i], &G.out_view[i])) { destroy_fg_chain(); return 0; }
    }
    if (!alloc_tex_2d(ext, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, &G.hold_orig_img, &G.hold_orig_mem, NULL)) { destroy_fg_chain(); return 0; }
    if (!G.pool) {
        VkCommandPoolCreateInfo pi = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = V.qf };
        vk.vkCreateCommandPool(V.dev, &pi, NULL, &G.pool);
        for (int i = 0; i < NFG_SLOTS; i++) {
            VkCommandBufferAllocateInfo cai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = G.pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
            VkFenceCreateInfo fci = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT };
            VkSemaphoreCreateInfo sci = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
            vk.vkAllocateCommandBuffers(V.dev, &cai, &G.slot[i].cb);
            vk.vkCreateFence(V.dev, &fci, NULL, &G.slot[i].fence);
            vk.vkCreateSemaphore(V.dev, &sci, NULL, &G.slot[i].acq_sem);
        }
    }
    G.chain = svp_chain_new(proc_ext, (float)flow / 100.0f, G.out_img, G.out_view, sizeof(G.out_img) / sizeof(G.out_img[0]));
    if (!G.chain) { destroy_fg_chain(); return 0; }
    if (!init_sub_shield(ext)) { VRED("sub_shield+FSR init failed, fallback to plain blit"); free_sub_shield(); }
    G.chain_ext     = proc_ext;
    G.active_sw_ext = ext;
    G.active_flow   = flow;
    G.active_scale  = scale_pct;
    VLOG("MEMC+FSR ready: Screen %ux%u -> Chain %ux%u (scale=%d%%, flow=%d%%, fsr=%d, sharp=%d%%, sub_shield=%d)",
         ext.width, ext.height, proc_ext.width, proc_ext.height, scale_pct, flow,
         atomic_load(&g_fsr), atomic_load(&g_sharp), atomic_load(&g_sub_shield));
    return 1;
}
static PFN_vkGetPhysicalDeviceFeatures2 g_fpGetPhysDevFeatures2 = NULL;
static PFN_vkGetPhysicalDeviceProperties g_fpGetPhysDevProps = NULL;
static PFN_vkGetPhysicalDeviceMemoryProperties g_fpGetPhysDevMemProps = NULL;
static PFN_vkEnumerateDeviceExtensionProperties g_fpEnumDevExts = NULL;
static PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR g_fpGetSurfCaps = NULL;
static PFN_vkGetDeviceQueue g_fpGetDeviceQueue = NULL;

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_QueueSubmit_Hook(VkQueue q, uint32_t cnt, const VkSubmitInfo *pSubmits, VkFence fence) {
    pthread_mutex_lock(&V.qmu);
    VkResult r = g_real_QueueSubmit(q, cnt, pSubmits, fence);
    pthread_mutex_unlock(&V.qmu);
    if (r != VK_SUCCESS && G.err_logs < 5) { G.err_logs++; VRED("vkQueueSubmit err=%d", (int)r); }
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_QueueWaitIdle_Hook(VkQueue q) {
    pthread_mutex_lock(&V.qmu);
    VkResult r = g_real_QueueWaitIdle(q);
    pthread_mutex_unlock(&V.qmu);
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_DeviceWaitIdle_Hook(VkDevice d) {
    pthread_mutex_lock(&V.qmu);
    VkResult r = g_real_DeviceWaitIdle(d);
    pthread_mutex_unlock(&V.qmu);
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_CreateInstance(
    const VkInstanceCreateInfo *pCreateInfo, const VkAllocationCallbacks *pAllocator, VkInstance *pInstance)
{
    ensure_settings();
    VkLayerInstanceCreateInfo *chain_info = (VkLayerInstanceCreateInfo *)pCreateInfo->pNext;
    while (chain_info && !(chain_info->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO && chain_info->function == VK_LAYER_LINK_INFO))
        chain_info = (VkLayerInstanceCreateInfo *)chain_info->pNext;
    if (!chain_info || !chain_info->u.pLayerInfo) return VK_ERROR_INITIALIZATION_FAILED;

    g_next_gipa = chain_info->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    chain_info->u.pLayerInfo = chain_info->u.pLayerInfo->pNext;

    PFN_vkCreateInstance createFunc = (PFN_vkCreateInstance)g_next_gipa(VK_NULL_HANDLE, "vkCreateInstance");
    VkResult ret = createFunc(pCreateInfo, pAllocator, pInstance);
    if (ret == VK_SUCCESS) {
        V.inst = *pInstance;
        vk.vkGetInstanceProcAddr = g_next_gipa;
        g_fpGetPhysDevFeatures2 = (PFN_vkGetPhysicalDeviceFeatures2)g_next_gipa(V.inst, "vkGetPhysicalDeviceFeatures2");
        g_fpGetPhysDevProps     = (PFN_vkGetPhysicalDeviceProperties)g_next_gipa(V.inst, "vkGetPhysicalDeviceProperties");
        g_fpGetPhysDevMemProps  = (PFN_vkGetPhysicalDeviceMemoryProperties)g_next_gipa(V.inst, "vkGetPhysicalDeviceMemoryProperties");
        g_fpEnumDevExts         = (PFN_vkEnumerateDeviceExtensionProperties)g_next_gipa(V.inst, "vkEnumerateDeviceExtensionProperties");
        g_fpGetSurfCaps         = (PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)g_next_gipa(V.inst, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        VLOG("Instance created with %s", LAYER_NAME);
    }
    return ret;
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_CreateDevice(
    VkPhysicalDevice physicalDevice, const VkDeviceCreateInfo *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkDevice *pDevice)
{
    VkLayerDeviceCreateInfo *chain_info = (VkLayerDeviceCreateInfo *)pCreateInfo->pNext;
    while (chain_info && !(chain_info->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && chain_info->function == VK_LAYER_LINK_INFO))
        chain_info = (VkLayerDeviceCreateInfo *)chain_info->pNext;
    if (!chain_info || !chain_info->u.pLayerInfo) return VK_ERROR_INITIALIZATION_FAILED;

    PFN_vkGetInstanceProcAddr gipa = chain_info->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    g_next_gdpa = chain_info->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    chain_info->u.pLayerInfo = chain_info->u.pLayerInfo->pNext;

    V.pd = physicalDevice;
    if (g_fpGetPhysDevMemProps) g_fpGetPhysDevMemProps(physicalDevice, &V.mem_props);
    if (g_fpGetPhysDevProps) {
        VkPhysicalDeviceProperties props;
        g_fpGetPhysDevProps(physicalDevice, &props);
        V.ub_align = props.limits.minUniformBufferOffsetAlignment;
        VLOG("GPU: %s (UBO align %llu)", props.deviceName, (unsigned long long)V.ub_align);
    }

    int sup_rob_img = 0;
    if (g_fpGetPhysDevFeatures2) {
        VkPhysicalDeviceVulkan13Features q13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
        VkPhysicalDeviceFeatures2 qf2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &q13 };
        g_fpGetPhysDevFeatures2(physicalDevice, &qf2);
        sup_rob_img = q13.robustImageAccess ? 1 : 0;
    }

    VkDeviceCreateInfo mod_ci = *pCreateInfo;
    VkPhysicalDeviceFeatures local_feat = mod_ci.pEnabledFeatures ? *mod_ci.pEnabledFeatures : (VkPhysicalDeviceFeatures){0};
    VkPhysicalDeviceVulkan12Features local_f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
    VkPhysicalDeviceVulkan13Features local_f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    int found_f2 = 0, found_f12 = 0, found_f13 = 0;
    VkBaseOutStructure *curr = (VkBaseOutStructure *)mod_ci.pNext;
    while (curr) {
        if (curr->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2) {
            VkPhysicalDeviceFeatures2 *f2 = (VkPhysicalDeviceFeatures2 *)curr;
            f2->features.robustBufferAccess = VK_TRUE;
            f2->features.shaderStorageImageExtendedFormats = VK_TRUE;
            f2->features.shaderStorageImageWriteWithoutFormat = VK_TRUE;
            found_f2 = 1;
        } else if (curr->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES) {
            ((VkPhysicalDeviceVulkan12Features *)curr)->shaderFloat16 = VK_TRUE;
            found_f12 = 1;
        } else if (curr->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES) {
            ((VkPhysicalDeviceShaderFloat16Int8Features *)curr)->shaderFloat16 = VK_TRUE;
            found_f12 = 1;
        } else if (curr->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES) {
            if (sup_rob_img) ((VkPhysicalDeviceVulkan13Features *)curr)->robustImageAccess = VK_TRUE;
            found_f13 = 1;
        } else if (curr->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ROBUSTNESS_FEATURES) {
            if (sup_rob_img) ((VkPhysicalDeviceImageRobustnessFeatures *)curr)->robustImageAccess = VK_TRUE;
            found_f13 = 1;
        }
        curr = curr->pNext;
    }
    if (!found_f2) {
        local_feat.robustBufferAccess = VK_TRUE;
        local_feat.shaderStorageImageExtendedFormats = VK_TRUE;
        local_feat.shaderStorageImageWriteWithoutFormat = VK_TRUE;
        mod_ci.pEnabledFeatures = &local_feat;
    }
    if (!found_f12) {
        local_f12.shaderFloat16 = VK_TRUE;
        local_f12.pNext = (void *)mod_ci.pNext;
        mod_ci.pNext = &local_f12;
    }
    if (!found_f13 && sup_rob_img) {
        local_f13.robustImageAccess = VK_TRUE;
        local_f13.pNext = (void *)mod_ci.pNext;
        mod_ci.pNext = &local_f13;
    }
    if (mod_ci.queueCreateInfoCount > 0) V.qf = mod_ci.pQueueCreateInfos[FIRST_IDX].queueFamilyIndex;

    PFN_vkCreateDevice createFunc = (PFN_vkCreateDevice)(gipa ? gipa(V.inst, "vkCreateDevice") : g_next_gipa(V.inst, "vkCreateDevice"));
    VkResult ret = createFunc(physicalDevice, &mod_ci, pAllocator, pDevice);
    if (ret != VK_SUCCESS) { VRED("vkCreateDevice failed: %d", (int)ret); return ret; }

    V.dev = *pDevice;
    vk.vkGetDeviceProcAddr = g_next_gdpa;

    #define LOAD_DEV(fn) vk.fn = (PFN_##fn)g_next_gdpa(V.dev, #fn)
    LOAD_DEV(vkCreateImage); LOAD_DEV(vkDestroyImage); LOAD_DEV(vkGetImageMemoryRequirements);
    LOAD_DEV(vkAllocateMemory); LOAD_DEV(vkFreeMemory); LOAD_DEV(vkBindImageMemory);
    LOAD_DEV(vkCreateImageView); LOAD_DEV(vkDestroyImageView);
    LOAD_DEV(vkCreateSampler); LOAD_DEV(vkDestroySampler);
    LOAD_DEV(vkCreateBuffer); LOAD_DEV(vkDestroyBuffer); LOAD_DEV(vkGetBufferMemoryRequirements);
    LOAD_DEV(vkBindBufferMemory); LOAD_DEV(vkMapMemory);
    LOAD_DEV(vkCreateDescriptorSetLayout); LOAD_DEV(vkCreatePipelineLayout);
    LOAD_DEV(vkCreateShaderModule); LOAD_DEV(vkDestroyShaderModule);
    LOAD_DEV(vkCreateComputePipelines); LOAD_DEV(vkAllocateDescriptorSets);
    LOAD_DEV(vkUpdateDescriptorSets); LOAD_DEV(vkCreateDescriptorPool);
    LOAD_DEV(vkCreateCommandPool); LOAD_DEV(vkAllocateCommandBuffers);
    LOAD_DEV(vkResetCommandBuffer); LOAD_DEV(vkBeginCommandBuffer); LOAD_DEV(vkEndCommandBuffer);
    LOAD_DEV(vkCmdPipelineBarrier); LOAD_DEV(vkCmdBindPipeline);
    LOAD_DEV(vkCmdBindDescriptorSets); LOAD_DEV(vkCmdDispatch);
    LOAD_DEV(vkCmdBlitImage); LOAD_DEV(vkCmdClearColorImage);
    LOAD_DEV(vkCreateFence); LOAD_DEV(vkDestroyFence); LOAD_DEV(vkWaitForFences); LOAD_DEV(vkResetFences);
    LOAD_DEV(vkCreateSemaphore); LOAD_DEV(vkDestroySemaphore);
    LOAD_DEV(vkCreateSwapchainKHR); LOAD_DEV(vkDestroySwapchainKHR);
    LOAD_DEV(vkGetSwapchainImagesKHR); LOAD_DEV(vkAcquireNextImageKHR); LOAD_DEV(vkQueuePresentKHR);
    #undef LOAD_DEV

    g_real_QueueSubmit    = (PFN_vkQueueSubmit)g_next_gdpa(V.dev, "vkQueueSubmit");
    g_real_QueueWaitIdle  = (PFN_vkQueueWaitIdle)g_next_gdpa(V.dev, "vkQueueWaitIdle");
    g_real_DeviceWaitIdle = (PFN_vkDeviceWaitIdle)g_next_gdpa(V.dev, "vkDeviceWaitIdle");
    vk.vkQueueSubmit      = lsfg_QueueSubmit_Hook;
    vk.vkQueueWaitIdle    = lsfg_QueueWaitIdle_Hook;
    vk.vkDeviceWaitIdle   = lsfg_DeviceWaitIdle_Hook;

    g_fpGetDeviceQueue = (PFN_vkGetDeviceQueue)g_next_gdpa(V.dev, "vkGetDeviceQueue");
    if (g_fpGetDeviceQueue) g_fpGetDeviceQueue(V.dev, V.qf, 0, &V.q);
    VLOG("Device ready (FIFO VSync, robustImg=%d)", sup_rob_img);
    return ret;
}

static VKAPI_ATTR void VKAPI_CALL lsfg_GetDeviceQueue(VkDevice device, uint32_t queueFamilyIndex, uint32_t queueIndex, VkQueue *pQueue) {
    g_fpGetDeviceQueue(device, queueFamilyIndex, queueIndex, pQueue);
    if (queueIndex == 0 && !V.q) { V.q = *pQueue; V.qf = queueFamilyIndex; }
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_AcquireNextImageKHR(
    VkDevice device, VkSwapchainKHR swapchain, uint64_t timeout,
    VkSemaphore semaphore, VkFence fence, uint32_t *pImageIndex)
{
    pthread_mutex_lock(&V.qmu);
    VkResult r = vk.vkAcquireNextImageKHR(device, swapchain, timeout, semaphore, fence, pImageIndex);
    pthread_mutex_unlock(&V.qmu);
    return (r == VK_SUBOPTIMAL_KHR) ? VK_SUCCESS : r;
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_CreateSwapchainKHR(
    VkDevice device, const VkSwapchainCreateInfoKHR *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkSwapchainKHR *pSwapchain)
{
    vka_queue_idle();
    free_img_sems();
    VkSwapchainCreateInfoKHR mod_ci = *pCreateInfo;
    if (G.chain && (mod_ci.imageExtent.width != G.chain_ext.width || mod_ci.imageExtent.height != G.chain_ext.height))
        destroy_fg_chain();

    VkImageUsageFlags want_u = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    uint32_t target_min = mod_ci.minImageCount < 6 ? 6 : mod_ci.minImageCount;
    if (g_fpGetSurfCaps && V.pd && mod_ci.surface) {
        VkSurfaceCapabilitiesKHR caps;
        if (g_fpGetSurfCaps(V.pd, mod_ci.surface, &caps) == VK_SUCCESS) {
            want_u &= caps.supportedUsageFlags;
            if (caps.maxImageCount > 0 && target_min > caps.maxImageCount) target_min = caps.maxImageCount;
        }
    }
    mod_ci.imageUsage |= want_u;
    mod_ci.minImageCount = target_min;
    mod_ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;

    VkResult r = vk.vkCreateSwapchainKHR(device, &mod_ci, pAllocator, pSwapchain);
    if (r != VK_SUCCESS) r = vk.vkCreateSwapchainKHR(device, pCreateInfo, pAllocator, pSwapchain);
    if (r == VK_SUCCESS) {
        int size_changed = (G.ext.width != mod_ci.imageExtent.width || G.ext.height != mod_ci.imageExtent.height);
        G.swap = *pSwapchain; G.ext = mod_ci.imageExtent; G.fmt = mod_ci.imageFormat;
        G.nimg = MAX_SW_IMAGES;
        vk.vkGetSwapchainImagesKHR(device, *pSwapchain, &G.nimg, G.imgs);
        VkSemaphoreCreateInfo sci = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        for (uint32_t i = 0; i < G.nimg; i++) vk.vkCreateSemaphore(device, &sci, NULL, &G.img_done_sem[i]);
        G.refresh_ns = 16666667ull;
        if (size_changed) VLOG("Swapchain %ux%u (%u images, FIFO VSync)", G.ext.width, G.ext.height, G.nimg);
    }
    return r;
}

static VKAPI_ATTR void VKAPI_CALL lsfg_DestroySwapchainKHR(VkDevice device, VkSwapchainKHR swapchain, const VkAllocationCallbacks *pAllocator) {
    if (swapchain == G.swap) { destroy_fg_chain(); free_img_sems(); G.swap = VK_NULL_HANDLE; }
    vk.vkDestroySwapchainKHR(device, swapchain, pAllocator);
}
static VkResult present_clean(VkQueue q, const VkPresentInfoKHR *pi) {
    pthread_mutex_lock(&V.qmu);
    VkResult r = vk.vkQueuePresentKHR(q, pi);
    pthread_mutex_unlock(&V.qmu);
    if (r == VK_SUBOPTIMAL_KHR) r = VK_SUCCESS;
    if (pi->pResults && pi->pResults[FIRST_IDX] == VK_SUBOPTIMAL_KHR) pi->pResults[FIRST_IDX] = VK_SUCCESS;
    if (r != VK_SUCCESS && G.err_logs < 5) { G.err_logs++; VRED("vkQueuePresentKHR err=%d", (int)r); }
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL lsfg_QueuePresentKHR(VkQueue queue, const VkPresentInfoKHR *pPresentInfo) {
    if (!pPresentInfo || pPresentInfo->swapchainCount == 0 || pPresentInfo->pSwapchains[FIRST_IDX] != G.swap)
        return present_clean(queue, pPresentInfo);

    V.q = queue; lsfg_poll_conf(); G.refresh_ns = 1000000000ull / (uint64_t)atomic_load(&g_hz);
    int on = atomic_load(&g_on), mult = atomic_load(&g_mult), target = atomic_load(&g_target), flow = atomic_load(&g_flow);
    int scale_pct = atomic_load(&g_scale), sub_shield = atomic_load(&g_sub_shield);
    int fsr_on = atomic_load(&g_fsr), sharp_pct = atomic_load(&g_sharp);
    int quality = atomic_load(&g_quality), fp16 = atomic_load(&g_fp16), uithresh = atomic_load(&g_uithresh);
    lsfg_cfg_quality  = quality;
    lsfg_cfg_fp16     = fp16;
    lsfg_cfg_uithresh = uithresh;
    double now = mono_s();
    double raw_period = G.last_present_s > 0 ? (now - G.last_present_s) : (1.0 / 24.0);
    G.last_present_s = now;

    if (!on) { if (G.chain) destroy_fg_chain(); return present_clean(queue, pPresentInfo); }
    int eff_q    = (quality && (G.dll_state == 0 || G.mods.has_quality)) ? 1 : 0;
    int eff_fp16 = (fp16 || (G.dll_state != 0 && !G.mods.has_fp32)) ? 1 : 0;
    if (!G.chain || G.active_scale != scale_pct ||
        svp_chain_needs_rebuild(G.chain, eff_q, eff_fp16, flow) ||
        G.active_sw_ext.width != G.ext.width || G.active_sw_ext.height != G.ext.height) {
        if (!rebuild_fg_chain(G.ext, flow, scale_pct)) return present_clean(queue, pPresentInfo);
    }
    svp_chain_set_params(G.chain, atomic_load(&g_algo), atomic_load(&g_sad_cut), atomic_load(&g_smooth), uithresh);

    vka_fg_pace_out po = vka_fg_pace_step(&G.pacer, &G.frame_count, &G.warm_streak,
                                          LSFG_MAX_GENERATIONS, mult, target,
                                          (raw_period < 0.010 || raw_period > 0.250) ? 0.041667 : raw_period,
                                          G.refresh_ns, now, G.prev_ng, 0.0, 0.0);
    G.prev_ng = po.ng;
    uint32_t orig_idx = pPresentInfo->pImageIndices[FIRST_IDX];
    uint32_t k = G.slot_idx++ % NFG_SLOTS;

    VkResult fw = vk.vkWaitForFences(V.dev, 1, &G.slot[k].fence, VK_TRUE, SAFE_WAIT_NS);
    if (fw != VK_SUCCESS) {
        if (G.err_logs < 5) { G.err_logs++; VRED("WaitForFences err=%d", (int)fw); }
        return present_clean(queue, pPresentInfo);
    }
    vk.vkResetFences(V.dev, 1, &G.slot[k].fence);

    VkCommandBuffer cb = G.slot[k].cb;
    vk.vkResetCommandBuffer(cb, 0);
    VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    vk.vkBeginCommandBuffer(cb, &bi);

    VkImage src_sw_img = G.imgs[orig_idx];
    VkImage chain_in = svp_chain_input(G.chain, G.frame_count - 1);
    VkImageBlit full_blit = {
        .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .srcOffsets = { {0, 0, 0}, {(int32_t)G.ext.width, (int32_t)G.ext.height, 1} },
        .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .dstOffsets = { {0, 0, 0}, {(int32_t)G.ext.width, (int32_t)G.ext.height, 1} }
    };
    VkImageBlit down_blit = {
        .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .srcOffsets = { {0, 0, 0}, {(int32_t)G.ext.width, (int32_t)G.ext.height, 1} },
        .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .dstOffsets = { {0, 0, 0}, {(int32_t)G.chain_ext.width, (int32_t)G.chain_ext.height, 1} }
    };
    VkImageBlit up_blit = {
        .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .srcOffsets = { {0, 0, 0}, {(int32_t)G.chain_ext.width, (int32_t)G.chain_ext.height, 1} },
        .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .dstOffsets = { {0, 0, 0}, {(int32_t)G.ext.width, (int32_t)G.ext.height, 1} }
    };

    uint32_t cur_o = (uint32_t)((G.frame_count - 1u) & 1u);
    int run_fsr = (fsr_on > 0 && scale_pct < 100) ? 1 : 0;
    int use_comp = ((sub_shield > 0) || (run_fsr > 0)) && (G.sh_pipe != VK_NULL_HANDLE);
    float sharp_f = (float)sharp_pct / 100.0f;

    vka_img_barrier(cb, src_sw_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vka_img_barrier(cb, G.hold_orig_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vk.vkCmdBlitImage(cb, src_sw_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, chain_in, VK_IMAGE_LAYOUT_GENERAL, 1, &down_blit, VK_FILTER_LINEAR);
    vk.vkCmdBlitImage(cb, src_sw_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, G.hold_orig_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &full_blit, VK_FILTER_NEAREST);
    if (G.orig_img[cur_o]) {
        vk.vkCmdBlitImage(cb, src_sw_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, G.orig_img[cur_o], VK_IMAGE_LAYOUT_GENERAL, 1, &full_blit, VK_FILTER_NEAREST);
    }

    if (po.warm && po.ng > 0) svp_chain_shared(G.chain, cb, G.frame_count - 1);
    for (size_t g = 0; g < po.ng; g++) svp_chain_generate(G.chain, cb, G.frame_count - 1, po.ng, g);

    VkPipelineStageFlags wait_st[MAX_SW_IMAGES];
    uint32_t wcnt = pPresentInfo->waitSemaphoreCount;
    if (wcnt > MAX_SW_IMAGES) wcnt = MAX_SW_IMAGES;
    for (uint32_t i = 0; i < (wcnt ? wcnt : 1); i++) wait_st[i] = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSemaphore orig_done = G.img_done_sem[orig_idx];

    if (po.ng == 0) {
        vka_img_barrier(cb, src_sw_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        vk.vkEndCommandBuffer(cb);
        VkSubmitInfo si = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = wcnt,
            .pWaitSemaphores = pPresentInfo->pWaitSemaphores, .pWaitDstStageMask = wait_st,
            .commandBufferCount = 1, .pCommandBuffers = &cb,
            .signalSemaphoreCount = 1, .pSignalSemaphores = &orig_done
        };
        lsfg_QueueSubmit_Hook(queue, 1, &si, G.slot[k].fence);
        VkPresentInfoKHR pi = *pPresentInfo;
        pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &orig_done;
        return present_clean(queue, &pi);
    }

    int first_gen_now = 0;
    if (!G.logged_first_gen) {
        G.logged_first_gen = 1; first_gen_now = 1;
        VLOG("ACTIVE! Presenting generated frames (ng=%zu)", po.ng);
    }

    vka_img_barrier(cb, src_sw_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    if (use_comp) {
        run_sub_shield(cb, FIRST_IDX, cur_o, sub_shield, run_fsr, sharp_f);
        vk.vkCmdBlitImage(cb, G.comp_img, VK_IMAGE_LAYOUT_GENERAL, src_sw_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &full_blit, VK_FILTER_NEAREST);
    } else {
        vka_img_barrier(cb, G.out_img[FIRST_IDX], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk.vkCmdBlitImage(cb, G.out_img[FIRST_IDX], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, src_sw_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &up_blit, VK_FILTER_LINEAR);
        vka_img_barrier(cb, G.out_img[FIRST_IDX], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
    }
    vka_img_barrier(cb, src_sw_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    vk.vkEndCommandBuffer(cb);

    VkSubmitInfo si = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = wcnt,
        .pWaitSemaphores = pPresentInfo->pWaitSemaphores, .pWaitDstStageMask = wait_st,
        .commandBufferCount = 1, .pCommandBuffers = &cb,
        .signalSemaphoreCount = 1, .pSignalSemaphores = &orig_done
    };
    lsfg_QueueSubmit_Hook(queue, 1, &si, G.slot[k].fence);

    // สำคัญที่สุด: ก๊อปปี้ *pPresentInfo เพื่อรักษา pNext (VkSwapchainPresentFenceInfoEXT) ส่งกลับให้ libplacebo!
    VkPresentInfoKHR pi = *pPresentInfo;
    pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &orig_done;
    pi.swapchainCount = 1; pi.pSwapchains = &G.swap; pi.pImageIndices = &orig_idx;
    VkResult pr = present_clean(queue, &pi);
    if (pr != VK_SUCCESS) return pr;

    size_t extra_presents = po.ng;
    size_t sent_extra = 0;
    for (size_t step = 1; step <= extra_presents; step++) {
        uint32_t sk = G.slot_idx++ % NFG_SLOTS;
        if (vk.vkWaitForFences(V.dev, 1, &G.slot[sk].fence, VK_TRUE, SAFE_WAIT_NS) != VK_SUCCESS) break;

        uint32_t next_idx = 0;
        VkResult ar = lsfg_AcquireNextImageKHR(V.dev, G.swap, SAFE_WAIT_NS, G.slot[sk].acq_sem, VK_NULL_HANDLE, &next_idx);
        if (ar != VK_SUCCESS) break;

        vk.vkResetFences(V.dev, 1, &G.slot[sk].fence);
        VkCommandBuffer scb = G.slot[sk].cb;
        vk.vkResetCommandBuffer(scb, 0);
        vk.vkBeginCommandBuffer(scb, &bi);

        int is_real_frame = (step == extra_presents);
        vka_img_barrier(scb, G.imgs[next_idx], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        if (is_real_frame) {
            vka_img_barrier(scb, G.hold_orig_img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            vk.vkCmdBlitImage(scb, G.hold_orig_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, G.imgs[next_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &full_blit, VK_FILTER_NEAREST);
        } else if (use_comp) {
            run_sub_shield(scb, step, cur_o, sub_shield, run_fsr, sharp_f);
            vk.vkCmdBlitImage(scb, G.comp_img, VK_IMAGE_LAYOUT_GENERAL, G.imgs[next_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &full_blit, VK_FILTER_NEAREST);
        } else {
            vka_img_barrier(scb, G.out_img[step], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            vk.vkCmdBlitImage(scb, G.out_img[step], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, G.imgs[next_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &up_blit, VK_FILTER_LINEAR);
            vka_img_barrier(scb, G.out_img[step], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
        }
        vka_img_barrier(scb, G.imgs[next_idx], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        vk.vkEndCommandBuffer(scb);

        VkSemaphore next_done = G.img_done_sem[next_idx];
        VkSubmitInfo ssi = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1, .pWaitSemaphores = &G.slot[sk].acq_sem,
            .pWaitDstStageMask = wait_st, .commandBufferCount = 1, .pCommandBuffers = &scb,
            .signalSemaphoreCount = 1, .pSignalSemaphores = &next_done
        };
        lsfg_QueueSubmit_Hook(queue, 1, &ssi, G.slot[sk].fence);

        VkPresentInfoKHR spi = {
            .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &next_done,
            .swapchainCount = 1, .pSwapchains = &G.swap, .pImageIndices = &next_idx
        };
        pr = present_clean(queue, &spi);
        if (pr != VK_SUCCESS) break;
        sent_extra++;
    }

    if (first_gen_now) VLOG("First generated frame cycle completed OK! (sent_extra=%zu)", sent_extra);
    if (G.stat_t0 == 0) G.stat_t0 = now;
    G.stat_in++;
    G.stat_out += (uint32_t)(1 + sent_extra);
    if (now - G.stat_t0 >= 5.0) {
        double dt = now - G.stat_t0;
        VLOG("FPS stats: video=%.1f fps -> screen=%.1f fps (ng=%zu)", G.stat_in / dt, G.stat_out / dt, po.ng);
        G.stat_t0 = now; G.stat_in = 0; G.stat_out = 0;
    }
    return pr;
}

static const VkLayerProperties g_layer_props = { LAYER_NAME, VK_MAKE_VERSION(1, 3, 0), 1, LAYER_DESC };

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceLayerProperties(uint32_t *pPropertyCount, VkLayerProperties *pProperties) {
    if (!pProperties) { *pPropertyCount = 1; return VK_SUCCESS; }
    if (*pPropertyCount < 1) return VK_INCOMPLETE;
    *pPropertyCount = 1; *pProperties = g_layer_props;
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceLayerProperties(VkPhysicalDevice physicalDevice, uint32_t *pPropertyCount, VkLayerProperties *pProperties) {
    (void)physicalDevice;
    return vkEnumerateInstanceLayerProperties(pPropertyCount, pProperties);
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceExtensionProperties(const char *pLayerName, uint32_t *pPropertyCount, VkExtensionProperties *pProperties) {
    (void)pProperties;
    if (pLayerName && strcmp(pLayerName, LAYER_NAME) == 0) { *pPropertyCount = 0; return VK_SUCCESS; }
    return VK_ERROR_LAYER_NOT_PRESENT;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceExtensionProperties(VkPhysicalDevice physicalDevice, const char *pLayerName, uint32_t *pPropertyCount, VkExtensionProperties *pProperties) {
    if (pLayerName && strcmp(pLayerName, LAYER_NAME) == 0) {
        if (pPropertyCount) *pPropertyCount = 0;
        return VK_SUCCESS;
    }
    if (g_fpEnumDevExts && physicalDevice != VK_NULL_HANDLE)
        return g_fpEnumDevExts(physicalDevice, pLayerName, pPropertyCount, pProperties);
    return VK_ERROR_LAYER_NOT_PRESENT;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device, const char *pName) {
    if (strcmp(pName, "vkGetDeviceProcAddr") == 0)    return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
    if (strcmp(pName, "vkGetDeviceQueue") == 0)       return (PFN_vkVoidFunction)lsfg_GetDeviceQueue;
    if (strcmp(pName, "vkQueueSubmit") == 0)          return (PFN_vkVoidFunction)lsfg_QueueSubmit_Hook;
    if (strcmp(pName, "vkQueueWaitIdle") == 0)        return (PFN_vkVoidFunction)lsfg_QueueWaitIdle_Hook;
    if (strcmp(pName, "vkDeviceWaitIdle") == 0)       return (PFN_vkVoidFunction)lsfg_DeviceWaitIdle_Hook;
    if (strcmp(pName, "vkAcquireNextImageKHR") == 0)  return (PFN_vkVoidFunction)lsfg_AcquireNextImageKHR;
    if (strcmp(pName, "vkCreateSwapchainKHR") == 0)   return (PFN_vkVoidFunction)lsfg_CreateSwapchainKHR;
    if (strcmp(pName, "vkDestroySwapchainKHR") == 0)  return (PFN_vkVoidFunction)lsfg_DestroySwapchainKHR;
    if (strcmp(pName, "vkQueuePresentKHR") == 0)      return (PFN_vkVoidFunction)lsfg_QueuePresentKHR;
    return g_next_gdpa ? g_next_gdpa(device, pName) : NULL;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char *pName) {
    if (strcmp(pName, "vkGetInstanceProcAddr") == 0) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (strcmp(pName, "vkCreateInstance") == 0)      return (PFN_vkVoidFunction)lsfg_CreateInstance;
    if (strcmp(pName, "vkCreateDevice") == 0)        return (PFN_vkVoidFunction)lsfg_CreateDevice;
    if (strcmp(pName, "vkGetDeviceProcAddr") == 0)   return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
    if (strcmp(pName, "vkEnumerateDeviceExtensionProperties") == 0) return (PFN_vkVoidFunction)vkEnumerateDeviceExtensionProperties;
    if (instance == VK_NULL_HANDLE) {
        if (strcmp(pName, "vkEnumerateInstanceLayerProperties") == 0)     return (PFN_vkVoidFunction)vkEnumerateInstanceLayerProperties;
        if (strcmp(pName, "vkEnumerateDeviceLayerProperties") == 0)       return (PFN_vkVoidFunction)vkEnumerateDeviceLayerProperties;
        if (strcmp(pName, "vkEnumerateInstanceExtensionProperties") == 0) return (PFN_vkVoidFunction)vkEnumerateInstanceExtensionProperties;
    }
    return g_next_gipa ? g_next_gipa(instance, pName) : NULL;
}
