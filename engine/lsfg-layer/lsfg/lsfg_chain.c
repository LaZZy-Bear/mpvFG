// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

// SPDX-FileCopyrightText: Copyright 2025 lsfg-vk
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(__ANDROID__)
#include "../vka.h"
#include "lsfg.h"
#include <stdlib.h>
#include <string.h>

#define LSFG_QUAL_FEAT_FMT VK_FORMAT_R8G8B8A8_UNORM
#define LSFG_QUAL_FLOW_FMT VK_FORMAT_R8_UNORM
int lsfg_cfg_quality  = 1;
int lsfg_cfg_fp16     = 0;
int lsfg_cfg_uithresh = 30;

#define LSFG_FORMAT VK_FORMAT_R8G8B8A8_UNORM
#define LSFG_FLOW_FORMAT VK_FORMAT_R8_UNORM
#define LSFG_MOTION_FORMAT VK_FORMAT_R16G16B16A16_SFLOAT
enum { HIST = 3, MIPS = 7, ALPHA_STAGES = 4, BETA_STAGES = 5, BETA_OUTPUTS = 6, GAMMA_STAGES = 5, DELTA_STAGES = 10, DELTA_N = 3, FIRST_DELTA_LEVEL = 4,
       MAX_IMAGES = 320, MAX_UBO = 48, DESCRIPTORS_PER_TYPE = 8192, FIXED_SETS = 128, SETS_PER_SLOT = 160 };

typedef struct { VkImage img; VkDeviceMemory mem; VkImageView view; VkExtent2D ext; VkFormat fmt; } limg;
typedef struct { VkDescriptorSetLayout dsl; VkPipelineLayout pl; VkPipeline pipe; } lpass;
typedef struct { struct { float ts; int fi, fis; } key; VkDeviceSize off; } lubo;

struct lsfg_chain {
    int bad, built_quality, built_fp16, built_flow_pct, built_uithresh;
    float ui_thresh_f;
    VkDescriptorPool pool; VkCommandPool cpool;
    VkSampler samp, samp_border, samp_edge;
    VkBuffer ubuf; VkDeviceMemory umem; uint8_t *umap; VkDeviceSize ustride; lubo ubo[MAX_UBO]; int nubo;
    limg imgs[MAX_IMAGES]; int nimg;
    limg *frames[2];
    limg *dummy_motion; // สำหรับชิป Mali-G615 แทน Null Descriptor
    // mipmaps
    lpass mip_pass; VkDescriptorSet mip_sets[2]; VkExtent2D flow_ext; limg *mip[MIPS];
    // alpha
    lpass alpha_pass[ALPHA_STAGES];
    struct { limg *input, *t1[2], *t2[2], *t3[4], *out[HIST][4]; VkDescriptorSet sets[ALPHA_STAGES - 1], last[HIST]; } alpha[MIPS];
    // beta
    lpass beta_pass[BETA_STAGES];
    VkDescriptorSet beta_first[HIST], beta_sets[BETA_STAGES - 1]; limg *beta_t1[2], *beta_t2[2], *beta_out[BETA_OUTPUTS];
    // gamma
    lpass gamma_pass[GAMMA_STAGES];
    struct { limg *t1[4], *t2[4], *out; struct { VkDescriptorSet first[HIST], sets[GAMMA_STAGES - 1]; } g[LSFG_GENERATION_SLOTS]; } gamma[MIPS];
    // delta
    lpass delta_pass[DELTA_STAGES];
    struct { limg *t1[4], *t2[4], *out1, *out2; struct { VkDescriptorSet first[HIST], sixth[HIST], sets[DELTA_STAGES - 2]; } g[LSFG_GENERATION_SLOTS]; } delta[DELTA_N];
    // generate
    lpass gen_pass; VkDescriptorSet gen_sets[LSFG_GENERATION_SLOTS][LSFG_MAX_GENERATIONS][2]; VkExtent2D out_ext;
};

// Entry points the replay's table (vka.h) does not carry
#define LSFG_FNS(X) X(vkDestroyPipeline) X(vkDestroyPipelineLayout) X(vkDestroyDescriptorSetLayout) X(vkDestroyDescriptorPool) X(vkDestroyCommandPool)
static struct { LSFG_FNS(VKA_DECL) } lk;
static int lk_load(void) {
    static int state;
    if (!state) {
        state = 1;
#define LK_LOAD(f) lk.f = (PFN_##f)vk.vkGetDeviceProcAddr(V.dev, #f); if (!lk.f) { VRED("mpvfg: no %s", #f); state = -1; }
        LSFG_FNS(LK_LOAD)
#undef LK_LOAD
    }
    return state > 0;
}

static size_t gen_slot(size_t count, size_t gen) { return (count - 1) * count / 2 + gen; }
static float slot_timestamp(size_t slot) {
    size_t count = 1; while (gen_slot(count + 1, 0) <= slot) count++;
    return (float)(slot - gen_slot(count, 0) + 1) / (float)(count + 1);
}
static uint32_t groups(uint32_t size, uint32_t shift) { return (size + (1u << shift) - 1) >> shift; }

