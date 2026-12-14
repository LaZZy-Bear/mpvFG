#include "svp_chain.h"
#include "svp_shaders_p5_spv.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
extern _Atomic int g_auto_delay;
extern _Atomic int g_auto_scan;

#define SVP_ME_LEVELS  3u
extern int lsfg_cfg_quality;
#define SVP_PROF_SLOTS 8u

typedef struct {
    int32_t width;
    int32_t height;
    float   inv_w;
    float   inv_h;
} SvpLumaPush;

typedef struct {
    int32_t dst_w;
    int32_t dst_h;
    float   dst_inv_w;
    float   dst_inv_h;
    float   src_inv_w;
    float   src_inv_h;
} SvpPyrPush;

typedef struct {
    float   l0_w;
    float   l0_h;
    float   l0_inv_w;
    float   l0_inv_h;
    float   l2_inv_w;
    float   l2_inv_h;
    float   l3_inv_w;
    float   l3_inv_h;
    float   sad_thresh;
    int32_t reset_hist;
    int32_t mv_blocks;
    int32_t cfg_algo;
    int32_t auto_phase;
    int32_t reset_algo;
} SvpPanPush;

typedef struct {
    int32_t width;
    int32_t height;
    float   inv_w;
    float   inv_h;
    float   ref_inv_w;
    float   ref_inv_h;
    float   l0_inv_w;
    float   l0_inv_h;
    float   scale_px;
    float   dir_sign;
    float   smooth_str;
    int32_t has_parent;
    int32_t use_temporal;
    int32_t level_idx;
} SvpMeSearchPush;

typedef struct {
    int32_t width;
    int32_t height;
    float   inv_w;
    float   inv_h;
    float   smooth_str;
} SvpMeSmoothPush;

typedef struct {
    int32_t width;
    int32_t height;
    float   inv_w;
    float   inv_h;
    float   l0_inv_w;
    float   l0_inv_h;
    float   smooth_str;
    float   bad_sad_lim;
} SvpMeFbPush;

typedef struct {
    int32_t width;
    int32_t height;
    float   inv_w;
    float   inv_h;
    float   alpha;
    int32_t algo;
    float   sad_thresh;
    float   smooth_str;
} SvpSynthPush;

static struct {
    PFN_vkDestroyPipeline                        DestroyPipeline;
    PFN_vkDestroyPipelineLayout                  DestroyPipelineLayout;
    PFN_vkDestroyDescriptorSetLayout             DestroyDescriptorSetLayout;
    PFN_vkDestroyDescriptorPool                  DestroyDescriptorPool;
    PFN_vkDestroyCommandPool                     DestroyCommandPool;
    PFN_vkCmdPushConstants                       CmdPushConstants;
    PFN_vkCmdFillBuffer                          CmdFillBuffer;
    PFN_vkGetPhysicalDeviceProperties            GetPhysicalDeviceProperties;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties GetPhysicalDeviceQueueFamilyProperties;
    PFN_vkCreateQueryPool                        CreateQueryPool;
    PFN_vkDestroyQueryPool                       DestroyQueryPool;
    PFN_vkCmdResetQueryPool                      CmdResetQueryPool;
    PFN_vkCmdWriteTimestamp                      CmdWriteTimestamp;
    PFN_vkGetQueryPoolResults                    GetQueryPoolResults;
    int ready;
} svp_fn;

static int load_svp_fns(void) {
    if (svp_fn.ready) return svp_fn.ready > 0;
    svp_fn.DestroyPipeline            = (PFN_vkDestroyPipeline)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyPipeline");
    svp_fn.DestroyPipelineLayout      = (PFN_vkDestroyPipelineLayout)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyPipelineLayout");
    svp_fn.DestroyDescriptorSetLayout = (PFN_vkDestroyDescriptorSetLayout)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyDescriptorSetLayout");
    svp_fn.DestroyDescriptorPool      = (PFN_vkDestroyDescriptorPool)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyDescriptorPool");
    svp_fn.DestroyCommandPool         = (PFN_vkDestroyCommandPool)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyCommandPool");
    svp_fn.CmdPushConstants           = (PFN_vkCmdPushConstants)vk.vkGetDeviceProcAddr(V.dev, "vkCmdPushConstants");
    svp_fn.CmdFillBuffer              = (PFN_vkCmdFillBuffer)vk.vkGetDeviceProcAddr(V.dev, "vkCmdFillBuffer");
    if (V.inst && vk.vkGetInstanceProcAddr) {
        svp_fn.GetPhysicalDeviceProperties =
            (PFN_vkGetPhysicalDeviceProperties)vk.vkGetInstanceProcAddr(V.inst, "vkGetPhysicalDeviceProperties");
        svp_fn.GetPhysicalDeviceQueueFamilyProperties =
            (PFN_vkGetPhysicalDeviceQueueFamilyProperties)vk.vkGetInstanceProcAddr(V.inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    }
    svp_fn.CreateQueryPool     = (PFN_vkCreateQueryPool)vk.vkGetDeviceProcAddr(V.dev, "vkCreateQueryPool");
    svp_fn.DestroyQueryPool    = (PFN_vkDestroyQueryPool)vk.vkGetDeviceProcAddr(V.dev, "vkDestroyQueryPool");
    svp_fn.CmdResetQueryPool   = (PFN_vkCmdResetQueryPool)vk.vkGetDeviceProcAddr(V.dev, "vkCmdResetQueryPool");
    svp_fn.CmdWriteTimestamp   = (PFN_vkCmdWriteTimestamp)vk.vkGetDeviceProcAddr(V.dev, "vkCmdWriteTimestamp");
    svp_fn.GetQueryPoolResults = (PFN_vkGetQueryPoolResults)vk.vkGetDeviceProcAddr(V.dev, "vkGetQueryPoolResults");

    svp_fn.ready = (svp_fn.DestroyPipeline && svp_fn.DestroyPipelineLayout &&
                    svp_fn.DestroyDescriptorSetLayout && svp_fn.DestroyDescriptorPool &&
                    svp_fn.DestroyCommandPool && svp_fn.CmdPushConstants) ? 1 : -1;
    return svp_fn.ready > 0;
}

static double svp_mono_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static uint64_t svp_self_cpu_ticks(void) {
    FILE *f = fopen("/proc/self/stat", "r");
    if (!f) return 0u;
    char buf[512];
    uint64_t ticks = 0u;
    if (fgets(buf, sizeof(buf), f)) {
        char *rp = strrchr(buf, ')');
        if (rp) {
            unsigned long long ut = 0ull, st = 0ull;
            if (sscanf(rp + 1, " %*c %*d %*d %*d %*d %*d %*u %*lu %*lu %*lu %*lu %llu %llu", &ut, &st) == 2) {
                ticks = (uint64_t)(ut + st);
            }
        }
    }
    fclose(f);
    return ticks;
}

static int svp_read_num(const char *path, double *out) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char buf[64];
    int ok = 0;
    if (fgets(buf, sizeof(buf), f)) {
        double v = 0.0;
        if (sscanf(buf, "%lf", &v) == 1) { *out = v; ok = 1; }
    }
    fclose(f);
    return ok;
}

