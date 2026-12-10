#pragma once
#include "../vka.h"
#include <stddef.h>
#include <stdint.h>

#define SVP_PYR_LEVELS 4u
#define SVP_MAX_GEN_CAP 8u

typedef struct svp_chain svp_chain;

svp_chain *svp_chain_new(VkExtent2D ext, float flow_scale,
                         const VkImage *out_imgs, const VkImageView *out_views, size_t max_gen);
void       svp_chain_free(svp_chain *c);
int        svp_chain_needs_rebuild(const svp_chain *c, int quality, int fp16, int flow);
void       svp_chain_set_params(svp_chain *c, int algo, int sad_cut, int smooth, int uithresh);
VkImage    svp_chain_input(svp_chain *c, uint64_t frame_idx);
void       svp_chain_shared(svp_chain *c, VkCommandBuffer cb, uint64_t frame_idx);
void       svp_chain_generate(svp_chain *c, VkCommandBuffer cb, uint64_t frame_idx, size_t total_gen, size_t gen_idx);
