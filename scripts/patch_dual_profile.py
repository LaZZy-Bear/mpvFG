import os, re, shutil, struct, subprocess, sys

REPO       = os.path.expanduser("~/mpvFG-repo")
LAYER_DIR  = os.path.join(REPO, "engine/lsfg-layer")
BUILD_DIR  = os.path.join(LAYER_DIR, "build")
APK_WORK_W = os.path.expanduser("~/apk_ui_work")
UI_PY      = os.path.join(REPO, "scripts/upgrade_fg_ui.py")

def run_cmd(cmd, cwd=None):
    res = subprocess.run(cmd, cwd=cwd, text=True, capture_output=True)
    if res.returncode != 0:
        sys.exit(f"[FAIL] {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")
    return res.stdout

# ==========================================================
# 1. Patch vk_layer_lsfg.c for Native 10-bit Passthrough (on=0)
# ==========================================================
vk_p = os.path.join(LAYER_DIR, "vk_layer_lsfg.c")
vk = open(vk_p).read()

if "Native 10-bit Passthrough" not in vk:
    old_sw = """    vka_queue_idle();
    free_img_sems();
    VkSwapchainCreateInfoKHR mod_ci = *pCreateInfo;"""

    new_sw = """    vka_queue_idle();
    free_img_sems();
    lsfg_poll_conf();
    if (!atomic_load(&g_on)) {
        if (G.chain) destroy_fg_chain();
        VkResult r = vk.vkCreateSwapchainKHR(device, pCreateInfo, pAllocator, pSwapchain);
        if (r == VK_SUCCESS) {
            int size_changed = (G.ext.width != pCreateInfo->imageExtent.width || G.ext.height != pCreateInfo->imageExtent.height);
            G.swap = *pSwapchain; G.ext = pCreateInfo->imageExtent; G.fmt = pCreateInfo->imageFormat; G.nimg = 0;
            if (size_changed) VLOG("Swapchain %ux%u (Native 10-bit Passthrough, fmt=%d)", G.ext.width, G.ext.height, (int)G.fmt);
        }
        return r;
    }
    VkSwapchainCreateInfoKHR mod_ci = *pCreateInfo;"""

    if old_sw not in vk:
        sys.exit("[FAIL] Could not find lsfg_CreateSwapchainKHR anchor in vk_layer_lsfg.c")
    vk = vk.replace(old_sw, new_sw, 1)

    old_pres = "if (!on) { if (G.chain) destroy_fg_chain(); return present_clean(queue, pPresentInfo); }"
    new_pres = "if (!on || G.nimg == 0) { if (G.chain) destroy_fg_chain(); return present_clean(queue, pPresentInfo); }"
    if old_pres in vk:
        vk = vk.replace(old_pres, new_pres, 1)

    open(vk_p, "w").write(vk)
    print("[OK] Patched vk_layer_lsfg.c with Native 10-bit Passthrough")
else:
    print("[INFO] vk_layer_lsfg.c already has Native 10-bit Passthrough")

