import os, re, shutil, struct, subprocess, sys, tempfile

REPO       = os.path.expanduser("~/mpvFG-repo")
LAYER_DIR  = os.path.join(REPO, "engine/lsfg-layer")
SVP_DIR    = os.path.join(LAYER_DIR, "svp")
BUILD_DIR  = os.path.join(LAYER_DIR, "build")
APK_WORK_W = os.path.expanduser("~/apk_ui_work")
SIGNER_JAR = "/sdcard/lsfg-mpvrx/apk-work/signer.jar"
STABLE_BAK = "/sdcard/lsfg-mpvrx/svp-vulkan-stable-bak"
OUT_DIR    = "/sdcard/Download"
OUT_APK    = os.path.join(OUT_DIR, "mpvFG-final-aligned-debugSigned.apk")
RAW_APK    = os.path.expanduser("~/mpvFG-final.apk")

def run_cmd(cmd, cwd=None):
    res = subprocess.run(cmd, cwd=cwd, text=True, capture_output=True)
    if res.returncode != 0:
        sys.exit(f"[FAIL] {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")
    return res.stdout

# -------------------------------------------------------------------------
# 1. Patch svp_me_search.comp (wider adaptive radius on fast L2 blocks)
# -------------------------------------------------------------------------
me_search_p = os.path.join(SVP_DIR, "svp_me_search.comp")
ms_txt = open(me_search_p).read()
old_rad1 = "float rad1 = (pc.level_idx == 3) ? (pc.scale_px * 2.2) : 3.0;"
new_rad1 = "float rad1 = (pc.level_idx == 3) ? (pc.scale_px * 2.2) : ((best_sad > 0.04) ? 4.5 : 3.0);"
if old_rad1 in ms_txt:
    ms_txt = ms_txt.replace(old_rad1, new_rad1, 1)
    open(me_search_p, "w").write(ms_txt)
    print("[OK] Patched svp_me_search.comp (adaptive fast-foreground search radius)")
elif new_rad1 in ms_txt:
    print("[SKIP] svp_me_search.comp already patched")
else:
    print("[WARN] rad1 pattern not found in svp_me_search.comp (keeping existing)")

# -------------------------------------------------------------------------
# 2. Patch svp_me_fb.comp (better fg_cand capture + sharper shear mask)
# -------------------------------------------------------------------------
me_fb_p = os.path.join(SVP_DIR, "svp_me_fb.comp")
mfb_txt = open(me_fb_p).read()
mfb_txt = mfb_txt.replace("if (mf.z < 0.095 && df > fg_dev)", "if (mf.z < 0.18 && df > fg_dev)")
mfb_txt = mfb_txt.replace("if (mb.z < 0.095 && db > fg_dev)", "if (mb.z < 0.18 && db > fg_dev)")
mfb_txt = mfb_txt.replace("smoothstep(2.2, 8.5, max_shear)", "smoothstep(1.5, 6.5, max_shear)")
open(me_fb_p, "w").write(mfb_txt)
print("[OK] Patched svp_me_fb.comp (relaxed fast-detail fg_cand + sharper shear mask)")