static void svp_format_power_info(char *out, size_t cap) {
    static const char *cur_paths[] = {
        "/sys/class/power_supply/battery/current_now",
        "/sys/class/power_supply/battery/BatteryAverageCurrent",
        NULL
    };
    static const char *vol_paths[] = {
        "/sys/class/power_supply/battery/voltage_now",
        "/sys/class/power_supply/battery/batt_vol",
        NULL
    };
    static const char *tmp_paths[] = {
        "/sys/class/power_supply/battery/temp",
        "/sys/class/power_supply/battery/batt_temp",
        "/sys/class/thermal/thermal_zone0/temp",
        NULL
    };

    double raw_i = 0.0, raw_v = 0.0, raw_t = 0.0, raw_c = -1.0;
    int has_i = 0, has_v = 0, has_t = 0;
    for (int i = 0; cur_paths[i]; i++) if (svp_read_num(cur_paths[i], &raw_i)) { has_i = 1; break; }
    for (int i = 0; vol_paths[i]; i++) if (svp_read_num(vol_paths[i], &raw_v)) { has_v = 1; break; }
    for (int i = 0; tmp_paths[i]; i++) if (svp_read_num(tmp_paths[i], &raw_t)) { has_t = 1; break; }
    svp_read_num("/sys/class/power_supply/battery/capacity", &raw_c);

    double temp_c = -1.0;
    if (has_t) {
        double at = raw_t < 0.0 ? -raw_t : raw_t;
        double tc = (at > 1000.0) ? (raw_t / 1000.0) : (raw_t / 10.0);
        if (tc > 5.0 && tc < 95.0) temp_c = tc;
    }

    if (has_i && has_v) {
        double ai = raw_i < 0.0 ? -raw_i : raw_i;
        double ma = (ai >= 20000.0) ? (ai / 1000.0) : ai;
        double volt = (raw_v > 100000.0) ? (raw_v / 1e6) : ((raw_v > 20.0) ? (raw_v / 1e3) : raw_v);
        double watt = (ma / 1000.0) * volt;
        if (temp_c > 0.0 && raw_c >= 0.0) {
            snprintf(out, cap, "Batt=%.2fW (%.0fmA@%.2fV, %.0f%%) | Temp=%.1fC", watt, ma, volt, raw_c, temp_c);
        } else if (temp_c > 0.0) {
            snprintf(out, cap, "Batt=%.2fW (%.0fmA@%.2fV) | Temp=%.1fC", watt, ma, volt, temp_c);
        } else {
            snprintf(out, cap, "Batt=%.2fW (%.0fmA@%.2fV)", watt, ma, volt);
        }
    } else if (temp_c > 0.0) {
        if (raw_c >= 0.0) snprintf(out, cap, "Temp=%.1fC | Batt=%.0f%% (W hidden by OS)", temp_c, raw_c);
        else snprintf(out, cap, "Temp=%.1fC", temp_c);
    } else if (raw_c >= 0.0) {
        snprintf(out, cap, "Batt=%.0f%% (W/Temp hidden by OS)", raw_c);
    } else {
        snprintf(out, cap, "Batt/Temp=hidden by Android SELinux");
    }
}

struct svp_chain {
    VkExtent2D ext;
    VkExtent2D pyr_ext[SVP_PYR_LEVELS];
    size_t     max_gen;
    uint64_t   shared_calls;
    uint64_t   pyr_built_idx[2u];
    int        flow;
    int        quality;
    int        fp16;
    int        algo;
    int        rearm_auto;
    double     auto_start_s;
    int        auto_logged_lock;
    void      *state_ptr;
    int        sad_cut;
    int        smooth;
    int        uithresh;

    /* Non-blocking Hardware GPU Timestamp Profiler & CPU/Power Telemetry */
    VkQueryPool qpool;
    int         has_timer;
    float       ts_period_ns;
    uint32_t    ts_valid_bits;
    uint32_t    prof_cursor;
    int32_t     prof_active_slot;
    uint64_t    prof_active_frame;
    uint8_t     prof_slot_state[SVP_PROF_SLOTS];
    uint32_t    prof_slot_ng[SVP_PROF_SLOTS];
    int         prof_was_on;
    double      prof_last_log_s;
    uint64_t    prof_last_cpu_ticks;
    uint32_t    prof_win_calls;
    uint32_t    prof_samples;
    double      prof_sum_me_ms;
    double      prof_sum_warp_ms;
    uint32_t    prof_sum_ng;

    VkImage        in_img[2u];
    VkDeviceMemory in_mem[2u];
    VkImageView    in_view[2u];

    VkImage        pyr_img[2u][SVP_PYR_LEVELS];
    VkDeviceMemory pyr_mem[2u][SVP_PYR_LEVELS];
    VkImageView    pyr_view[2u][SVP_PYR_LEVELS];

    VkImage        mv_tmp_img[2u][SVP_ME_LEVELS];
    VkDeviceMemory mv_tmp_mem[2u][SVP_ME_LEVELS];
    VkImageView    mv_tmp_view[2u][SVP_ME_LEVELS];

    VkImage        mv_img[2u][SVP_ME_LEVELS];
    VkDeviceMemory mv_mem[2u][SVP_ME_LEVELS];
    VkImageView    mv_view[2u][SVP_ME_LEVELS];

    VkImage        occ_img;
    VkDeviceMemory occ_mem;
    VkImageView    occ_view;

    VkImage        mv_hist_img;
    VkDeviceMemory mv_hist_mem;
    VkImageView    mv_hist_view;

    VkImage        dummy_img;
    VkDeviceMemory dummy_mem;
    VkImageView    dummy_view;
    VkImage        dummy_mv_img;
    VkDeviceMemory dummy_mv_mem;
    VkImageView    dummy_mv_view;
    VkBuffer       state_ssbo;
    VkDeviceMemory state_ssbo_mem;

    VkSampler      samp_lin;
    VkSampler      samp_near;

    VkDescriptorPool      pool;

    VkDescriptorSetLayout dsl_luma;
    VkPipelineLayout      pl_luma;
    VkPipeline            pipe_luma;
    VkDescriptorSet       ds_luma[2u];

    VkDescriptorSetLayout dsl_pyr;
    VkPipelineLayout      pl_pyr;
    VkPipeline            pipe_pyr;
    VkDescriptorSet       ds_pyr[2u][SVP_PYR_LEVELS - 1u];

    VkDescriptorSetLayout dsl_pan;
    VkPipelineLayout      pl_pan;
    VkPipeline            pipe_pan;
    VkDescriptorSet       ds_pan[2u];

    VkDescriptorSetLayout dsl_me_search;
    VkPipelineLayout      pl_me_search;
    VkPipeline            pipe_me_search;
    VkDescriptorSet       ds_me_search[2u][SVP_ME_LEVELS][2u];

    VkDescriptorSetLayout dsl_me_smooth;
    VkPipelineLayout      pl_me_smooth;
    VkPipeline            pipe_me_smooth;
    VkDescriptorSet       ds_me_smooth[2u][SVP_ME_LEVELS][2u];
    uint32_t me_levels;
    uint32_t base_lv;

    VkDescriptorSetLayout dsl_me_fb;
    VkPipelineLayout      pl_me_fb;
    VkPipeline            pipe_me_fb;
    VkDescriptorSet       ds_me_fb[2u];

    VkDescriptorSetLayout dsl_synth;
    VkPipelineLayout      pl_synth;
    VkPipeline            pipe_synth;
    VkDescriptorSet       ds_synth[2u][SVP_MAX_GEN_CAP];
};

static int svp_alloc_img(VkExtent2D ext, VkFormat fmt, VkImageUsageFlags usage,
                         VkImage *out_img, VkDeviceMemory *out_mem, VkImageView *out_view) {
    VkImageCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = fmt,
        .extent = { ext.width, ext.height, 1u },
        .mipLevels = 1u,
        .arrayLayers = 1u,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
    };
    if (vk.vkCreateImage(V.dev, &ici, NULL, out_img) != VK_SUCCESS) return 0;

    VkMemoryRequirements mr;
    vk.vkGetImageMemoryRequirements(V.dev, *out_img, &mr);
    uint32_t mt = vka_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0u);
    if (mt == UINT32_MAX) mt = vka_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0u);
    if (mt == UINT32_MAX) return 0;

    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = mr.size,
        .memoryTypeIndex = mt
    };
    if (vk.vkAllocateMemory(V.dev, &mai, NULL, out_mem) != VK_SUCCESS) return 0;
    if (vk.vkBindImageMemory(V.dev, *out_img, *out_mem, 0u) != VK_SUCCESS) return 0;

    if (out_view) {
        VkImageViewCreateInfo ivci = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = *out_img,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = fmt,
            .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u }
        };
        if (vk.vkCreateImageView(V.dev, &ivci, NULL, out_view) != VK_SUCCESS) return 0;
    }
    return 1;
}