# Rebuild libVkLayer_lsfg.so & strip DT_RUNPATH
run_cmd(["ninja", "-C", BUILD_DIR])
so_path = os.path.join(BUILD_DIR, "libVkLayer_lsfg.so")
buf = bytearray(open(so_path, "rb").read())
e_phoff = struct.unpack_from("<Q", buf, 32)[0]
e_phentsize, e_phnum = struct.unpack_from("<HH", buf, 54)
removed = 0
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    if struct.unpack_from("<I", buf, off)[0] == 2:
        p_offset = struct.unpack_from("<Q", buf, off + 8)[0]
        p_filesz = struct.unpack_from("<Q", buf, off + 32)[0]
        entries = []
        for pos in range(p_offset, p_offset + p_filesz, 16):
            d_tag, d_val = struct.unpack_from("<QQ", buf, pos)
            if d_tag == 0: break
            if d_tag in (15, 29):
                removed += 1
                continue
            entries.append((d_tag, d_val))
        for idx in range(p_filesz // 16):
            pos = p_offset + idx * 16
            if idx < len(entries):
                struct.pack_into("<QQ", buf, pos, entries[idx][0], entries[idx][1])
            else:
                struct.pack_into("<QQ", buf, pos, 0, 0)
        break
open(so_path, "wb").write(buf)
shutil.copy2(so_path, os.path.join(APK_WORK_W, "lib/arm64-v8a/libVkLayer_lsfg.so"))
print(f"[OK] Rebuilt & copied libVkLayer_lsfg.so (stripped {removed} RUNPATH)")

# ==========================================================
# 2. Patch scripts/upgrade_fg_ui.py with Dual Profile Switcher
# ==========================================================
u = open(UI_PY).read()

def must_replace(src, old, new, label):
    if old not in src:
        sys.exit(f"[FAIL] Pattern not found: {label}")
    return src.replace(old, new, 1)

if "writeMpvProfile" not in u:
    # 2a. Call writeMpvProfile(swOn.isChecked()) inside saveConfig()
    old_toast = '    const-string v2, "Frame Generation saved (applies in 2s)"'
    new_toast = (
        '    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;\n'
        '    invoke-virtual {{v2}}, Landroid/widget/Switch;->isChecked()Z\n'
        '    move-result v2\n'
        '    invoke-direct {{p0, v2}}, Lcom/svp/mpvfg/FgSettingsActivity;->writeMpvProfile(Z)V\n\n'
        '    const-string v2, "Profile saved (reopen video for 10-bit/MEMC switch)"'
    )
    u = must_replace(u, old_toast, new_toast, "saveConfig hook")

    # 2b. Add PLAYBACK PROFILE card right before the first mkCard in onCreate
    oc_idx = u.find(".method protected onCreate(Landroid/os/Bundle;)V")
    if oc_idx < 0:
        sys.exit("[FAIL] onCreate not found")
    mc_idx = u.find("invoke-direct {{p0, v1, v3}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard", oc_idx)
    if mc_idx < 0:
        sys.exit("[FAIL] first mkCard in onCreate not found")
    # Walk back to the line setting v3 for the first card
    line_start = u.rfind("\n", 0, mc_idx)
    prev_line_start = u.rfind("\n", 0, line_start) + 1

    profile_card = r"""    # PROFILE SWITCHER CARD
    const-string v3, "PLAYBACK PROFILE (1-TAP SWITCH)"
    invoke-direct {{p0, v1, v3}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    move-result-object v2

    new-instance v8, Landroid/widget/LinearLayout;
    invoke-direct {{v8, p0}}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v3, 0x0
    invoke-virtual {{v8, v3}}, Landroid/widget/LinearLayout;->setOrientation(I)V
    new-instance v3, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v4, -0x1
    const/4 v5, -0x2
    invoke-direct {{v3, v4, v5}}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    invoke-virtual {{v2, v8, v3}}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "Frame Gen (8-bit)"
    const/16 v4, 0x69
    const v5, {C_ACCENT_BG}
    const v6, -0x1
    const/4 v7, 0x0
    move-object v2, p0
    invoke-direct/range {{v2 .. v7}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, 0x0
    const/4 v6, -0x2
    const/high16 v7, 0x3f800000
    invoke-direct {{v4, v5, v6, v7}}, Landroid/widget/LinearLayout$LayoutParams;-><init>(IIF)V
    const/4 v5, 0x5
    invoke-direct {{p0, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {{v4, v6, v6, v5, v6}}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {{v8, v3, v4}}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "True 10-bit (Cinema)"
    const/16 v4, 0x6a
    const v5, {C_BADGE_BG}
    const v6, {C_BADGE_TX}
    const v7, {C_ACCENT}
    move-object v2, p0
    invoke-direct/range {{v2 .. v7}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, 0x0
    const/4 v6, -0x2
    const/high16 v7, 0x3f800000
    invoke-direct {{v4, v5, v6, v7}}, Landroid/widget/LinearLayout$LayoutParams;-><init>(IIF)V
    const/4 v5, 0x5
    invoke-direct {{p0, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {{v4, v5, v6, v6, v6}}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {{v8, v3, v4}}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

"""
    u = u[:prev_line_start] + profile_card + u[prev_line_start:]

    # 2c. Add writeMpvProfile(Z)V method before onClick(Landroid/view/View;)V
    write_prof_method = r""".method private writeMpvProfile(Z)V
    .locals 5
    :try_start_mp
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv"
    invoke-direct {{v0, v1}}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {{v0}}, Ljava/io/File;->mkdirs()Z

    if-eqz p1, :cond_prof_10bit
    const-string v1, "# Auto-managed by mpvFG (Frame Generation 8-bit Profile)\nvo=gpu-next\ngpu-api=vulkan\nhwdec=mediacodec-copy\nhwdec-codecs=all\nvideo-sync=audio\ninterpolation=no\ndither=yes\ndither-depth=8\ntemporal-dither=no\n"
    goto :cond_prof_wr
    :cond_prof_10bit
    const-string v1, "# Auto-managed by mpvFG (True 10-bit Cinema Profile)\nvo=gpu-next\ngpu-api=vulkan\nhwdec=mediacodec-copy\nhwdec-codecs=all\nfbo-format=rgba16hf\ntarget-colorspace-hint=yes\ndither=yes\ndither-depth=10\ntemporal-dither=yes\n"
    :cond_prof_wr
    new-instance v2, Ljava/io/FileWriter;
    const-string v3, "/sdcard/mpv/mpvfg_profile.conf"
    const/4 v4, 0x0
    invoke-direct {{v2, v3, v4}}, Ljava/io/FileWriter;-><init>(Ljava/lang/String;Z)V
    invoke-virtual {{v2, v1}}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {{v2}}, Ljava/io/FileWriter;->close()V

    # Ensure /sdcard/mpv/mpv.conf includes mpvfg_profile.conf
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/mpv.conf"
    invoke-direct {{v0, v1}}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {{v1}}, Ljava/lang/StringBuilder;-><init>()V
    invoke-virtual {{v0}}, Ljava/io/File;->exists()Z
    move-result v2
    if-eqz v2, :cond_append_inc
    new-instance v2, Ljava/io/BufferedReader;
    new-instance v3, Ljava/io/FileReader;
    invoke-direct {{v3, v0}}, Ljava/io/FileReader;-><init>(Ljava/io/File;)V
    invoke-direct {{v2, v3}}, Ljava/io/BufferedReader;-><init>(Ljava/io/Reader;)V
    :loop_mc
    invoke-virtual {{v2}}, Ljava/io/BufferedReader;->readLine()Ljava/lang/String;
    move-result-object v3
    if-eqz v3, :done_mc
    invoke-virtual {{v1, v3}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    const-string v3, "\n"
    invoke-virtual {{v1, v3}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    goto :loop_mc
    :done_mc
    invoke-virtual {{v2}}, Ljava/io/BufferedReader;->close()V
    invoke-virtual {{v1}}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    const-string v3, "mpvfg_profile.conf"
    invoke-virtual {{v2, v3}}, Ljava/lang/String;->indexOf(Ljava/lang/String;)I
    move-result v2
    if-ltz v2, :cond_append_inc
    return-void

    :cond_append_inc
    new-instance v2, Ljava/io/FileWriter;
    const-string v3, "/sdcard/mpv/mpv.conf"
    const/4 v4, 0x1
    invoke-direct {{v2, v3, v4}}, Ljava/io/FileWriter;-><init>(Ljava/lang/String;Z)V
    const-string v3, "\ninclude=/sdcard/mpv/mpvfg_profile.conf\n"
    invoke-virtual {{v2, v3}}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {{v2}}, Ljava/io/FileWriter;->close()V
    :try_end_mp
    .catch Ljava/lang/Throwable; {{:try_start_mp .. :try_end_mp}} :catch_mp
    :catch_mp
    return-void
.end method

"""
    u = must_replace(
        u,
        ".method public onClick(Landroid/view/View;)V",
        write_prof_method + ".method public onClick(Landroid/view/View;)V",
        "insert writeMpvProfile"
    )

    # 2d. Handle 0x69 (Frame Gen) & 0x6a (True 10-bit) in onClick
    old_c4 = """    :cond_c4
    invoke-virtual {{p0}}, Landroid/app/Activity;->finish()V
    return-void
.end method"""

    new_c4 = """    :cond_c4
    const/16 v1, 0x69
    if-ne v0, v1, :cond_c5
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    const/4 v1, 0x1
    invoke-virtual {{v0, v1}}, Landroid/widget/Switch;->setChecked(Z)V
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    return-void
    :cond_c5
    const/16 v1, 0x6a
    if-ne v0, v1, :cond_c6
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    const/4 v1, 0x0
    invoke-virtual {{v0, v1}}, Landroid/widget/Switch;->setChecked(Z)V
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    return-void
    :cond_c6
    invoke-virtual {{p0}}, Landroid/app/Activity;->finish()V
    return-void
.end method"""
    u = must_replace(u, old_c4, new_c4, "onClick profile buttons")

    open(UI_PY, "w").write(u)
    print("[OK] Patched scripts/upgrade_fg_ui.py with Dual Profile Switcher")
else:
    print("[INFO] upgrade_fg_ui.py already has Dual Profile Switcher")

# 3. Run upgrade_fg_ui.py to build & sign APK
print("[INFO] Building & signing APK...")
out = run_cmd([sys.executable, UI_PY])
print(out.strip())

# 4. Sync updated FgSettingsActivity.smali back to repo
for root, _, files in os.walk(APK_WORK_W):
    if "FgSettingsActivity.smali" in files:
        shutil.copy2(
            os.path.join(root, "FgSettingsActivity.smali"),
            os.path.join(REPO, "android/smali/com/svp/mpvfg/FgSettingsActivity.smali")
        )
        print("[OK] Synced FgSettingsActivity.smali to repo")
        break