// ---------- Resources ----------
static limg *img_new(lsfg_chain *c, VkExtent2D ext, VkFormat fmt) {
    if (c->bad) return NULL;
    if (c->nimg >= MAX_IMAGES) { VRED("mpvfg: more than %d images", MAX_IMAGES); c->bad = 1; return NULL; }
    limg *im = &c->imgs[c->nimg++];
    im->ext = (VkExtent2D){ext.width ? ext.width : 1, ext.height ? ext.height : 1}; im->fmt = fmt;
    VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = fmt, .extent = {im->ext.width, im->ext.height, 1}, .mipLevels = 1, .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT};
    VkResult r = vk.vkCreateImage(V.dev, &ci, NULL, &im->img);
    VkMemoryRequirements mr = {0}; if (!r) vk.vkGetImageMemoryRequirements(V.dev, im->img, &mr);
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = vka_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0)};
    if (!r && ai.memoryTypeIndex == UINT32_MAX) r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (!r) r = vk.vkAllocateMemory(V.dev, &ai, NULL, &im->mem);
    if (!r) r = vk.vkBindImageMemory(V.dev, im->img, im->mem, 0);
    VkImageViewCreateInfo vi = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im->img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = fmt, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    if (!r) r = vk.vkCreateImageView(V.dev, &vi, NULL, &im->view);
    if (r) { VRED("mpvfg: image %ux%u format %d: %d", im->ext.width, im->ext.height, fmt, r); c->bad = 1; return NULL; }
    return im;
}

static VkSampler sampler_new(lsfg_chain *c, VkSamplerAddressMode mode, VkCompareOp op, int white) {
    VkSamplerCreateInfo si = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR, .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = mode, .addressModeV = mode, .addressModeW = mode, .compareOp = op, .maxLod = VK_LOD_CLAMP_NONE,
        .borderColor = white ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE : VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK};
    VkSampler s = VK_NULL_HANDLE;
    if (vk.vkCreateSampler(V.dev, &si, NULL, &s)) { VRED("mpvfg: sampler"); c->bad = 1; }
    return s;
}

typedef struct { uint32_t input_offset[2], first_iter, first_iter_s, advanced_color_kind, hdr_support; float resolution_inv_scale, timestamp, ui_threshold; uint32_t pad[3]; } lconst;
_Static_assert(sizeof(lconst) == 48, "LsfgConstants");
static VkDeviceSize ubo_get(lsfg_chain *c, float flow_scale, float ts, int fi, int fis) {
    for (int i = 0; i < c->nubo; i++) if (c->ubo[i].key.ts == ts && c->ubo[i].key.fi == fi && c->ubo[i].key.fis == fis) return c->ubo[i].off;
    if (c->nubo >= MAX_UBO) { VRED("mpvfg: more than %d constant blocks", MAX_UBO); c->bad = 1; return 0; }
    lubo *u = &c->ubo[c->nubo]; u->key.ts = ts; u->key.fi = fi; u->key.fis = fis; u->off = (VkDeviceSize)c->nubo * c->ustride; c->nubo++;
    lconst k = {{0, 0}, fi ? 1u : 0u, fis ? 1u : 0u, 0, 0, 1.0f / flow_scale, ts, c->ui_thresh_f, {0, 0, 0}};
    if (c->umap) memcpy(c->umap + u->off, &k, sizeof k);
    return u->off;
}

void lsfg_chain_set_uithresh(lsfg_chain *c, int uithresh_pct) {
    if (!c || !c->umap || c->built_uithresh == uithresh_pct) return;
    c->built_uithresh = uithresh_pct;
    c->ui_thresh_f = (float)uithresh_pct / 100.0f;
    for (int i = 0; i < c->nubo; i++) {
        lconst *k = (lconst *)(c->umap + c->ubo[i].off);
        k->ui_threshold = c->ui_thresh_f;
    }
    VLOG("Updated ui_threshold live -> %.2f (%d%%)", c->ui_thresh_f, uithresh_pct);
}

int lsfg_chain_needs_rebuild(const lsfg_chain *c, int quality, int fp16, int flow_pct) {
    if (!c) return 1;
    return (c->built_quality != (quality ? 1 : 0)) ||
           (c->built_fp16 != (fp16 ? 1 : 0)) ||
           (c->built_flow_pct != flow_pct);
}

typedef struct { int n; VkDescriptorType t; } lbind;
static void pass_new(lsfg_chain *c, lpass *p, const lsfg_modules *mods, uint32_t id, const lbind *b, int nb) {
    if (c->bad) return;
    VkDescriptorSetLayoutBinding bs[32]; uint32_t n = 0;
    for (int i = 0; i < nb; i++) for (int j = 0; j < b[i].n && n < 32; j++, n++) bs[n] = (VkDescriptorSetLayoutBinding){n, b[i].t, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dl = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = n, .pBindings = bs};
    VkResult r = vk.vkCreateDescriptorSetLayout(V.dev, &dl, NULL, &p->dsl);
    VkPipelineLayoutCreateInfo li = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &p->dsl};
    if (!r) r = vk.vkCreatePipelineLayout(V.dev, &li, NULL, &p->pl);
    const lsfg_module *m = lsfg_module_get(mods, id);
    VkShaderModule sm = VK_NULL_HANDLE;
    VkShaderModuleCreateInfo mi = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = m ? m->nwords * 4u : 0, .pCode = m ? m->words : NULL};
    if (!r) r = m ? vk.vkCreateShaderModule(V.dev, &mi, NULL, &sm) : VK_ERROR_INITIALIZATION_FAILED;
    VkComputePipelineCreateInfo pi = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main"}, .layout = p->pl};
    if (!r) r = vk.vkCreateComputePipelines(V.dev, VK_NULL_HANDLE, 1, &pi, NULL, &p->pipe);
    if (sm) vk.vkDestroyShaderModule(V.dev, sm, NULL);
    if (r) { VRED("mpvfg: pipeline of shader %u: %d", id, r); c->bad = 1; }
}
static VkDescriptorSet set_new(lsfg_chain *c, const lpass *p) {
    if (c->bad) return VK_NULL_HANDLE;
    VkDescriptorSet s = VK_NULL_HANDLE;
    VkDescriptorSetAllocateInfo ai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = c->pool, .descriptorSetCount = 1, .pSetLayouts = &p->dsl};
    VkResult r = vk.vkAllocateDescriptorSets(V.dev, &ai, &s);
    if (r) { VRED("mpvfg: descriptor set: %d", r); c->bad = 1; }
    return s;
}