# -------------------------------------------------------------------------
# 3. Upgrade svp_synth_p5.comp (Smart Sparse L0 Foreground Refinement)
# -------------------------------------------------------------------------
SYNTH_P5 = r"""#version 450
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler u_samp_lin;
layout(set = 0, binding = 1) uniform texture2D u_prev_color;
layout(set = 0, binding = 2) uniform texture2D u_curr_color;
layout(set = 0, binding = 3) uniform texture2D u_prev_le;
layout(set = 0, binding = 4) uniform texture2D u_curr_le;
layout(set = 0, binding = 5) uniform texture2D u_mv_fwd;
layout(set = 0, binding = 6) uniform texture2D u_mv_bwd;
layout(set = 0, binding = 7) uniform texture2D u_occ_map;

layout(std430, set = 0, binding = 8) readonly buffer SvpState {
    vec2  pan_uv;
    vec2  pan_px;
    float best_sad;
    float zero_sad;
    float scene_cut;
    float pan_conf;
    uint  bad_blocks;
    uint  total_blocks;
    vec2  pad_st;
} st;

layout(set = 0, binding = 9, rgba8) uniform writeonly image2D u_out_color;

layout(push_constant) uniform Push {
    int   width;
    int   height;
    float inv_w;
    float inv_h;
    float alpha;
    int   algo;
    float sad_thresh;
    float smooth_str;
} pc;

mediump vec3 med3(mediump vec3 a, mediump vec3 b, mediump vec3 c) {
    return max(min(a, b), min(max(a, b), c));
}

mediump vec3 sample_crisp_anime(texture2D tex, vec2 uv, vec2 inv_px, mediump float sharp_amt) {
    mediump vec3 c = textureLod(sampler2D(tex, u_samp_lin), uv, 0.0).rgb;
    if (sharp_amt < 0.02) return c;
    mediump vec3 n1 = textureLod(sampler2D(tex, u_samp_lin), uv + vec2(-inv_px.x, 0.0), 0.0).rgb;
    mediump vec3 n2 = textureLod(sampler2D(tex, u_samp_lin), uv + vec2( inv_px.x, 0.0), 0.0).rgb;
    mediump vec3 n3 = textureLod(sampler2D(tex, u_samp_lin), uv + vec2(0.0, -inv_px.y), 0.0).rgb;
    mediump vec3 n4 = textureLod(sampler2D(tex, u_samp_lin), uv + vec2(0.0,  inv_px.y), 0.0).rgb;
    mediump vec3 mn = min(c, min(min(n1, n2), min(n3, n4)));
    mediump vec3 mx = max(c, max(max(n1, n2), max(n3, n4)));
    mediump vec3 us = c + (c - 0.25 * (n1 + n2 + n3 + n4)) * sharp_amt;
    return clamp(us, mn, mx);
}

/* 5-Tap Full-Resolution L0 Micro-Patch Error: eliminates single-pixel noise on detailed foregrounds */
mediump float l0_patch_err(vec2 uv, vec2 cv, vec2 inv_l0, float alpha) {
    vec2 p0 = clamp(uv - alpha * cv * inv_l0, vec2(0.001), vec2(0.999));
    vec2 p1 = clamp(uv + (1.0 - alpha) * cv * inv_l0, vec2(0.001), vec2(0.999));
    vec2 dx = vec2(inv_l0.x * 1.5, 0.0);
    vec2 dy = vec2(0.0, inv_l0.y * 1.5);

    mediump vec2 a0 = textureLod(sampler2D(u_prev_le, u_samp_lin), p0, 0.0).rg;
    mediump vec2 b0 = textureLod(sampler2D(u_curr_le, u_samp_lin), p1, 0.0).rg;
    mediump float e = (abs(b0.r - a0.r) + 0.60 * abs(b0.g - a0.g)) * 2.0;

    mediump vec2 a1 = textureLod(sampler2D(u_prev_le, u_samp_lin), p0 - dx, 0.0).rg;
    mediump vec2 b1 = textureLod(sampler2D(u_curr_le, u_samp_lin), p1 - dx, 0.0).rg;
    e += abs(b1.r - a1.r) + 0.50 * abs(b1.g - a1.g);

    mediump vec2 a2 = textureLod(sampler2D(u_prev_le, u_samp_lin), p0 + dx, 0.0).rg;
    mediump vec2 b2 = textureLod(sampler2D(u_curr_le, u_samp_lin), p1 + dx, 0.0).rg;
    e += abs(b2.r - a2.r) + 0.50 * abs(b2.g - a2.g);

    mediump vec2 a3 = textureLod(sampler2D(u_prev_le, u_samp_lin), p0 - dy, 0.0).rg;
    mediump vec2 b3 = textureLod(sampler2D(u_curr_le, u_samp_lin), p1 - dy, 0.0).rg;
    e += abs(b3.r - a3.r) + 0.50 * abs(b3.g - a3.g);

    mediump vec2 a4 = textureLod(sampler2D(u_prev_le, u_samp_lin), p0 + dy, 0.0).rg;
    mediump vec2 b4 = textureLod(sampler2D(u_curr_le, u_samp_lin), p1 + dy, 0.0).rg;
    e += abs(b4.r - a4.r) + 0.50 * abs(b4.g - a4.g);

    return e * (1.0 / 6.0);
}

void main() {
    ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
    if (pos.x >= pc.width || pos.y >= pc.height) return;

    vec2 uv = (vec2(pos) + 0.5) * vec2(pc.inv_w, pc.inv_h);
    vec2 inv_l0 = vec2(pc.inv_w, pc.inv_h);

    float bad_ratio = float(st.bad_blocks) / max(float(st.total_blocks), 1.0);
    float cut_ratio_lim = mix(0.18, 0.55, clamp(pc.sad_thresh, 0.10, 1.0));
    if (st.scene_cut > 0.5 || bad_ratio > cut_ratio_lim) {
        mediump vec4 clean_c = (pc.alpha < 0.5)
            ? textureLod(sampler2D(u_prev_color, u_samp_lin), uv, 0.0)
            : textureLod(sampler2D(u_curr_color, u_samp_lin), uv, 0.0);
        imageStore(u_out_color, pos, vec4(clean_c.rgb, 1.0));
        return;
    }

    vec2 v_pan = st.pan_px;
    if (st.zero_sad < 0.0022 && length(v_pan) < 0.05) {
        mediump vec4 mf0 = textureLod(sampler2D(u_mv_fwd, u_samp_lin), uv, 0.0);
        mediump vec4 mb0 = textureLod(sampler2D(u_mv_bwd, u_samp_lin), uv, 0.0);
        if (length(mf0.xy) < 0.12 && length(mb0.xy) < 0.12 && mf0.z < 0.006 && mb0.z < 0.006) {
            mediump vec3 cs = textureLod(sampler2D(u_curr_color, u_samp_lin), uv, 0.0).rgb;
            imageStore(u_out_color, pos, vec4(cs, 1.0));
            return;
        }
    }

    mediump vec4 occ = textureLod(sampler2D(u_occ_map, u_samp_lin), uv, 0.0);
    vec2 v_fg_probe  = vec2(occ.xy);
    mediump float occ_bias = occ.z;
    mediump float shear_m  = occ.w;

    mediump vec4 mf = textureLod(sampler2D(u_mv_fwd, u_samp_lin), clamp(uv - pc.alpha * v_pan * inv_l0, vec2(0.001), vec2(0.999)), 0.0);
    mediump vec4 mb = textureLod(sampler2D(u_mv_bwd, u_samp_lin), clamp(uv + (1.0 - pc.alpha) * v_pan * inv_l0, vec2(0.001), vec2(0.999)), 0.0);

    mf = textureLod(sampler2D(u_mv_fwd, u_samp_lin), clamp(uv - pc.alpha * vec2(mf.xy) * inv_l0, vec2(0.001), vec2(0.999)), 0.0);
    mb = textureLod(sampler2D(u_mv_bwd, u_samp_lin), clamp(uv + (1.0 - pc.alpha) * vec2(mb.xy) * inv_l0, vec2(0.001), vec2(0.999)), 0.0);

    mediump float alpha_m = float(pc.alpha);
    mediump float wf = (mf.w + 0.15) * (1.0 - 0.45 * alpha_m) / (0.04 + mf.z);
    mediump float wb = (mb.w + 0.15) * (0.55 + 0.45 * alpha_m) / (0.04 + mb.z);
    vec2 win_v = (vec2(mf.xy) * float(wf) + vec2(mb.xy) * float(wb)) / max(float(wf + wb), 1e-4);

    /* Quick initial L0 mismatch check to trigger Smart Sparse Foreground Refinement */
    vec2 uv0 = clamp(uv - pc.alpha * win_v * inv_l0, vec2(0.0005), vec2(0.9995));
    vec2 uv1 = clamp(uv + (1.0 - pc.alpha) * win_v * inv_l0, vec2(0.0005), vec2(0.9995));
    mediump vec2 le0_w = textureLod(sampler2D(u_prev_le, u_samp_lin), uv0, 0.0).rg;
    mediump vec2 le1_w = textureLod(sampler2D(u_curr_le, u_samp_lin), uv1, 0.0).rg;
    mediump float err_w = abs(le1_w.r - le0_w.r) + 0.55 * abs(le1_w.g - le0_w.g);

    /* Smart Sparse L0 Refinement: runs ONLY on foreground boundaries or high-error detail (~10-18% px) */
    bool need_refine = (shear_m > 0.10) || (err_w > 0.042 && length(win_v - v_pan) > 0.5);
    if (need_refine) {
        vec2 blk_off = inv_l0 * 8.0;
        vec2 n_l = textureLod(sampler2D(u_mv_fwd, u_samp_lin), clamp(uv - vec2(blk_off.x, 0.0), vec2(0.002), vec2(0.998)), 0.0).xy;
        vec2 n_r = textureLod(sampler2D(u_mv_fwd, u_samp_lin), clamp(uv + vec2(blk_off.x, 0.0), vec2(0.002), vec2(0.998)), 0.0).xy;
        vec2 n_u = textureLod(sampler2D(u_mv_fwd, u_samp_lin), clamp(uv - vec2(0.0, blk_off.y), vec2(0.002), vec2(0.998)), 0.0).xy;
        vec2 n_d = textureLod(sampler2D(u_mv_fwd, u_samp_lin), clamp(uv + vec2(0.0, blk_off.y), vec2(0.002), vec2(0.998)), 0.0).xy;

        vec2 cands[7] = vec2[7](win_v, v_fg_probe, v_pan, n_l, n_r, n_u, n_d);
        mediump float best_sc = l0_patch_err(uv, win_v, inv_l0, pc.alpha) - 0.002;
        vec2 best_cv = win_v;

        for (int i = 1; i < 7; i++) {
            vec2 cv = cands[i];
            if (length(cv - best_cv) < 0.35) continue;
            mediump float sc = l0_patch_err(uv, cv, inv_l0, pc.alpha);
            if (sc < best_sc) {
                best_sc = sc;
                best_cv = cv;
            }
        }

        /* Micro L0/L1 Diamond Refinement ONLY if patch error is still noticeable */
        if (best_sc > 0.028) {
            const vec2 k_dia[4] = vec2[4](
                vec2(-1.0, 0.0), vec2(1.0, 0.0), vec2(0.0, -1.0), vec2(0.0, 1.0)
            );
            vec2 base_v = best_cv;
            for (int i = 0; i < 4; i++) {
                vec2 cv = base_v + k_dia[i] * 2.0;
                mediump float sc = l0_patch_err(uv, cv, inv_l0, pc.alpha);
                if (sc < best_sc) { best_sc = sc; best_cv = cv; }
            }
            if (best_sc > 0.022) {
                base_v = best_cv;
                for (int i = 0; i < 4; i++) {
                    vec2 cv = base_v + k_dia[i] * 0.75;
                    mediump float sc = l0_patch_err(uv, cv, inv_l0, pc.alpha);
                    if (sc < best_sc) { best_sc = sc; best_cv = cv; }
                }
            }
        }

        win_v = best_cv;
        uv0 = clamp(uv - pc.alpha * win_v * inv_l0, vec2(0.0005), vec2(0.9995));
        uv1 = clamp(uv + (1.0 - pc.alpha) * win_v * inv_l0, vec2(0.0005), vec2(0.9995));
        le0_w = textureLod(sampler2D(u_prev_le, u_samp_lin), uv0, 0.0).rg;
        le1_w = textureLod(sampler2D(u_curr_le, u_samp_lin), uv1, 0.0).rg;
        err_w = min(best_sc, abs(le1_w.r - le0_w.r) + 0.55 * abs(le1_w.g - le0_w.g));
        /* If L0 refinement locked cleanly onto the foreground edge, reduce halo suppression */
        if (err_w < 0.022) shear_m *= 0.35;
    }

    if (length(win_v) > 0.75) {
        mediump vec2 le0_z = textureLod(sampler2D(u_prev_le, u_samp_lin), uv, 0.0).rg;
        mediump vec2 le1_z = textureLod(sampler2D(u_curr_le, u_samp_lin), uv, 0.0).rg;
        mediump float err_z = abs(le1_z.r - le0_z.r) + 0.55 * abs(le1_z.g - le0_z.g);
        if (err_z < 0.018 && err_z < err_w * 0.45) {
            uv0 = uv;
            uv1 = uv;
            le0_w = le0_z;
            le1_w = le1_z;
            err_w = err_z;
            shear_m = 0.0;
            occ_bias = 0.0;
        }
    }

    mediump float sad_th = float(pc.sad_thresh);

    int eff_algo = (pc.algo == 2) ? ((st.pad_st.x > 0.5) ? 1 : 0) : pc.algo;
    if (eff_algo == 0) {
        bool use_curr;
        if (occ_bias > 0.22)       use_curr = true;
        else if (occ_bias < -0.22) use_curr = false;
        else if (abs(pc.alpha - 0.5) > 0.04) use_curr = (pc.alpha > 0.5);
        else use_curr = (mb.z < mf.z);

        mediump float max_e = max(le0_w.g, le1_w.g);
        mediump float crisp_boost = clamp(max_e * 0.85, 0.0, 0.55);

        mediump vec3 c0 = textureLod(sampler2D(u_prev_color, u_samp_lin), uv0, 0.0).rgb;
        mediump vec3 c1 = textureLod(sampler2D(u_curr_color, u_samp_lin), uv1, 0.0).rgb;
        mediump vec3 c_dom = use_curr
            ? sample_crisp_anime(u_curr_color, uv1, inv_l0, crisp_boost)
            : sample_crisp_anime(u_prev_color, uv0, inv_l0, crisp_boost);

        mediump float line_lock = clamp(smoothstep(0.06, 0.22, max_e) + shear_m * 0.75 + smoothstep(0.025, 0.075, err_w), 0.0, 1.0);
        mediump vec3 out_rgb = mix(mix(c0, c1, alpha_m), c_dom, line_lock);

        mediump float redraw_cut = smoothstep(max(0.12, sad_th * 0.42), max(0.22, sad_th * 0.72), err_w) * (1.0 - abs(occ_bias) * 0.6);
        if (redraw_cut > 0.01) {
            mediump vec3 c_orig = (pc.alpha < 0.5)
                ? textureLod(sampler2D(u_prev_color, u_samp_lin), uv, 0.0).rgb
                : textureLod(sampler2D(u_curr_color, u_samp_lin), uv, 0.0).rgb;
            out_rgb = mix(out_rgb, c_orig, redraw_cut);
        }

        imageStore(u_out_color, pos, vec4(out_rgb, 1.0));
        return;
    }

    mediump vec3 c0 = textureLod(sampler2D(u_prev_color, u_samp_lin), uv0, 0.0).rgb;
    mediump vec3 c1 = textureLod(sampler2D(u_curr_color, u_samp_lin), uv1, 0.0).rgb;

    mediump float occ_shift = occ_bias * (1.0 - abs(2.0 * alpha_m - 1.0)) * 0.58;
    mediump float w_curr    = clamp(alpha_m + occ_shift, 0.0, 1.0);
    mediump float dom_t     = (w_curr < 0.5) ? 0.0 : 1.0;
    mediump float mismatch  = smoothstep(0.055, max(0.16, sad_th * 0.58), err_w);
    w_curr                  = mix(w_curr, dom_t, mismatch * 0.78);

    mediump vec3 out_rgb = mix(c0, c1, w_curr);

    if (shear_m > 0.16) {
        vec2 uv_bg = (occ_bias >= 0.0)
            ? clamp(uv + (1.0 - pc.alpha) * v_pan * inv_l0, vec2(0.0005), vec2(0.9995))
            : clamp(uv - pc.alpha * v_pan * inv_l0, vec2(0.0005), vec2(0.9995));
        mediump vec3 c_bg = (occ_bias >= 0.0)
            ? textureLod(sampler2D(u_curr_color, u_samp_lin), uv_bg, 0.0).rgb
            : textureLod(sampler2D(u_prev_color, u_samp_lin), uv_bg, 0.0).rgb;
        mediump vec3 c_anti_halo = med3(c0, c1, c_bg);
        mediump float halo_w = clamp(shear_m * (0.30 + 0.65 * smoothstep(0.03, 0.12, err_w)), 0.0, 0.78);
        out_rgb = mix(out_rgb, c_anti_halo, halo_w);
    }

    imageStore(u_out_color, pos, vec4(out_rgb, 1.0));
}
"""
open(os.path.join(SVP_DIR, "svp_synth_p5.comp"), "w").write(SYNTH_P5)
print("[OK] Upgraded svp_synth_p5.comp (Smart Sparse L0 Foreground Refinement)")