static int svp_alloc_ssbo(VkDeviceSize sz, VkBuffer *buf, VkDeviceMemory *mem) {
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = sz,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };
    if (vk.vkCreateBuffer(V.dev, &bci, NULL, buf) != VK_SUCCESS) return 0;
    VkMemoryRequirements mr;
    vk.vkGetBufferMemoryRequirements(V.dev, *buf, &mr);
    uint32_t mt = vka_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0u);
    if (mt == UINT32_MAX) return 0;
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = mr.size,
        .memoryTypeIndex = mt
    };
    if (vk.vkAllocateMemory(V.dev, &mai, NULL, mem) != VK_SUCCESS) return 0;
    if (vk.vkBindBufferMemory(V.dev, *buf, *mem, 0u) != VK_SUCCESS) return 0;
    return 1;
}

static int svp_build_comp_pipe(const uint32_t *spv, size_t spv_bytes,
                               const VkDescriptorSetLayoutBinding *bindings, uint32_t bcount,
                               uint32_t push_bytes,
                               VkDescriptorSetLayout *out_dsl, VkPipelineLayout *out_pl, VkPipeline *out_pipe) {
    VkDescriptorSetLayoutCreateInfo dli = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = bcount,
        .pBindings = bindings
    };
    if (vk.vkCreateDescriptorSetLayout(V.dev, &dli, NULL, out_dsl) != VK_SUCCESS) return 0;

    VkPushConstantRange pcr = {
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0u,
        .size = push_bytes
    };
    VkPipelineLayoutCreateInfo pli = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1u,
        .pSetLayouts = out_dsl,
        .pushConstantRangeCount = push_bytes ? 1u : 0u,
        .pPushConstantRanges = push_bytes ? &pcr : NULL
    };
    if (vk.vkCreatePipelineLayout(V.dev, &pli, NULL, out_pl) != VK_SUCCESS) return 0;

    VkShaderModule mod = VK_NULL_HANDLE;
    VkShaderModuleCreateInfo smi = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = spv_bytes,
        .pCode = spv
    };
    if (vk.vkCreateShaderModule(V.dev, &smi, NULL, &mod) != VK_SUCCESS) return 0;

    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = mod,
            .pName = "main"
        },
        .layout = *out_pl
    };
    VkResult r = vk.vkCreateComputePipelines(V.dev, VK_NULL_HANDLE, 1u, &cpci, NULL, out_pipe);
    vk.vkDestroyShaderModule(V.dev, mod, NULL);
    return r == VK_SUCCESS;
}

static void svp_mem_barrier(VkCommandBuffer cb,
                            VkPipelineStageFlags src_st, VkAccessFlags src_acc,
                            VkPipelineStageFlags dst_st, VkAccessFlags dst_acc) {
    VkMemoryBarrier mb = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = src_acc,
        .dstAccessMask = dst_acc
    };
    vk.vkCmdPipelineBarrier(cb, src_st, dst_st, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
}

static void svp_destroy_img(VkImage *img, VkDeviceMemory *mem, VkImageView *view) {
    if (view && *view) { vk.vkDestroyImageView(V.dev, *view, NULL); *view = VK_NULL_HANDLE; }
    if (img  && *img)  { vk.vkDestroyImage(V.dev, *img, NULL);      *img  = VK_NULL_HANDLE; }
    if (mem  && *mem)  { vk.vkFreeMemory(V.dev, *mem, NULL);        *mem  = VK_NULL_HANDLE; }
}

static void svp_destroy_pipe(VkPipeline *p, VkPipelineLayout *pl, VkDescriptorSetLayout *dsl) {
    if (*p   && svp_fn.DestroyPipeline)            { svp_fn.DestroyPipeline(V.dev, *p, NULL);            *p   = VK_NULL_HANDLE; }
    if (*pl  && svp_fn.DestroyPipelineLayout)      { svp_fn.DestroyPipelineLayout(V.dev, *pl, NULL);     *pl  = VK_NULL_HANDLE; }
    if (*dsl && svp_fn.DestroyDescriptorSetLayout) { svp_fn.DestroyDescriptorSetLayout(V.dev, *dsl, NULL); *dsl = VK_NULL_HANDLE; }
}

void svp_chain_free(svp_chain *c) {
    if (!c) return;
    if (V.dev) {
        vka_queue_idle();
        load_svp_fns();
        if (c->qpool && svp_fn.DestroyQueryPool) svp_fn.DestroyQueryPool(V.dev, c->qpool, NULL);
        svp_destroy_pipe(&c->pipe_luma,      &c->pl_luma,      &c->dsl_luma);
        svp_destroy_pipe(&c->pipe_pyr,       &c->pl_pyr,       &c->dsl_pyr);
        svp_destroy_pipe(&c->pipe_pan,       &c->pl_pan,       &c->dsl_pan);
        svp_destroy_pipe(&c->pipe_me_search, &c->pl_me_search, &c->dsl_me_search);
        svp_destroy_pipe(&c->pipe_me_smooth, &c->pl_me_smooth, &c->dsl_me_smooth);
        svp_destroy_pipe(&c->pipe_me_fb,     &c->pl_me_fb,     &c->dsl_me_fb);
        svp_destroy_pipe(&c->pipe_synth,     &c->pl_synth,     &c->dsl_synth);

        if (c->pool && svp_fn.DestroyDescriptorPool) svp_fn.DestroyDescriptorPool(V.dev, c->pool, NULL);
        if (c->samp_lin)  vk.vkDestroySampler(V.dev, c->samp_lin, NULL);
        if (c->samp_near) vk.vkDestroySampler(V.dev, c->samp_near, NULL);
        if (c->state_ssbo && vk.vkDestroyBuffer) vk.vkDestroyBuffer(V.dev, c->state_ssbo, NULL);
        if (c->state_ssbo_mem) vk.vkFreeMemory(V.dev, c->state_ssbo_mem, NULL);

        svp_destroy_img(&c->dummy_img,    &c->dummy_mem,    &c->dummy_view);
        svp_destroy_img(&c->dummy_mv_img, &c->dummy_mv_mem, &c->dummy_mv_view);
        svp_destroy_img(&c->occ_img,      &c->occ_mem,      &c->occ_view);
        svp_destroy_img(&c->mv_hist_img,  &c->mv_hist_mem,  &c->mv_hist_view);

        for (uint32_t s = 0u; s < 2u; s++) {
            svp_destroy_img(&c->in_img[s], &c->in_mem[s], &c->in_view[s]);
            for (uint32_t lv = 0u; lv < SVP_PYR_LEVELS; lv++) {
                svp_destroy_img(&c->pyr_img[s][lv], &c->pyr_mem[s][lv], &c->pyr_view[s][lv]);
            }
            for (uint32_t mlv = 0u; mlv < SVP_ME_LEVELS; mlv++) {
                svp_destroy_img(&c->mv_tmp_img[s][mlv], &c->mv_tmp_mem[s][mlv], &c->mv_tmp_view[s][mlv]);
                svp_destroy_img(&c->mv_img[s][mlv],     &c->mv_mem[s][mlv],     &c->mv_view[s][mlv]);
            }
        }
    }
    free(c);
}