typedef struct { lsfg_chain *c; VkDescriptorSet set; uint32_t n; VkWriteDescriptorSet w[32]; VkDescriptorImageInfo ii[32]; VkDescriptorBufferInfo bi[32]; } lwriter;
static void w_begin(lwriter *w, lsfg_chain *c, VkDescriptorSet s) { w->c = c; w->set = s; w->n = 0; }
static void w_image(lwriter *w, VkDescriptorType t, VkSampler s, VkImageView v) {
    if (w->n >= 32) return;
    w->ii[w->n] = (VkDescriptorImageInfo){s, v, v ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_UNDEFINED};
    w->w[w->n] = (VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = w->set, .dstBinding = w->n, .descriptorCount = 1, .descriptorType = t, .pImageInfo = &w->ii[w->n]};
    w->n++;
}
static void w_samp(lwriter *w, VkSampler s) { w_image(w, VK_DESCRIPTOR_TYPE_SAMPLER, s, VK_NULL_HANDLE); }
// ใช้ dummy_motion แทนเมื่อ im == NULL เพื่อหลีกเลี่ยง Null Descriptor บนชิป Mali
static void w_tex(lwriter *w, const limg *im) {
    const limg *use = im ? im : w->c->dummy_motion;
    w_image(w, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_NULL_HANDLE, use ? use->view : VK_NULL_HANDLE);
}
static void w_texs(lwriter *w, limg *const *ims, int n) { for (int i = 0; i < n; i++) w_tex(w, ims[i]); }
static void w_store(lwriter *w, const limg *im) { w_image(w, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_NULL_HANDLE, im ? im->view : VK_NULL_HANDLE); }
static void w_stores(lwriter *w, limg *const *ims, int n) { for (int i = 0; i < n; i++) w_store(w, ims[i]); }
static void w_view(lwriter *w, VkImageView v) { w_image(w, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_NULL_HANDLE, v); }
static void w_ubo(lwriter *w, VkDeviceSize off) {
    if (w->n >= 32) return;
    w->bi[w->n] = (VkDescriptorBufferInfo){w->c->ubuf, off, sizeof(lconst)};
    w->w[w->n] = (VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = w->set, .dstBinding = w->n, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &w->bi[w->n]};
    w->n++;
}
static void w_end(lwriter *w) { if (!w->c->bad && w->n) vk.vkUpdateDescriptorSets(V.dev, w->n, w->w, 0, NULL); }

static void barrier(VkCommandBuffer cb, VkPipelineStageFlags src, VkAccessFlags sa, VkPipelineStageFlags dst, VkAccessFlags da) {
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = sa, .dstAccessMask = da};
    vk.vkCmdPipelineBarrier(cb, src, dst, 0, 1, &mb, 0, NULL, 0, NULL);
}
static void cbar(VkCommandBuffer cb) {
    barrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
}
static void run(VkCommandBuffer cb, const lpass *p, VkDescriptorSet s, uint32_t gx, uint32_t gy) {
    vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p->pipe);
    vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p->pl, 0, 1, &s, 0, NULL);
    vk.vkCmdDispatch(cb, gx, gy, 1);
}

#define S_UBO VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
#define S_SMP VK_DESCRIPTOR_TYPE_SAMPLER
#define S_TEX VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
#define S_STO VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
#define PASS(p, id, ...) do { const lbind b_[] = {__VA_ARGS__}; pass_new(c, p, mods, (id) + F, b_, (int)(sizeof b_ / sizeof b_[0])); } while (0)

static VkExtent2D halve(VkExtent2D e) { return (VkExtent2D){(e.width + 1) >> 1, (e.height + 1) >> 1}; }