# -------------------------------------------------------------------------
# 4. Compile all 7 shaders with glslc -> svp_shaders_p5_spv.h
# -------------------------------------------------------------------------
SHADERS = [
    ("svp_luma_extract.comp", "k_svp_luma_spv"),
    ("svp_pyr_down.comp",     "k_svp_pyr_down_spv"),
    ("svp_global_pan.comp",   "k_svp_global_pan_spv"),
    ("svp_me_search.comp",    "k_svp_me_search_spv"),
    ("svp_me_smooth.comp",    "k_svp_me_smooth_spv"),
    ("svp_me_fb.comp",        "k_svp_me_fb_spv"),
    ("svp_synth_p5.comp",     "k_svp_synth_p5_spv"),
]

hdr_lines = [
    "#pragma once",
    "#include <stdint.h>",
    "/* Auto-generated SPIR-V shaders (Smart Sparse L0 Foreground Refinement) */",
    "",
]
with tempfile.TemporaryDirectory() as td:
    for fn, sym in SHADERS:
        src = os.path.join(SVP_DIR, fn)
        spv = os.path.join(td, fn + ".spv")
        run_cmd(["glslc", "-O", "--target-env=vulkan1.1", src, "-o", spv])
        data = open(spv, "rb").read()
        words = struct.unpack(f"<{len(data)//4}I", data)
        hdr_lines.append(f"static const uint32_t {sym}[{len(words)}] = {{")
        for i in range(0, len(words), 8):
            chunk = ", ".join(f"0x{w:08x}u" for w in words[i:i+8])
            hdr_lines.append(f"    {chunk},")
        hdr_lines.append("};\n")
        print(f"  [SPIR-V] {fn:24s} -> {len(data):5d} bytes")