svp_chain *svp_chain_new(VkExtent2D ext, float flow_scale,
                         const VkImage *out_imgs, const VkImageView *out_views, size_t max_gen) {
    (void)out_imgs;
    if (!V.dev || !load_svp_fns()) return NULL;
    if (max_gen == 0u || max_gen > SVP_MAX_GEN_CAP) max_gen = 3u;

    svp_chain *c = (svp_chain *)calloc(1u, sizeof(svp_chain));
    if (!c) return NULL;
    c->ext               = ext;
    c->max_gen           = max_gen;
    c->shared_calls      = 0u;
    c->pyr_built_idx[0]  = UINT64_MAX;
    c->pyr_built_idx[1]  = UINT64_MAX;
    c->prof_active_slot  = -1;
    c->flow              = (int)(flow_scale * 100.0f + 0.5f);
    c->fp16              = 1;
    c->algo              = 2;
    c->rearm_auto        = 1;
    c->sad_cut           = 45;
    c->smooth            = 60;

    if (V.pd && svp_fn.GetPhysicalDeviceProperties && svp_fn.GetPhysicalDeviceQueueFamilyProperties &&
        svp_fn.CreateQueryPool && svp_fn.DestroyQueryPool && svp_fn.CmdResetQueryPool &&
        svp_fn.CmdWriteTimestamp && svp_fn.GetQueryPoolResults) {
        VkPhysicalDeviceProperties pdp;
        svp_fn.GetPhysicalDeviceProperties(V.pd, &pdp);
        uint32_t qf_cnt = 0u;
        svp_fn.GetPhysicalDeviceQueueFamilyProperties(V.pd, &qf_cnt, NULL);
        uint32_t valid_bits = 0u;
        if (qf_cnt > V.qf && qf_cnt <= 32u) {
            VkQueueFamilyProperties qfp[32u];
            svp_fn.GetPhysicalDeviceQueueFamilyProperties(V.pd, &qf_cnt, qfp);
            valid_bits = qfp[V.qf].timestampValidBits;
        }
        if (pdp.limits.timestampComputeAndGraphics && pdp.limits.timestampPeriod > 0.0f && valid_bits > 0u) {
            VkQueryPoolCreateInfo qpci = {
                .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                .queryType = VK_QUERY_TYPE_TIMESTAMP,
                .queryCount = SVP_PROF_SLOTS * 4u
            };
            if (svp_fn.CreateQueryPool(V.dev, &qpci, NULL, &c->qpool) == VK_SUCCESS) {
                c->ts_period_ns  = pdp.limits.timestampPeriod;
                c->ts_valid_bits = valid_bits;
                c->has_timer     = 1;
            }
        }
    }

    c->quality   = lsfg_cfg_quality ? 1 : 0;
    c->me_levels = c->quality ? 3u : 2u;
    c->base_lv   = c->quality ? 1u : 2u;
    uint32_t cw = ext.width, ch = ext.height;
    for (uint32_t lv = 0u; lv < SVP_PYR_LEVELS; lv++) {
        c->pyr_ext[lv].width  = cw < 4u ? 4u : cw;
        c->pyr_ext[lv].height = ch < 4u ? 4u : ch;
        cw = (cw + 1u) >> 1u;
        ch = (ch + 1u) >> 1u;
    }

    VkImageUsageFlags img_usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT;

    for (uint32_t s = 0u; s < 2u; s++) {
        if (!svp_alloc_img(ext, VK_FORMAT_R8G8B8A8_UNORM, img_usage, &c->in_img[s], &c->in_mem[s], &c->in_view[s])) {
            svp_chain_free(c); return NULL;
        }
        for (uint32_t lv = 0u; lv < SVP_PYR_LEVELS; lv++) {
            if (!svp_alloc_img(c->pyr_ext[lv], VK_FORMAT_R16G16_SFLOAT, img_usage,
                               &c->pyr_img[s][lv], &c->pyr_mem[s][lv], &c->pyr_view[s][lv])) {
                svp_chain_free(c); return NULL;
            }
        }
        for (uint32_t mlv = 0u; mlv < c->me_levels; mlv++) {
            VkExtent2D m_ext = c->pyr_ext[mlv + c->base_lv];
            if (!svp_alloc_img(m_ext, VK_FORMAT_R16G16B16A16_SFLOAT, img_usage,
                               &c->mv_tmp_img[s][mlv], &c->mv_tmp_mem[s][mlv], &c->mv_tmp_view[s][mlv]) ||
                !svp_alloc_img(m_ext, VK_FORMAT_R16G16B16A16_SFLOAT, img_usage,
                               &c->mv_img[s][mlv], &c->mv_mem[s][mlv], &c->mv_view[s][mlv])) {
                svp_chain_free(c); return NULL;
            }
        }
    }

    if (!svp_alloc_img(c->pyr_ext[c->base_lv], VK_FORMAT_R16G16B16A16_SFLOAT, img_usage, &c->occ_img, &c->occ_mem, &c->occ_view) ||
        !svp_alloc_img(c->pyr_ext[c->base_lv], VK_FORMAT_R16G16B16A16_SFLOAT, img_usage, &c->mv_hist_img, &c->mv_hist_mem, &c->mv_hist_view)) {
        svp_chain_free(c); return NULL;
    }

    VkExtent2D d1 = { 1u, 1u };
    if (!svp_alloc_img(d1, VK_FORMAT_R8G8B8A8_UNORM, img_usage, &c->dummy_img, &c->dummy_mem, &c->dummy_view) ||
        !svp_alloc_img(d1, VK_FORMAT_R16G16B16A16_SFLOAT, img_usage, &c->dummy_mv_img, &c->dummy_mv_mem, &c->dummy_mv_view)) {
        svp_chain_free(c); return NULL;
    }
    if (!svp_alloc_ssbo(256u, &c->state_ssbo, &c->state_ssbo_mem)) {
        svp_chain_free(c); return NULL;
    }
    if (vk.vkMapMemory) (void)vk.vkMapMemory(V.dev, c->state_ssbo_mem, 0u, 256u, 0u, &c->state_ptr);

    VkSamplerCreateInfo slin = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
    };
    VkSamplerCreateInfo snear = slin;
    snear.magFilter = VK_FILTER_NEAREST;
    snear.minFilter = VK_FILTER_NEAREST;
    if (vk.vkCreateSampler(V.dev, &slin,  NULL, &c->samp_lin)  != VK_SUCCESS ||
        vk.vkCreateSampler(V.dev, &snear, NULL, &c->samp_near) != VK_SUCCESS) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorPoolSize ps[4u] = {
        { VK_DESCRIPTOR_TYPE_SAMPLER,        128u },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  384u },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  192u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 64u  }
    };
    VkDescriptorPoolCreateInfo dpi = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 160u,
        .poolSizeCount = 4u,
        .pPoolSizes = ps
    };
    if (vk.vkCreateDescriptorPool(V.dev, &dpi, NULL, &c->pool) != VK_SUCCESS) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorSetLayoutBinding b_3img[3u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER,       1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    if (!svp_build_comp_pipe(k_svp_luma_spv, sizeof(k_svp_luma_spv), b_3img, 3u, sizeof(SvpLumaPush),
                             &c->dsl_luma, &c->pl_luma, &c->pipe_luma) ||
        !svp_build_comp_pipe(k_svp_pyr_down_spv, sizeof(k_svp_pyr_down_spv), b_3img, 3u, sizeof(SvpPyrPush),
                             &c->dsl_pyr, &c->pl_pyr, &c->pipe_pyr)) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorSetLayoutBinding b_pan[7u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    if (!svp_build_comp_pipe(k_svp_global_pan_spv, sizeof(k_svp_global_pan_spv), b_pan, 7u, sizeof(SvpPanPush),
                             &c->dsl_pan, &c->pl_pan, &c->pipe_pan)) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorSetLayoutBinding b_mes[7u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    if (!svp_build_comp_pipe(k_svp_me_search_spv, sizeof(k_svp_me_search_spv), b_mes, 7u, sizeof(SvpMeSearchPush),
                             &c->dsl_me_search, &c->pl_me_search, &c->pipe_me_search)) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorSetLayoutBinding b_msm[4u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER,       1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    if (!svp_build_comp_pipe(k_svp_me_smooth_spv, sizeof(k_svp_me_smooth_spv), b_msm, 4u, sizeof(SvpMeSmoothPush),
                             &c->dsl_me_smooth, &c->pl_me_smooth, &c->pipe_me_smooth)) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorSetLayoutBinding b_mfb[10u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 7u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 8u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 9u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    if (!svp_build_comp_pipe(k_svp_me_fb_spv, sizeof(k_svp_me_fb_spv), b_mfb, 10u, sizeof(SvpMeFbPush),
                             &c->dsl_me_fb, &c->pl_me_fb, &c->pipe_me_fb)) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorSetLayoutBinding b_syn[10u] = {
        { 0u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 7u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 8u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 9u, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    if (!svp_build_comp_pipe(k_svp_synth_p5_spv, sizeof(k_svp_synth_p5_spv), b_syn, 10u, sizeof(SvpSynthPush),
                             &c->dsl_synth, &c->pl_synth, &c->pipe_synth)) {
        svp_chain_free(c); return NULL;
    }

    VkDescriptorImageInfo  ii_samp = { .sampler = c->samp_lin };
    VkDescriptorBufferInfo bi_ssbo = { .buffer = c->state_ssbo, .offset = 0u, .range = 256u };
    VkDescriptorImageInfo  ii_hist = { .imageView = c->mv_hist_view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  ii_occ  = { .imageView = c->occ_view,     .imageLayout = VK_IMAGE_LAYOUT_GENERAL };

    for (uint32_t s = 0u; s < 2u; s++) {
        uint32_t prev = s ^ 1u;

        VkDescriptorSetAllocateInfo ai = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = c->pool, .descriptorSetCount = 1u, .pSetLayouts = &c->dsl_luma
        };
        if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_luma[s]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
        VkDescriptorImageInfo ii_in = { .imageView = c->in_view[s],     .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_p0 = { .imageView = c->pyr_view[s][0], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkWriteDescriptorSet w3[3u] = {
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_luma[s], .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,       .pImageInfo = &ii_samp },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_luma[s], .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &ii_in   },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_luma[s], .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &ii_p0   }
        };
        vk.vkUpdateDescriptorSets(V.dev, 3u, w3, 0u, NULL);

        ai.pSetLayouts = &c->dsl_pyr;
        for (uint32_t lv = 1u; lv < SVP_PYR_LEVELS; lv++) {
            if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_pyr[s][lv - 1u]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
            VkDescriptorImageInfo ii_src = { .imageView = c->pyr_view[s][lv - 1u], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            VkDescriptorImageInfo ii_dst = { .imageView = c->pyr_view[s][lv],      .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            w3[0].dstSet = w3[1].dstSet = w3[2].dstSet = c->ds_pyr[s][lv - 1u];
            w3[1].pImageInfo = &ii_src;
            w3[2].pImageInfo = &ii_dst;
            vk.vkUpdateDescriptorSets(V.dev, 3u, w3, 0u, NULL);
        }

        ai.pSetLayouts = &c->dsl_pan;
        if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_pan[s]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
        VkDescriptorImageInfo ii_pl3 = { .imageView = c->pyr_view[prev][3], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_cl3 = { .imageView = c->pyr_view[s][3],    .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_pl2 = { .imageView = c->pyr_view[prev][2], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_cl2 = { .imageView = c->pyr_view[s][2],    .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_cl0 = { .imageView = c->pyr_view[s][0], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkWriteDescriptorSet w_pan[7u] = {
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,        .pImageInfo  = &ii_samp },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_pl3  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_cl3  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_pl2  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_cl2  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_ssbo },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_pan[s], .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_cl0  }
        };
        vk.vkUpdateDescriptorSets(V.dev, 7u, w_pan, 0u, NULL);

        ai.pSetLayouts = &c->dsl_me_search;
        for (uint32_t mlv = 0u; mlv < c->me_levels; mlv++) {
            uint32_t pyr_lv = mlv + c->base_lv;
            uint32_t tex_lv = (pyr_lv == 3u) ? 3u : (pyr_lv - 1u);
            for (uint32_t dir = 0u; dir < 2u; dir++) {
                if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_me_search[s][mlv][dir]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
                uint32_t src_slot = (dir == 0u) ? prev : s;
                uint32_t ref_slot = (dir == 0u) ? s    : prev;
                VkImageView par_v = (mlv + 1u < c->me_levels) ? c->mv_view[dir][mlv + 1u] : c->dummy_mv_view;

                VkDescriptorImageInfo ii_msrc = { .imageView = c->pyr_view[src_slot][tex_lv], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkDescriptorImageInfo ii_mref = { .imageView = c->pyr_view[ref_slot][tex_lv], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkDescriptorImageInfo ii_mpar = { .imageView = par_v,                         .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkDescriptorImageInfo ii_mout = { .imageView = c->mv_tmp_view[dir][mlv],      .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkWriteDescriptorSet w_ms[7u] = {
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,        .pImageInfo  = &ii_samp },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_msrc },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_mref },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_mpar },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_hist },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_ssbo },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_search[s][mlv][dir], .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  .pImageInfo  = &ii_mout }
                };
                vk.vkUpdateDescriptorSets(V.dev, 7u, w_ms, 0u, NULL);
            }
        }

        ai.pSetLayouts = &c->dsl_me_smooth;
        for (uint32_t mlv = 1u; mlv < c->me_levels; mlv++) {
            uint32_t pyr_lv = mlv + c->base_lv;
            for (uint32_t dir = 0u; dir < 2u; dir++) {
                if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_me_smooth[s][mlv][dir]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
                uint32_t src_slot = (dir == 0u) ? prev : s;
                VkDescriptorImageInfo ii_inm  = { .imageView = c->mv_tmp_view[dir][mlv],       .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkDescriptorImageInfo ii_sle  = { .imageView = c->pyr_view[src_slot][pyr_lv],  .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkDescriptorImageInfo ii_outm = { .imageView = c->mv_view[dir][mlv],           .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
                VkWriteDescriptorSet w_sm[4u] = {
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_smooth[s][mlv][dir], .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,       .pImageInfo = &ii_samp },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_smooth[s][mlv][dir], .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &ii_inm  },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_smooth[s][mlv][dir], .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &ii_sle  },
                    { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_smooth[s][mlv][dir], .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &ii_outm }
                };
                vk.vkUpdateDescriptorSets(V.dev, 4u, w_sm, 0u, NULL);
            }
        }

        ai.pSetLayouts = &c->dsl_me_fb;
        if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_me_fb[s]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
        VkDescriptorImageInfo ii_tf = { .imageView = c->mv_tmp_view[0][0], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_tb = { .imageView = c->mv_tmp_view[1][0], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_of  = { .imageView = c->mv_view[0][0],             .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_ob  = { .imageView = c->mv_view[1][0],             .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_pfb = { .imageView = c->pyr_view[prev][c->base_lv],.imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkDescriptorImageInfo ii_cfb = { .imageView = c->pyr_view[s][c->base_lv],   .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
        VkWriteDescriptorSet w_fb[10u] = {
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,        .pImageInfo  = &ii_samp },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_tf   },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_tb   },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_pfb  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_cfb  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_ssbo },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  .pImageInfo  = &ii_of   },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 7u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  .pImageInfo  = &ii_ob   },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 8u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  .pImageInfo  = &ii_occ  },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_me_fb[s], .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  .pImageInfo  = &ii_hist }
        };
        vk.vkUpdateDescriptorSets(V.dev, 10u, w_fb, 0u, NULL);

        ai.pSetLayouts = &c->dsl_synth;
        for (size_t g = 0u; g < max_gen; g++) {
            if (vk.vkAllocateDescriptorSets(V.dev, &ai, &c->ds_synth[s][g]) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
            VkImageView dst_v = (out_views && out_views[g]) ? out_views[g] : c->dummy_view;
            VkDescriptorImageInfo si_c0  = { .imageView = c->in_view[prev],     .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            VkDescriptorImageInfo si_c1  = { .imageView = c->in_view[s],        .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            VkDescriptorImageInfo si_le0 = { .imageView = c->pyr_view[prev][0], .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            VkDescriptorImageInfo si_le1 = { .imageView = c->pyr_view[s][0],    .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            VkDescriptorImageInfo si_out = { .imageView = dst_v,                .imageLayout = VK_IMAGE_LAYOUT_GENERAL };
            VkWriteDescriptorSet w_syn[10u] = {
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,        .pImageInfo  = &ii_samp },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &si_c0   },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &si_c1   },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &si_le0  },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &si_le1  },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_of   },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_ob   },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 7u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  .pImageInfo  = &ii_occ  },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 8u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_ssbo },
                { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = c->ds_synth[s][g], .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  .pImageInfo  = &si_out  }
            };
            vk.vkUpdateDescriptorSets(V.dev, 10u, w_syn, 0u, NULL);
        }
    }

    VkCommandPool tmp_cp = VK_NULL_HANDLE;
    VkCommandPoolCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
        .queueFamilyIndex = V.qf
    };
    if (vk.vkCreateCommandPool(V.dev, &cpci, NULL, &tmp_cp) != VK_SUCCESS) { svp_chain_free(c); return NULL; }
    VkCommandBuffer cb = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo cbai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = tmp_cp, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1u
    };
    vk.vkAllocateCommandBuffers(V.dev, &cbai, &cb);
    VkCommandBufferBeginInfo bi = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };
    vk.vkBeginCommandBuffer(cb, &bi);

    VkClearColorValue zc = { .float32 = { 0.0f, 0.0f, 0.0f, 1.0f } };
    VkImageSubresourceRange zr = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };

    if (svp_fn.CmdFillBuffer) svp_fn.CmdFillBuffer(cb, c->state_ssbo, 0u, 256u, 0u);
    if (c->has_timer) svp_fn.CmdResetQueryPool(cb, c->qpool, 0u, SVP_PROF_SLOTS * 4u);

    VkImage init_imgs[4u] = { c->dummy_img, c->dummy_mv_img, c->occ_img, c->mv_hist_img };
    for (uint32_t i = 0u; i < 4u; i++) {
        vka_img_barrier(cb, init_imgs[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
        vk.vkCmdClearColorImage(cb, init_imgs[i], VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
    }

    for (uint32_t s = 0u; s < 2u; s++) {
        vka_img_barrier(cb, c->in_img[s], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
        vk.vkCmdClearColorImage(cb, c->in_img[s], VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
        for (uint32_t lv = 0u; lv < SVP_PYR_LEVELS; lv++) {
            vka_img_barrier(cb, c->pyr_img[s][lv], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
            vk.vkCmdClearColorImage(cb, c->pyr_img[s][lv], VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
        }
        for (uint32_t mlv = 0u; mlv < c->me_levels; mlv++) {
            vka_img_barrier(cb, c->mv_tmp_img[s][mlv], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
            vk.vkCmdClearColorImage(cb, c->mv_tmp_img[s][mlv], VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
            vka_img_barrier(cb, c->mv_img[s][mlv], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
            vk.vkCmdClearColorImage(cb, c->mv_img[s][mlv], VK_IMAGE_LAYOUT_GENERAL, &zc, 1u, &zr);
        }
    }
    vk.vkEndCommandBuffer(cb);

    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1u, .pCommandBuffers = &cb };
    pthread_mutex_lock(&V.qmu);
    vk.vkQueueSubmit(V.q, 1u, &si, VK_NULL_HANDLE);
    vk.vkQueueWaitIdle(V.q);
    pthread_mutex_unlock(&V.qmu);
    svp_fn.DestroyCommandPool(V.dev, tmp_cp, NULL);

    VLOG("[MEMC-VK] %s FP16 + Telemetry ready (hwTimer=%d, period=%.2fns): L0=%ux%u, MV=%ux%u",
         c->quality ? "Ultra-L1 (100%)" : "Eco-L2 (5-Tap L0)",
         c->has_timer, c->ts_period_ns,
         c->pyr_ext[0].width, c->pyr_ext[0].height,
         c->pyr_ext[c->base_lv].width, c->pyr_ext[c->base_lv].height);
    return c;
}

int svp_chain_needs_rebuild(const svp_chain *c, int quality, int fp16, int flow) {
    (void)fp16; (void)flow;
    if (!c) return 1;
    return c->quality != (quality ? 1 : 0);
}

void svp_chain_set_params(svp_chain *c, int algo, int sad_cut, int smooth, int uithresh) {
    if (!c) return;
    if (c->algo != algo && algo == 2) c->rearm_auto = 1;
    c->algo     = algo;
    c->sad_cut  = sad_cut;
    c->smooth   = smooth;
    c->uithresh = uithresh;
}

VkImage svp_chain_input(svp_chain *c, uint64_t frame_idx) {
    return c->in_img[(uint32_t)(frame_idx & 1u)];
}

static void svp_build_slot_pyramid(svp_chain *c, VkCommandBuffer cb, uint32_t slot) {
    SvpLumaPush p_luma = {
        .width  = (int32_t)c->ext.width,
        .height = (int32_t)c->ext.height,
        .inv_w  = 1.0f / (float)c->pyr_ext[0].width,
        .inv_h  = 1.0f / (float)c->pyr_ext[0].height
    };
    vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_luma);
    vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_luma, 0u, 1u, &c->ds_luma[slot], 0u, NULL);
    svp_fn.CmdPushConstants(cb, c->pl_luma, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_luma), &p_luma);
    vk.vkCmdDispatch(cb, (c->ext.width + 7u) / 8u, (c->ext.height + 7u) / 8u, 1u);

    vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_pyr);
    for (uint32_t lv = 1u; lv < SVP_PYR_LEVELS; lv++) {
        svp_mem_barrier(cb,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        VkExtent2D src_e = c->pyr_ext[lv - 1u];
        VkExtent2D dst_e = c->pyr_ext[lv];
        SvpPyrPush p_pyr = {
            .dst_w     = (int32_t)dst_e.width,
            .dst_h     = (int32_t)dst_e.height,
            .dst_inv_w = 1.0f / (float)dst_e.width,
            .dst_inv_h = 1.0f / (float)dst_e.height,
            .src_inv_w = 1.0f / (float)src_e.width,
            .src_inv_h = 1.0f / (float)src_e.height
        };
        vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_pyr, 0u, 1u, &c->ds_pyr[slot][lv - 1u], 0u, NULL);
        svp_fn.CmdPushConstants(cb, c->pl_pyr, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_pyr), &p_pyr);
        vk.vkCmdDispatch(cb, (dst_e.width + 7u) / 8u, (dst_e.height + 7u) / 8u, 1u);
    }
}

void svp_chain_shared(svp_chain *c, VkCommandBuffer cb, uint64_t frame_idx) {
    if (!c) return;
    uint32_t cur  = (uint32_t)(frame_idx & 1u);
    uint32_t prev = cur ^ 1u;
    float l0_inv_w = 1.0f / (float)c->pyr_ext[0].width;
    float l0_inv_h = 1.0f / (float)c->pyr_ext[0].height;
    float sm_str   = (float)c->smooth / 100.0f;

    int do_prof = lsfg_log_on();
    uint32_t prof_ps = 0u;
    if (do_prof) {
        double now_s = svp_mono_s();
        if (!c->prof_was_on) {
            c->prof_was_on         = 1;
            c->prof_last_log_s     = now_s;
            c->prof_last_cpu_ticks = svp_self_cpu_ticks();
            c->prof_win_calls      = 0u;
            c->prof_samples        = 0u;
            c->prof_sum_me_ms      = 0.0;
            c->prof_sum_warp_ms    = 0.0;
            c->prof_sum_ng         = 0u;
            memset(c->prof_slot_state, 0, sizeof(c->prof_slot_state));
        }
        c->prof_win_calls++;

        if (c->has_timer) {
            prof_ps = c->prof_cursor % SVP_PROF_SLOTS;
            c->prof_cursor++;
            uint32_t qbase = prof_ps * 4u;

            if (c->prof_slot_state[prof_ps] == 3u) {
                uint64_t qts[4u] = {0};
                VkResult qr = svp_fn.GetQueryPoolResults(
                    V.dev, c->qpool, qbase, 4u, sizeof(qts), qts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
                if (qr == VK_SUCCESS) {
                    uint64_t mask = (c->ts_valid_bits >= 64u) ? UINT64_MAX : ((1ULL << c->ts_valid_bits) - 1ULL);
                    double me_ms   = (double)((qts[1] - qts[0]) & mask) * (double)c->ts_period_ns * 1e-6;
                    double warp_ms = (double)((qts[3] - qts[2]) & mask) * (double)c->ts_period_ns * 1e-6;
                    if (me_ms >= 0.0 && me_ms < 200.0 && warp_ms >= 0.0 && warp_ms < 200.0) {
                        c->prof_sum_me_ms   += me_ms;
                        c->prof_sum_warp_ms += warp_ms;
                        c->prof_sum_ng      += c->prof_slot_ng[prof_ps];
                        c->prof_samples++;
                    }
                }
            }
            c->prof_slot_state[prof_ps] = 0u;
            svp_fn.CmdResetQueryPool(cb, c->qpool, qbase, 4u);
            svp_fn.CmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, c->qpool, qbase + 0u);
            c->prof_active_slot        = (int32_t)prof_ps;
            c->prof_active_frame       = frame_idx;
            c->prof_slot_state[prof_ps] = 1u;
        }

        double dt = now_s - c->prof_last_log_s;
        if (dt >= 2.0) {
            uint64_t cur_ticks = svp_self_cpu_ticks();
            long clk_hz = sysconf(_SC_CLK_TCK);
            long ncores = sysconf(_SC_NPROCESSORS_CONF);
            if (clk_hz <= 0) clk_hz = 100;
            if (ncores <= 0) ncores = 8;
            double cpu_pct = 0.0;
            if (cur_ticks >= c->prof_last_cpu_ticks) {
                double cpu_s = (double)(cur_ticks - c->prof_last_cpu_ticks) / (double)clk_hz;
                cpu_pct = (cpu_s / (dt * (double)ncores)) * 100.0;
            }
            char pwr_buf[128];
            svp_format_power_info(pwr_buf, sizeof(pwr_buf));

            if (c->prof_samples > 0u) {
                double avg_me   = c->prof_sum_me_ms   / (double)c->prof_samples;
                double avg_warp = c->prof_sum_warp_ms / (double)c->prof_samples;
                double avg_tot  = avg_me + avg_warp;
                double avg_ng   = (double)c->prof_sum_ng / (double)c->prof_samples;
                double gpu_duty = ((avg_tot * (double)c->prof_win_calls) / (dt * 1000.0)) * 100.0;
                char mstr[64];
                if (c->algo == 2 && c->state_ptr) {
                    const volatile float *sf = (const volatile float *)c->state_ptr;
                    const volatile uint32_t *su = (const volatile uint32_t *)c->state_ptr;
                    int det = (sf[10] > 0.5f) ? 1 : 0, lck = (sf[11] > 0.5f) ? 1 : 0;
                    uint32_t scnt = su[12], dcnt = su[13];
                    float aprob = sf[17];
                    int ad = atomic_load(&g_auto_delay), as = atomic_load(&g_auto_scan);
                    int el = (c->auto_start_s > 0.0) ? (int)(now_s - c->auto_start_s) : 0;
                    if (lck) {
                        snprintf(mstr, sizeof(mstr), "auto->%s[LOCKED]", det ? "movie" : "anime");
                        if (!c->auto_logged_lock && scnt > 0u) {
                            c->auto_logged_lock = 1;
                            VLOG("[MEMC-AUTO] LOCKED -> %s (anime_prob=%.0f%% | flat=%.0f%%, grain=%.0f%%, ink=%.0f%%, dup12=%.0f%%, n=%u)",
                                 det ? "MOVIE" : "ANIME", aprob * 100.0f,
                                 (sf[14] / (float)scnt) * 100.0f, (sf[15] / (float)scnt) * 100.0f,
                                 (sf[16] / (float)scnt) * 100.0f, ((float)dcnt / (float)scnt) * 100.0f, scnt);
                        }
                    } else if (el < ad) {
                        snprintf(mstr, sizeof(mstr), "auto[WAIT %d/%ds]", el, ad);
                    } else {
                        int vs = el - ad; if (vs > as) vs = as;
                        snprintf(mstr, sizeof(mstr), "auto[VOTE %d/%ds a=%.0f%%]", vs, as, aprob * 100.0f);
                    }
                } else snprintf(mstr, sizeof(mstr), "%s", c->algo == 2 ? "auto" : (c->algo ? "movie" : "anime"));
                VLOG("[MEMC-LOAD] Mode=%s | GPU_MEMC=%.2fms/f (ME=%.2fms+Warp=%.2fms) | GPU_Duty=%.1f%% | CPU=%.1f%% | %s",
                     mstr, avg_tot, avg_me, avg_warp, gpu_duty, cpu_pct, pwr_buf);
            } else {
                VLOG("[MEMC-LOAD] App_CPU=%.1f%% (%ld-core) | %s", cpu_pct, ncores, pwr_buf);
            }

            c->prof_last_log_s     = now_s;
            c->prof_last_cpu_ticks = cur_ticks;
            c->prof_win_calls      = 0u;
            c->prof_samples        = 0u;
            c->prof_sum_me_ms      = 0.0;
            c->prof_sum_warp_ms    = 0.0;
            c->prof_sum_ng         = 0u;
        }
    } else {
        c->prof_was_on      = 0;
        c->prof_active_slot = -1;
    }

    svp_mem_barrier(cb,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);

    int was_cold = 0;
    if (frame_idx > 0u && c->pyr_built_idx[prev] != (frame_idx - 1u)) {
        svp_build_slot_pyramid(c, cb, prev);
        c->pyr_built_idx[prev] = frame_idx - 1u;
        was_cold = 1;
        svp_mem_barrier(cb,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    }

    svp_build_slot_pyramid(c, cb, cur);
    c->pyr_built_idx[cur] = frame_idx;
    int has_hist = (!was_cold && c->shared_calls >= 2u) ? 1 : 0;

    svp_mem_barrier(cb,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    double pan_now_s = svp_mono_s();
    int a_delay = atomic_load(&g_auto_delay);
    int a_scan  = atomic_load(&g_auto_scan);
    if (c->rearm_auto || c->auto_start_s <= 0.0) {
        c->auto_start_s = pan_now_s;
        c->auto_logged_lock = 0;
    }
    double a_el = pan_now_s - c->auto_start_s;
    int a_phase = (a_el < (double)a_delay) ? 0 : ((a_el < (double)(a_delay + a_scan)) ? 1 : 2);
    SvpPanPush p_pan = {
        .l0_w       = (float)c->pyr_ext[0].width,
        .l0_h       = (float)c->pyr_ext[0].height,
        .l0_inv_w   = l0_inv_w,
        .l0_inv_h   = l0_inv_h,
        .l2_inv_w   = 1.0f / (float)c->pyr_ext[2].width,
        .l2_inv_h   = 1.0f / (float)c->pyr_ext[2].height,
        .l3_inv_w   = 1.0f / (float)c->pyr_ext[3].width,
        .l3_inv_h   = 1.0f / (float)c->pyr_ext[3].height,
        .sad_thresh = (float)c->sad_cut / 100.0f,
        .reset_hist = has_hist ? 0 : 1,
        .mv_blocks  = (int32_t)(c->pyr_ext[2].width * c->pyr_ext[2].height),
        .cfg_algo   = (int32_t)c->algo,
        .auto_phase = a_phase,
        .reset_algo = c->rearm_auto
    };
    c->rearm_auto = 0;
    c->shared_calls++;

    vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_pan);
    vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_pan, 0u, 1u, &c->ds_pan[cur], 0u, NULL);
    svp_fn.CmdPushConstants(cb, c->pl_pan, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_pan), &p_pan);
    vk.vkCmdDispatch(cb, 1u, 1u, 1u);

    svp_mem_barrier(cb,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    for (int mlv_i = (int)c->me_levels - 1; mlv_i >= 1; mlv_i--) {
        uint32_t mlv    = (uint32_t)mlv_i;
        uint32_t pyr_lv = mlv + c->base_lv;
        uint32_t tex_lv = (pyr_lv == 3u) ? 3u : (pyr_lv - 1u);
        VkExtent2D e_cur = c->pyr_ext[pyr_lv];
        VkExtent2D e_ref = c->pyr_ext[tex_lv];
        uint32_t gx = (e_cur.width + 7u) / 8u, gy = (e_cur.height + 7u) / 8u;
        float sc_px = (pyr_lv == 3u) ? 8.0f : 4.0f;

        vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_me_search);
        for (uint32_t dir = 0u; dir < 2u; dir++) {
            SvpMeSearchPush p_ms = {
                .width = (int32_t)e_cur.width, .height = (int32_t)e_cur.height,
                .inv_w = 1.0f / (float)e_cur.width, .inv_h = 1.0f / (float)e_cur.height,
                .ref_inv_w = 1.0f / (float)e_ref.width, .ref_inv_h = 1.0f / (float)e_ref.height,
                .l0_inv_w = l0_inv_w, .l0_inv_h = l0_inv_h,
                .scale_px = sc_px, .dir_sign = (dir == 0u) ? 1.0f : -1.0f,
                .smooth_str = sm_str, .has_parent = (mlv + 1u < c->me_levels) ? 1 : 0,
                .use_temporal = has_hist, .level_idx = (int32_t)pyr_lv
            };
            vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_me_search, 0u, 1u, &c->ds_me_search[cur][mlv][dir], 0u, NULL);
            svp_fn.CmdPushConstants(cb, c->pl_me_search, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_ms), &p_ms);
            vk.vkCmdDispatch(cb, gx, gy, 1u);
        }
        svp_mem_barrier(cb,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);

        vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_me_smooth);
        SvpMeSmoothPush p_sm = {
            .width = (int32_t)e_cur.width, .height = (int32_t)e_cur.height,
            .inv_w = 1.0f / (float)e_cur.width, .inv_h = 1.0f / (float)e_cur.height,
            .smooth_str = sm_str
        };
        for (uint32_t dir = 0u; dir < 2u; dir++) {
            vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_me_smooth, 0u, 1u, &c->ds_me_smooth[cur][mlv][dir], 0u, NULL);
            svp_fn.CmdPushConstants(cb, c->pl_me_smooth, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_sm), &p_sm);
            vk.vkCmdDispatch(cb, gx, gy, 1u);
        }
        svp_mem_barrier(cb,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    }

    {
        uint32_t pyr_lv = c->base_lv;
        uint32_t tex_lv = pyr_lv - 1u;
        VkExtent2D eb = c->pyr_ext[pyr_lv];
        VkExtent2D er = c->pyr_ext[tex_lv];
        uint32_t gxb = (eb.width + 7u) / 8u, gyb = (eb.height + 7u) / 8u;
        float sc_px = (pyr_lv == 1u) ? 2.0f : 4.0f;

        vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_me_search);
        for (uint32_t dir = 0u; dir < 2u; dir++) {
            SvpMeSearchPush p_ms = {
                .width = (int32_t)eb.width, .height = (int32_t)eb.height,
                .inv_w = 1.0f / (float)eb.width, .inv_h = 1.0f / (float)eb.height,
                .ref_inv_w = 1.0f / (float)er.width, .ref_inv_h = 1.0f / (float)er.height,
                .l0_inv_w = l0_inv_w, .l0_inv_h = l0_inv_h,
                .scale_px = sc_px, .dir_sign = (dir == 0u) ? 1.0f : -1.0f,
                .smooth_str = sm_str, .has_parent = 1, .use_temporal = has_hist, .level_idx = (int32_t)pyr_lv
            };
            vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_me_search, 0u, 1u, &c->ds_me_search[cur][0u][dir], 0u, NULL);
            svp_fn.CmdPushConstants(cb, c->pl_me_search, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_ms), &p_ms);
            vk.vkCmdDispatch(cb, gxb, gyb, 1u);
        }
        svp_mem_barrier(cb,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

        float bad_lim = 0.085f + 0.14f * ((float)c->sad_cut / 100.0f);
        SvpMeFbPush p_fb = {
            .width = (int32_t)eb.width, .height = (int32_t)eb.height,
            .inv_w = 1.0f / (float)eb.width, .inv_h = 1.0f / (float)eb.height,
            .l0_inv_w = l0_inv_w, .l0_inv_h = l0_inv_h,
            .smooth_str = sm_str, .bad_sad_lim = bad_lim
        };
        vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_me_fb);
        vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_me_fb, 0u, 1u, &c->ds_me_fb[cur], 0u, NULL);
        svp_fn.CmdPushConstants(cb, c->pl_me_fb, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(p_fb), &p_fb);
        vk.vkCmdDispatch(cb, gxb, gyb, 1u);

        svp_mem_barrier(cb,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    }

    if (do_prof && c->has_timer && c->prof_active_slot == (int32_t)prof_ps && c->prof_slot_state[prof_ps] == 1u) {
        svp_fn.CmdWriteTimestamp(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, c->qpool, prof_ps * 4u + 1u);
        c->prof_slot_state[prof_ps] = 2u;
    }
}