// ---------- The chain ----------
lsfg_chain *lsfg_chain_new(const lsfg_modules *mods, VkExtent2D ext, float flow_scale, VkImage outs[LSFG_MAX_GENERATIONS], VkImageView out_views[LSFG_MAX_GENERATIONS]) {
    if (!lk_load()) return NULL;
    lsfg_chain *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    int use_q    = (lsfg_cfg_quality && mods->has_quality) ? 1 : 0;
    int use_fp16 = (lsfg_cfg_fp16 || !mods->has_fp32) ? 1 : 0;
    uint32_t Q   = use_q ? 0u : 23u;
    uint32_t F   = use_fp16 ? 0u : LSFG_FP32_ID_BIAS;
    int W = use_q ? 4 : 2, W2 = use_q ? 2 : 1, GT1 = use_q ? 4 : 3;
    VkFormat feat_fmt  = use_q ? LSFG_QUAL_FEAT_FMT : LSFG_FORMAT;
    VkFormat bflow_fmt = use_q ? LSFG_QUAL_FLOW_FMT : LSFG_FLOW_FORMAT;
    c->built_quality  = use_q;
    c->built_fp16     = use_fp16;
    c->built_flow_pct = (int)(flow_scale * 100.0f + 0.5f);
    c->built_uithresh = lsfg_cfg_uithresh;
    c->ui_thresh_f    = (float)lsfg_cfg_uithresh / 100.0f;
    lwriter w;
    VkDescriptorPoolSize ps[4] = {{S_UBO, DESCRIPTORS_PER_TYPE}, {S_SMP, DESCRIPTORS_PER_TYPE}, {S_TEX, DESCRIPTORS_PER_TYPE}, {S_STO, DESCRIPTORS_PER_TYPE}};
    VkDescriptorPoolCreateInfo pi = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = FIXED_SETS + SETS_PER_SLOT * LSFG_GENERATION_SLOTS, .poolSizeCount = 4, .pPoolSizes = ps};
    if (vk.vkCreateDescriptorPool(V.dev, &pi, NULL, &c->pool)) { VRED("mpvfg: descriptor pool"); c->bad = 1; }
    c->samp = sampler_new(c, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, VK_COMPARE_OP_NEVER, 0);
    c->samp_border = sampler_new(c, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, VK_COMPARE_OP_NEVER, 1);
    c->samp_edge = sampler_new(c, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_COMPARE_OP_ALWAYS, 0);
    VkDeviceSize al = V.ub_align ? V.ub_align : 256; c->ustride = (sizeof(lconst) + al - 1) / al * al;
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = c->ustride * MAX_UBO, .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT};
    VkResult r = vk.vkCreateBuffer(V.dev, &bi, NULL, &c->ubuf);
    VkMemoryRequirements mr = {0}; if (!r) vk.vkGetBufferMemoryRequirements(V.dev, c->ubuf, &mr);
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
        .memoryTypeIndex = vka_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0)};
    if (!r && ai.memoryTypeIndex == UINT32_MAX) r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (!r) r = vk.vkAllocateMemory(V.dev, &ai, NULL, &c->umem);
    if (!r) r = vk.vkBindBufferMemory(V.dev, c->ubuf, c->umem, 0);
    void *map = NULL; if (!r) r = vk.vkMapMemory(V.dev, c->umem, 0, VK_WHOLE_SIZE, 0, &map);
    if (r) { VRED("mpvfg: uniform buffer: %d", r); c->bad = 1; } else c->umap = map;

    // Inputs & Dummy Image (1x1 RGBA16F)
    for (int i = 0; i < 2; i++) c->frames[i] = img_new(c, ext, LSFG_FORMAT);
    c->dummy_motion = img_new(c, (VkExtent2D){1, 1}, LSFG_MOTION_FORMAT);

    // Mipmaps (LsfgMipmaps)
    PASS(&c->mip_pass, LSFG_SH_MIPMAPS, {1, S_UBO}, {1, S_SMP}, {1, S_TEX}, {MIPS, S_STO});
    c->flow_ext = (VkExtent2D){(uint32_t)(ext.width * flow_scale), (uint32_t)(ext.height * flow_scale)};
    if (!c->flow_ext.width) c->flow_ext.width = 1;
    if (!c->flow_ext.height) c->flow_ext.height = 1;
    for (int i = 0; i < MIPS; i++) c->mip[i] = img_new(c, (VkExtent2D){c->flow_ext.width >> i, c->flow_ext.height >> i}, LSFG_FLOW_FORMAT);
    for (int i = 0; i < 2; i++) {
        c->mip_sets[i] = set_new(c, &c->mip_pass);
        w_begin(&w, c, c->mip_sets[i]); w_ubo(&w, ubo_get(c, flow_scale, 0, 0, 0)); w_samp(&w, c->samp); w_tex(&w, c->frames[i]); w_stores(&w, c->mip, MIPS); w_end(&w);
    }

    // Alpha (Quality: 267..270 [W=4, W2=2] | Performance: 290..293 [W=2, W2=1])
    PASS(&c->alpha_pass[0], 267u + Q, {1, S_SMP}, {1, S_TEX}, {W2, S_STO});
    PASS(&c->alpha_pass[1], 268u + Q, {1, S_SMP}, {W2, S_TEX}, {W2, S_STO});
    PASS(&c->alpha_pass[2], 269u + Q, {1, S_SMP}, {W2, S_TEX}, {W, S_STO});
    PASS(&c->alpha_pass[3], 270u + Q, {1, S_SMP}, {W, S_TEX}, {W, S_STO});
    for (int l = 0; l < MIPS && !c->bad; l++) {
        __typeof__(c->alpha[0]) *a = &c->alpha[l];
        a->input = c->mip[l];
        VkExtent2D half = halve(a->input->ext), quarter = halve(half);
        for (int i = 0; i < W2; i++) { a->t1[i] = img_new(c, half, feat_fmt); a->t2[i] = img_new(c, half, feat_fmt); }
        for (int i = 0; i < W; i++) { a->t3[i] = img_new(c, quarter, feat_fmt); for (int j = 0; j < HIST; j++) a->out[j][i] = img_new(c, quarter, feat_fmt); }
        for (int s = 0; s < ALPHA_STAGES - 1; s++) a->sets[s] = set_new(c, &c->alpha_pass[s]);
        for (int h = 0; h < HIST; h++) a->last[h] = set_new(c, &c->alpha_pass[3]);
        if (c->bad) break;
        w_begin(&w, c, a->sets[0]); w_samp(&w, c->samp); w_tex(&w, a->input); w_stores(&w, a->t1, W2); w_end(&w);
        w_begin(&w, c, a->sets[1]); w_samp(&w, c->samp); w_texs(&w, a->t1, W2); w_stores(&w, a->t2, W2); w_end(&w);
        w_begin(&w, c, a->sets[2]); w_samp(&w, c->samp); w_texs(&w, a->t2, W2); w_stores(&w, a->t3, W); w_end(&w);
        for (int h = 0; h < HIST; h++) { w_begin(&w, c, a->last[h]); w_samp(&w, c->samp); w_texs(&w, a->t3, W); w_stores(&w, a->out[h], W); w_end(&w); }
    }

    // Beta (Quality: 275..279 | Performance: 298..302)
    PASS(&c->beta_pass[0], 275u + Q, {1, S_SMP}, {3 * W, S_TEX}, {2, S_STO});
    for (int i = 1; i < BETA_STAGES - 1; i++) PASS(&c->beta_pass[i], 275u + Q + (uint32_t)i, {1, S_SMP}, {2, S_TEX}, {2, S_STO});
    PASS(&c->beta_pass[4], 279u + Q, {1, S_UBO}, {1, S_SMP}, {2, S_TEX}, {6, S_STO});
    if (!c->bad) {
        limg *(*in)[4] = c->alpha[0].out;
        VkExtent2D e = in[0][0]->ext;
        for (int i = 0; i < 2; i++) { c->beta_t1[i] = img_new(c, e, feat_fmt); c->beta_t2[i] = img_new(c, e, feat_fmt); }
        for (int i = 0; i < BETA_OUTPUTS; i++) c->beta_out[i] = img_new(c, (VkExtent2D){e.width >> i, e.height >> i}, bflow_fmt);
        for (int h = 0; h < HIST; h++) c->beta_first[h] = set_new(c, &c->beta_pass[0]);
        for (int s = 0; s < BETA_STAGES - 1; s++) c->beta_sets[s] = set_new(c, &c->beta_pass[s + 1]);
        for (int h = 0; h < HIST && !c->bad; h++) {
            w_begin(&w, c, c->beta_first[h]); w_samp(&w, c->samp_border);
            w_texs(&w, in[(h + 1) % HIST], W); w_texs(&w, in[(h + 2) % HIST], W); w_texs(&w, in[h % HIST], W); w_stores(&w, c->beta_t1, 2); w_end(&w);
        }
        if (!c->bad) {
            w_begin(&w, c, c->beta_sets[0]); w_samp(&w, c->samp); w_texs(&w, c->beta_t1, 2); w_stores(&w, c->beta_t2, 2); w_end(&w);
            w_begin(&w, c, c->beta_sets[1]); w_samp(&w, c->samp); w_texs(&w, c->beta_t2, 2); w_stores(&w, c->beta_t1, 2); w_end(&w);
            w_begin(&w, c, c->beta_sets[2]); w_samp(&w, c->samp); w_texs(&w, c->beta_t1, 2); w_stores(&w, c->beta_t2, 2); w_end(&w);
            w_begin(&w, c, c->beta_sets[3]); w_ubo(&w, ubo_get(c, flow_scale, 0.5f, 0, 0)); w_samp(&w, c->samp); w_texs(&w, c->beta_t2, 2); w_stores(&w, c->beta_out, BETA_OUTPUTS); w_end(&w);
        }
    }

    // Gamma & Delta (Quality: 257..266, 271..274 | Performance: 280..289, 294..297)
    PASS(&c->gamma_pass[0], 257u + Q, {1, S_UBO}, {2, S_SMP}, {2 * W + 1, S_TEX}, {3, S_STO});
    PASS(&c->gamma_pass[1], 259u + Q, {1, S_SMP}, {3, S_TEX}, {W, S_STO});
    PASS(&c->gamma_pass[2], 260u + Q, {1, S_SMP}, {W, S_TEX}, {W, S_STO});
    PASS(&c->gamma_pass[3], 261u + Q, {1, S_SMP}, {W, S_TEX}, {W, S_STO});
    PASS(&c->gamma_pass[4], 262u + Q, {1, S_UBO}, {2, S_SMP}, {W + 2, S_TEX}, {1, S_STO});
    PASS(&c->delta_pass[0], 257u + Q, {1, S_UBO}, {2, S_SMP}, {2 * W + 1, S_TEX}, {3, S_STO});
    PASS(&c->delta_pass[1], 263u + Q, {1, S_SMP}, {3, S_TEX}, {W, S_STO});
    PASS(&c->delta_pass[2], 264u + Q, {1, S_SMP}, {W, S_TEX}, {W, S_STO});
    PASS(&c->delta_pass[3], 265u + Q, {1, S_SMP}, {W, S_TEX}, {W, S_STO});
    PASS(&c->delta_pass[4], 266u + Q, {1, S_UBO}, {2, S_SMP}, {W + 2, S_TEX}, {1, S_STO});
    PASS(&c->delta_pass[5], 258u + Q, {1, S_UBO}, {2, S_SMP}, {2 * W + 2, S_TEX}, {W2, S_STO});
    for (int i = 6; i < DELTA_STAGES - 1; i++) PASS(&c->delta_pass[i], 271u + Q + (uint32_t)(i - 6), {1, S_SMP}, {W2, S_TEX}, {W2, S_STO});
    PASS(&c->delta_pass[9], 274u + Q, {1, S_UBO}, {2, S_SMP}, {W2 + 1, S_TEX}, {1, S_STO});
    for (int i = 0; i < MIPS && !c->bad; i++) {
        int level = MIPS - 1 - i;
        limg *(*in)[4] = c->alpha[level].out;
        limg *flow = c->beta_out[level < BETA_OUTPUTS - 1 ? level : BETA_OUTPUTS - 1];
        limg *prev = i == 0 ? NULL : c->gamma[i - 1].out;
        __typeof__(c->gamma[0]) *g = &c->gamma[i];
        VkExtent2D e = in[0][0]->ext;
        for (int k = 0; k < GT1; k++) g->t1[k] = img_new(c, e, feat_fmt);
        for (int k = 0; k < W; k++) g->t2[k] = img_new(c, e, feat_fmt);
        g->out = img_new(c, e, LSFG_MOTION_FORMAT);
        for (int s = 0; s < LSFG_GENERATION_SLOTS && !c->bad; s++) {
            VkDeviceSize ub = ubo_get(c, flow_scale, slot_timestamp((size_t)s), prev == NULL, 0);
            for (int h = 0; h < HIST; h++) g->g[s].first[h] = set_new(c, &c->gamma_pass[0]);
            for (int k = 0; k < GAMMA_STAGES - 1; k++) g->g[s].sets[k] = set_new(c, &c->gamma_pass[k + 1]);
            if (c->bad) break;
            for (int h = 0; h < HIST; h++) {
                w_begin(&w, c, g->g[s].first[h]); w_ubo(&w, ub); w_samp(&w, c->samp_border); w_samp(&w, c->samp_edge);
                w_texs(&w, in[(h + 2) % HIST], W); w_texs(&w, in[h % HIST], W); w_tex(&w, prev); w_stores(&w, g->t1, 3); w_end(&w);
            }
            w_begin(&w, c, g->g[s].sets[0]); w_samp(&w, c->samp); w_texs(&w, g->t1, 3); w_stores(&w, g->t2, W); w_end(&w);
            w_begin(&w, c, g->g[s].sets[1]); w_samp(&w, c->samp); w_texs(&w, g->t2, W); w_stores(&w, g->t1, W); w_end(&w);
            w_begin(&w, c, g->g[s].sets[2]); w_samp(&w, c->samp); w_texs(&w, g->t1, W); w_stores(&w, g->t2, W); w_end(&w);
            w_begin(&w, c, g->g[s].sets[3]); w_ubo(&w, ub); w_samp(&w, c->samp); w_samp(&w, c->samp_edge); w_texs(&w, g->t2, W); w_tex(&w, prev); w_tex(&w, flow); w_store(&w, g->out); w_end(&w);
        }
        if (i < FIRST_DELTA_LEVEL || c->bad) continue;
        int di = i - FIRST_DELTA_LEVEL;
        __typeof__(c->delta[0]) *d = &c->delta[di];
        limg *pg = i == FIRST_DELTA_LEVEL ? NULL : c->gamma[i - 1].out;
        limg *p1 = i == FIRST_DELTA_LEVEL ? NULL : c->delta[di - 1].out1, *p2 = i == FIRST_DELTA_LEVEL ? NULL : c->delta[di - 1].out2;
        limg *dflow = c->beta_out[level];
        for (int k = 0; k < GT1; k++) d->t1[k] = img_new(c, e, feat_fmt);
        for (int k = 0; k < W; k++) d->t2[k] = img_new(c, e, feat_fmt);
        d->out1 = img_new(c, e, LSFG_MOTION_FORMAT); d->out2 = img_new(c, e, LSFG_MOTION_FORMAT);
        for (int s = 0; s < LSFG_GENERATION_SLOTS && !c->bad; s++) {
            VkDeviceSize ub = ubo_get(c, flow_scale, slot_timestamp((size_t)s), 0, pg == NULL);
            for (int h = 0; h < HIST; h++) { d->g[s].first[h] = set_new(c, &c->delta_pass[0]); d->g[s].sixth[h] = set_new(c, &c->delta_pass[5]); }
            for (int k = 0; k < 4; k++) d->g[s].sets[k] = set_new(c, &c->delta_pass[k + 1]);
            for (int k = 4; k < DELTA_STAGES - 2; k++) d->g[s].sets[k] = set_new(c, &c->delta_pass[k + 2]);
            if (c->bad) break;
            for (int h = 0; h < HIST; h++) {
                w_begin(&w, c, d->g[s].first[h]); w_ubo(&w, ub); w_samp(&w, c->samp_border); w_samp(&w, c->samp_edge);
                w_texs(&w, in[(h + 2) % HIST], W); w_texs(&w, in[h % HIST], W); w_tex(&w, pg); w_stores(&w, d->t1, 3); w_end(&w);
                w_begin(&w, c, d->g[s].sixth[h]); w_ubo(&w, ub); w_samp(&w, c->samp_border); w_samp(&w, c->samp_edge);
                w_texs(&w, in[(h + 2) % HIST], W); w_texs(&w, in[h % HIST], W); w_tex(&w, pg); w_tex(&w, p1); w_stores(&w, d->t2, W2); w_end(&w);
            }
            w_begin(&w, c, d->g[s].sets[0]); w_samp(&w, c->samp); w_texs(&w, d->t1, 3); w_stores(&w, d->t2, W); w_end(&w);
            w_begin(&w, c, d->g[s].sets[1]); w_samp(&w, c->samp); w_texs(&w, d->t2, W); w_stores(&w, d->t1, W); w_end(&w);
            w_begin(&w, c, d->g[s].sets[2]); w_samp(&w, c->samp); w_texs(&w, d->t1, W); w_stores(&w, d->t2, W); w_end(&w);
            w_begin(&w, c, d->g[s].sets[3]); w_ubo(&w, ub); w_samp(&w, c->samp); w_samp(&w, c->samp_edge); w_texs(&w, d->t2, W); w_tex(&w, pg); w_tex(&w, dflow); w_store(&w, d->out1); w_end(&w);
            w_begin(&w, c, d->g[s].sets[4]); w_samp(&w, c->samp); w_texs(&w, d->t2, W2); w_stores(&w, d->t1, W2); w_end(&w);
            w_begin(&w, c, d->g[s].sets[5]); w_samp(&w, c->samp); w_texs(&w, d->t1, W2); w_stores(&w, d->t2, W2); w_end(&w);
            w_begin(&w, c, d->g[s].sets[6]); w_samp(&w, c->samp); w_texs(&w, d->t2, W2); w_stores(&w, d->t1, W2); w_end(&w);
            w_begin(&w, c, d->g[s].sets[7]); w_ubo(&w, ub); w_samp(&w, c->samp); w_samp(&w, c->samp_edge); w_texs(&w, d->t1, W2); w_tex(&w, p2); w_store(&w, d->out2); w_end(&w);
        }
    }

    // Generate (LsfgGenerate)
    PASS(&c->gen_pass, LSFG_SH_GENERATE, {1, S_UBO}, {2, S_SMP}, {5, S_TEX}, {1, S_STO});
    c->out_ext = ext;
    for (int s = 0; s < LSFG_GENERATION_SLOTS && !c->bad; s++) {
        VkDeviceSize ub = ubo_get(c, flow_scale, slot_timestamp((size_t)s), 0, 0);
        for (int t = 0; t < LSFG_MAX_GENERATIONS; t++) for (int k = 0; k < 2 && !c->bad; k++) {
            c->gen_sets[s][t][k] = set_new(c, &c->gen_pass);
            if (c->bad) break;
            w_begin(&w, c, c->gen_sets[s][t][k]); w_ubo(&w, ub); w_samp(&w, c->samp); w_samp(&w, c->samp_edge);
            w_tex(&w, c->frames[1 - k]); w_tex(&w, c->frames[k]); w_tex(&w, c->gamma[MIPS - 1].out); w_tex(&w, c->delta[DELTA_N - 1].out1); w_tex(&w, c->delta[DELTA_N - 1].out2);
            w_view(&w, out_views[t]); w_end(&w);
        }
    }

    // Every image in GENERAL layout, once (the outputs too)
    if (!c->bad) {
        VkCommandPoolCreateInfo cpi = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = V.qf};
        VkCommandBuffer cb = VK_NULL_HANDLE;
        VkCommandBufferAllocateInfo cai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
        r = vk.vkCreateCommandPool(V.dev, &cpi, NULL, &c->cpool);
        cai.commandPool = c->cpool;
        if (!r) r = vk.vkAllocateCommandBuffers(V.dev, &cai, &cb);
        VkCommandBufferBeginInfo cbi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        if (!r) r = vk.vkBeginCommandBuffer(cb, &cbi);
        if (!r) {
            for (int i = 0; i < c->nimg; i++) {
                vka_img_barrier(cb, c->imgs[i].img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
                VkClearColorValue zc = {0};
                VkImageSubresourceRange zr = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                vk.vkCmdClearColorImage(cb, c->imgs[i].img, VK_IMAGE_LAYOUT_GENERAL, &zc, 1, &zr);
            }
            if (c->dummy_motion) {
                VkClearColorValue zero = {0};
                VkImageSubresourceRange rg = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                vk.vkCmdClearColorImage(cb, c->dummy_motion->img, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &rg);
            }
            for (int t = 0; t < LSFG_MAX_GENERATIONS; t++) vka_img_barrier(cb, outs[t], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
            r = vk.vkEndCommandBuffer(cb);
        }
        VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
        if (!r) { pthread_mutex_lock(&V.qmu); r = vk.vkQueueSubmit(V.q, 1, &si, VK_NULL_HANDLE); pthread_mutex_unlock(&V.qmu); if (!r && !vka_queue_idle()) r = VK_TIMEOUT; }
        if (r) { VRED("mpvfg: layout setup: %d", r); c->bad = 1; }
    }
    if (c->bad) { lsfg_chain_free(c); return NULL; }
    VLOG("mpvfg [%s %s]: chain %ux%u, flow %ux%u (scale %.2f, ui_thresh %.2f): %d images, %d constant blocks", use_q ? "QUALITY v3.1" : "PERF v3.1P", use_fp16 ? "FP16" : "FP32", ext.width, ext.height, c->flow_ext.width, c->flow_ext.height, flow_scale, c->ui_thresh_f, c->nimg, c->nubo);
    return c;
}