open(os.path.join(SVP_DIR, "svp_shaders_p5_spv.h"), "w").write("\n".join(hdr_lines))
print("[OK] Regenerated svp_shaders_p5_spv.h")

# -------------------------------------------------------------------------
# 5. Build libVkLayer_lsfg.so (16 KB Page Size) & strip DT_RUNPATH
# -------------------------------------------------------------------------
os.makedirs(BUILD_DIR, exist_ok=True)
run_cmd(["cmake", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-S", LAYER_DIR, "-B", BUILD_DIR])
run_cmd(["ninja", "-C", BUILD_DIR])

so_path = os.path.join(BUILD_DIR, "libVkLayer_lsfg.so")
assert os.path.isfile(so_path), f"Missing built {so_path}"

def strip_runpath_elf64(path):
    buf = bytearray(open(path, "rb").read())
    assert buf[:4] == b"\x7fELF" and buf[4] == 2, "Not ELF64"
    e_phoff = struct.unpack_from("<Q", buf, 32)[0]
    e_phentsize, e_phnum = struct.unpack_from("<HH", buf, 54)
    removed = 0
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type = struct.unpack_from("<I", buf, off)[0]
        if p_type == 2:  # PT_DYNAMIC
            p_offset = struct.unpack_from("<Q", buf, off + 8)[0]
            p_filesz = struct.unpack_from("<Q", buf, off + 32)[0]
            entries = []
            for pos in range(p_offset, p_offset + p_filesz, 16):
                d_tag, d_val = struct.unpack_from("<QQ", buf, pos)
                if d_tag == 0:
                    break
                if d_tag in (15, 29):  # DT_RPATH, DT_RUNPATH
                    removed += 1
                    continue
                entries.append((d_tag, d_val))
            # Rewrite clean dynamic table
            total_slots = p_filesz // 16
            for idx in range(total_slots):
                pos = p_offset + idx * 16
                if idx < len(entries):
                    struct.pack_into("<QQ", buf, pos, entries[idx][0], entries[idx][1])
                else:
                    struct.pack_into("<QQ", buf, pos, 0, 0)
            break
    open(path, "wb").write(buf)
    return removed

rem = strip_runpath_elf64(so_path)
print(f"[OK] Built libVkLayer_lsfg.so ({os.path.getsize(so_path)} bytes, stripped {rem} RUNPATH/RPATH)")

# -------------------------------------------------------------------------
# 6. Inject into APK, rebuild & sign
# -------------------------------------------------------------------------
dst_so = os.path.join(APK_WORK_W, "lib/arm64-v8a/libVkLayer_lsfg.so")
shutil.copy2(so_path, dst_so)

if os.path.exists(RAW_APK): os.remove(RAW_APK)
run_cmd(["apktool", "b", APK_WORK_W, "-o", RAW_APK])

for p in [OUT_APK, OUT_APK + ".idsig"]:
    if os.path.exists(p): os.remove(p)
run_cmd(["java", "-jar", SIGNER_JAR, "-a", RAW_APK, "-o", OUT_DIR])

os.makedirs(STABLE_BAK, exist_ok=True)
shutil.copy2(OUT_APK, os.path.join(STABLE_BAK, "mpvFG-final-signed.apk"))
print(f"\n[SUCCESS] Upgraded Foreground L0 Shader APK ready -> {OUT_APK}")