void svp_chain_generate(svp_chain *c, VkCommandBuffer cb, uint64_t frame_idx, size_t total_gen, size_t gen_idx) {
    if (!c || gen_idx >= c->max_gen) return;
    uint32_t cur = (uint32_t)(frame_idx & 1u);
    float alpha = (float)(gen_idx + 1u) / (float)(total_gen + 1u);

    int track_ts = (c->has_timer && c->prof_active_slot >= 0 && c->prof_active_frame == frame_idx);
    uint32_t ps = track_ts ? (uint32_t)c->prof_active_slot : 0u;

    if (track_ts && gen_idx == 0u && c->prof_slot_state[ps] == 2u) {
        svp_fn.CmdWriteTimestamp(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, c->qpool, ps * 4u + 2u);
    }

    SvpSynthPush pc = {
        .width      = (int32_t)c->ext.width,
        .height     = (int32_t)c->ext.height,
        .inv_w      = 1.0f / (float)c->ext.width,
        .inv_h      = 1.0f / (float)c->ext.height,
        .alpha      = alpha,
        .algo       = (int32_t)c->algo,
        .sad_thresh = (float)c->sad_cut / 100.0f,
        .smooth_str = (float)c->smooth / 100.0f
    };
    vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe_synth);
    vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl_synth, 0u, 1u, &c->ds_synth[cur][gen_idx], 0u, NULL);
    svp_fn.CmdPushConstants(cb, c->pl_synth, VK_SHADER_STAGE_COMPUTE_BIT, 0u, sizeof(pc), &pc);
    vk.vkCmdDispatch(cb, (c->ext.width + 7u) / 8u, (c->ext.height + 7u) / 8u, 1u);

    if (track_ts && (gen_idx + 1u) == total_gen && c->prof_slot_state[ps] == 2u) {
        svp_fn.CmdWriteTimestamp(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, c->qpool, ps * 4u + 3u);
        c->prof_slot_ng[ps]    = (uint32_t)total_gen;
        c->prof_slot_state[ps] = 3u;
        c->prof_active_slot    = -1;
    }

    svp_mem_barrier(cb,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT);
}