static void pass_free(lpass *p) {
    if (p->pipe) lk.vkDestroyPipeline(V.dev, p->pipe, NULL);
    if (p->pl) lk.vkDestroyPipelineLayout(V.dev, p->pl, NULL);
    if (p->dsl) lk.vkDestroyDescriptorSetLayout(V.dev, p->dsl, NULL);
}
void lsfg_chain_free(lsfg_chain *c) {
    if (!c) return;
    for (int i = 0; i < c->nimg; i++) {
        if (c->imgs[i].view) vk.vkDestroyImageView(V.dev, c->imgs[i].view, NULL);
        if (c->imgs[i].img) vk.vkDestroyImage(V.dev, c->imgs[i].img, NULL);
        if (c->imgs[i].mem) vk.vkFreeMemory(V.dev, c->imgs[i].mem, NULL);
    }
    pass_free(&c->mip_pass); pass_free(&c->gen_pass);
    for (int i = 0; i < ALPHA_STAGES; i++) pass_free(&c->alpha_pass[i]);
    for (int i = 0; i < BETA_STAGES; i++) pass_free(&c->beta_pass[i]);
    for (int i = 0; i < GAMMA_STAGES; i++) pass_free(&c->gamma_pass[i]);
    for (int i = 0; i < DELTA_STAGES; i++) pass_free(&c->delta_pass[i]);
    if (c->pool) lk.vkDestroyDescriptorPool(V.dev, c->pool, NULL);
    if (c->cpool) lk.vkDestroyCommandPool(V.dev, c->cpool, NULL);
    if (c->samp) vk.vkDestroySampler(V.dev, c->samp, NULL);
    if (c->samp_border) vk.vkDestroySampler(V.dev, c->samp_border, NULL);
    if (c->samp_edge) vk.vkDestroySampler(V.dev, c->samp_edge, NULL);
    if (c->ubuf) vk.vkDestroyBuffer(V.dev, c->ubuf, NULL);
    if (c->umem) vk.vkFreeMemory(V.dev, c->umem, NULL);
    free(c);
}

VkImage lsfg_chain_input(lsfg_chain *c, uint64_t count) { return c->frames[count % 2]->img; }
int lsfg_chain_debug_images(lsfg_chain *c, lsfg_dbg_img *out, int max) {
    const limg *l[7] = {c->frames[0], c->frames[1], c->mip[0], c->gamma[0].out, c->gamma[MIPS - 1].out, c->delta[DELTA_N - 1].out1, c->delta[DELTA_N - 1].out2};
    static const char *nm[7] = {"in0", "in1", "flow_mip0", "gamma_coarse", "gamma_fine", "delta_out1", "delta_out2"};
    int n = 0;
    for (int i = 0; i < 7 && n < max; i++) if (l[i]) out[n++] = (lsfg_dbg_img){l[i]->img, l[i]->ext, l[i]->fmt, nm[i]};
    return n;
}

void lsfg_chain_shared(lsfg_chain *c, VkCommandBuffer cb, uint64_t count) {
    barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    run(cb, &c->mip_pass, c->mip_sets[count % 2], groups(c->flow_ext.width, 6), groups(c->flow_ext.height, 6));
    for (int s = 0; s < ALPHA_STAGES; s++) {
        cbar(cb);
        vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->alpha_pass[s].pipe);
        for (int l = 0; l < MIPS; l++) {
            VkExtent2D e = s < 2 ? c->alpha[l].t1[0]->ext : c->alpha[l].t3[0]->ext;
            VkDescriptorSet set = s < ALPHA_STAGES - 1 ? c->alpha[l].sets[s] : c->alpha[l].last[count % HIST];
            vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->alpha_pass[s].pl, 0, 1, &set, 0, NULL);
            vk.vkCmdDispatch(cb, groups(e.width, 3), groups(e.height, 3), 1);
        }
    }
    VkExtent2D e = c->beta_t1[0]->ext; uint32_t gx = groups(e.width, 3), gy = groups(e.height, 3);
    cbar(cb); run(cb, &c->beta_pass[0], c->beta_first[count % HIST], gx, gy);
    for (int s = 1; s < BETA_STAGES - 1; s++) { cbar(cb); run(cb, &c->beta_pass[s], c->beta_sets[s - 1], gx, gy); }
    cbar(cb); run(cb, &c->beta_pass[4], c->beta_sets[3], groups(e.width, 5), groups(e.height, 5));
}

void lsfg_chain_generate(lsfg_chain *c, VkCommandBuffer cb, uint64_t count, size_t ngen, size_t gen) {
    size_t slot = gen_slot(ngen, gen); int h = (int)(count % HIST);
    for (int i = 0; i < MIPS; i++) {
        __typeof__(c->gamma[0]) *g = &c->gamma[i];
        VkExtent2D e = g->t1[0]->ext; uint32_t gx = groups(e.width, 3), gy = groups(e.height, 3);
        int has_d = (i >= FIRST_DELTA_LEVEL);
        __typeof__(c->delta[0]) *d = has_d ? &c->delta[i - FIRST_DELTA_LEVEL] : NULL;
        int steps = has_d ? DELTA_STAGES : GAMMA_STAGES;
        for (int st = 0; st < steps; st++) {
            cbar(cb);
            if (st < GAMMA_STAGES) {
                VkDescriptorSet gs = (st == 0) ? g->g[slot].first[h] : g->g[slot].sets[st - 1];
                run(cb, &c->gamma_pass[st], gs, gx, gy);
            }
            if (has_d) {
                VkDescriptorSet ds = (st == 0) ? d->g[slot].first[h]
                                   : (st == 5) ? d->g[slot].sixth[h]
                                   : (st < 5)  ? d->g[slot].sets[st - 1]
                                               : d->g[slot].sets[st - 2];
                run(cb, &c->delta_pass[st], ds, gx, gy);
            }
        }
    }
    cbar(cb);
    run(cb, &c->gen_pass, c->gen_sets[slot][gen][count % 2], groups(c->out_ext.width, 4), groups(c->out_ext.height, 4));
}
#endif
