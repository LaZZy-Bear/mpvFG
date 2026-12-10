import os, re, shutil, struct, subprocess, sys

REPO       = os.path.expanduser("~/mpvFG-repo")
LAYER_DIR  = os.path.join(REPO, "engine/lsfg-layer")
BUILD_DIR  = os.path.join(LAYER_DIR, "build")
APK_WORK_W = os.path.expanduser("~/apk_ui_work")

def run_cmd(cmd, cwd=None):
    res = subprocess.run(cmd, cwd=cwd, text=True, capture_output=True)
    if res.returncode != 0:
        sys.exit(f"[FAIL] {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")
    return res.stdout

# ==========================================================
# 1. Unlock mult=5 (LSFG_MAX_GENERATIONS = 4) in C engine
# ==========================================================
lsfg_h = os.path.join(LAYER_DIR, "lsfg/lsfg.h")
txt = open(lsfg_h).read()
txt = txt.replace("LSFG_MAX_GENERATIONS = 3,", "LSFG_MAX_GENERATIONS = 4,")
open(lsfg_h, "w").write(txt)

svp_c = os.path.join(LAYER_DIR, "svp/svp_chain.c")
txt = open(svp_c).read()
txt = re.sub(r'(#define\s+SVP_MAX_GEN_CAP\s+)\d+u?', r'\g<1>4u', txt)
open(svp_c, "w").write(txt)

hc_p = os.path.join(LAYER_DIR, "lsfg_hotconf.h")
txt = open(hc_p).read()
txt = txt.replace("val > 4 ? 4 : val", "val > 5 ? 5 : val")
open(hc_p, "w").write(txt)

vk_p = os.path.join(LAYER_DIR, "vk_layer_lsfg.c")
txt = open(vk_p).read()
txt = txt.replace("mult > 4 ? 4 : mult", "mult > 5 ? 5 : mult")
open(vk_p, "w").write(txt)
print("[OK] Engine unlocked for mult=2..5 (LSFG_MAX_GENERATIONS=4)")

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
# 2. Upgrade scripts/upgrade_fg_ui.py (spMult + spTarget + Edit Conf)
# ==========================================================
ui_py = os.path.join(REPO, "scripts/upgrade_fg_ui.py")
u = open(ui_py).read()

def must_replace(src, old, new, label):
    if old not in src:
        sys.exit(f"[FAIL] Pattern not found for {label}")
    return src.replace(old, new, 1)

# 2a. Replace field spFps -> spMult + spTarget
u = must_replace(
    u,
    ".field private spFps:Landroid/widget/Spinner;",
    ".field private spMult:Landroid/widget/Spinner;\n.field private spTarget:Landroid/widget/Spinner;",
    "fields"
)

# 2b. Replace saveConfig spFps block
old_save = """    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spFps:Landroid/widget/Spinner;
    invoke-virtual {{v2}}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    const/4 v3, 0x1
    if-ne v2, v3, :cond_fps2
    const-string v3, "mult=3\\ntarget=60\\n"
    goto :cond_fps_end
    :cond_fps2
    const/4 v3, 0x2
    if-ne v2, v3, :cond_fps0
    const-string v3, "mult=3\\ntarget=0\\n"
    goto :cond_fps_end
    :cond_fps0
    const-string v3, "mult=2\\ntarget=0\\n"
    :cond_fps_end
    invoke-virtual {{v1, v3}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;"""

new_save = """    const-string v2, "mult="
    invoke-virtual {{v1, v2}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spMult:Landroid/widget/Spinner;
    invoke-virtual {{v2}}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    add-int/lit8 v2, v2, 0x2
    invoke-virtual {{v1, v2}}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\\n"
    invoke-virtual {{v1, v2}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "target="
    invoke-virtual {{v1, v2}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spTarget:Landroid/widget/Spinner;
    invoke-virtual {{v2}}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    if-nez v2, :cond_tg1
    const/4 v3, 0x0
    goto :cond_tg_end
    :cond_tg1
    const/4 v3, 0x1
    if-ne v2, v3, :cond_tg2
    const/16 v3, 0x3c
    goto :cond_tg_end
    :cond_tg2
    const/4 v3, 0x2
    if-ne v2, v3, :cond_tg3
    const/16 v3, 0x5a
    goto :cond_tg_end
    :cond_tg3
    const/16 v3, 0x78
    :cond_tg_end
    invoke-virtual {{v1, v3}}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\\n"
    invoke-virtual {{v1, v2}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;"""

u = must_replace(u, old_save, new_save, "saveConfig")

# 2c. Replace syncViewsFromState spFps block
old_sync = """    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    const/4 v2, 0x0
    const/4 v0, 0x3
    if-lt v1, v0, :cond_sf_set
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    if-lez v1, :cond_sf2
    const/4 v2, 0x1
    goto :cond_sf_set
    :cond_sf2
    const/4 v2, 0x2
    :cond_sf_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spFps:Landroid/widget/Spinner;
    invoke-virtual {{v0, v2}}, Landroid/widget/Spinner;->setSelection(I)V"""

new_sync = """    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    add-int/lit8 v2, v1, -0x2
    if-gez v2, :cond_sm_hi
    const/4 v2, 0x0
    :cond_sm_hi
    const/4 v0, 0x3
    if-le v2, v0, :cond_sm_set
    const/4 v2, 0x3
    :cond_sm_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spMult:Landroid/widget/Spinner;
    invoke-virtual {{v0, v2}}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    if-gtz v1, :cond_st1
    const/4 v2, 0x0
    goto :cond_st_set
    :cond_st1
    const/16 v3, 0x3c
    if-gt v1, v3, :cond_st2
    const/4 v2, 0x1
    goto :cond_st_set
    :cond_st2
    const/16 v3, 0x5a
    if-gt v1, v3, :cond_st3
    const/4 v2, 0x2
    goto :cond_st_set
    :cond_st3
    const/4 v2, 0x3
    :cond_st_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spTarget:Landroid/widget/Spinner;
    invoke-virtual {{v0, v2}}, Landroid/widget/Spinner;->setSelection(I)V"""

u = must_replace(u, old_sync, new_sync, "syncViewsFromState")

# 2d. Replace onCreate spFps spinner with spMult (2x-5x) + spTarget (Off/60/90/120)
old_sp = """    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "2x (48 fps)"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "3x -> 60 fps (Target)"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "3x (72 fps)"
    aput-object v7, v5, v6
    const-string v6, "Frame Rate Multiplier"
    invoke-direct {{p0, v2, v6, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spFps:Landroid/widget/Spinner;"""

new_sp = """    const/4 v4, 0x4
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "2x"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "3x"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "4x"
    aput-object v7, v5, v6
    const/4 v6, 0x3
    const-string v7, "5x"
    aput-object v7, v5, v6
    const-string v6, "Frame Rate Multiplier (mult)"
    invoke-direct {{p0, v2, v6, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spMult:Landroid/widget/Spinner;

    const/4 v4, 0x4
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "Off (Use Multiplier)"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "60 fps"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "90 fps"
    aput-object v7, v5, v6
    const/4 v6, 0x3
    const-string v7, "120 fps"
    aput-object v7, v5, v6
    const-string v6, "Target FPS (target)"
    invoke-direct {{p0, v2, v6, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spTarget:Landroid/widget/Spinner;"""

u = must_replace(u, old_sp, new_sp, "onCreate spinners")

# 2e. Add "Edit lsfg.conf (Text Editor)" button right after Close row in onCreate
old_end_oncreate = """    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    invoke-virtual {{p0, v0}}, Landroid/app/Activity;->setContentView(Landroid/view/View;)V
    return-void
.end method"""

new_end_oncreate = """    const-string v3, "Edit lsfg.conf (Text Editor)"
    const/16 v4, 0x68
    const v5, {C_BADGE_BG}
    const v6, {C_BADGE_TX}
    const v7, {C_ACCENT}
    move-object v2, p0
    invoke-direct/range {{v2 .. v7}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, -0x1
    const/4 v6, -0x2
    invoke-direct {{v4, v5, v6}}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    const/16 v5, 0xa
    invoke-direct {{p0, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {{v4, v6, v5, v6, v6}}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {{v1, v3, v4}}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    invoke-virtual {{p0, v0}}, Landroid/app/Activity;->setContentView(Landroid/view/View;)V
    return-void
.end method

.method protected onResume()V
    .locals 0
    invoke-super {{p0}}, Landroid/app/Activity;->onResume()V
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->loadConfig()V
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    return-void
.end method

.method private openConfExternal()V
    .locals 5
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/lsfg.conf"
    invoke-direct {{v0, v1}}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {{v0}}, Ljava/io/File;->exists()Z
    move-result v1
    if-nez v1, :cond_file_ok
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    :cond_file_ok

    :try_start_open
    const-string v1, "com.svp.mpvfg.provider"
    invoke-static {{p0, v1, v0}}, Landroidx/core/content/FileProvider;->getUriForFile(Landroid/content/Context;Ljava/lang/String;Ljava/io/File;)Landroid/net/Uri;
    move-result-object v1

    new-instance v2, Landroid/content/Intent;
    const-string v3, "android.intent.action.EDIT"
    invoke-direct {{v2, v3}}, Landroid/content/Intent;-><init>(Ljava/lang/String;)V
    const-string v3, "text/plain"
    invoke-virtual {{v2, v1, v3}}, Landroid/content/Intent;->setDataAndType(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;
    const/4 v3, 0x3
    invoke-virtual {{v2, v3}}, Landroid/content/Intent;->addFlags(I)Landroid/content/Intent;
    const-string v3, "Edit lsfg.conf"
    invoke-static {{v2, v3}}, Landroid/content/Intent;->createChooser(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;
    move-result-object v2
    invoke-virtual {{p0, v2}}, Landroid/app/Activity;->startActivity(Landroid/content/Intent;)V
    return-void
    :try_end_open
    .catch Ljava/lang/Throwable; {{:try_start_open .. :try_end_open}} :catch_edit

    :catch_edit
    :try_start_view
    const-string v1, "com.svp.mpvfg.provider"
    invoke-static {{p0, v1, v0}}, Landroidx/core/content/FileProvider;->getUriForFile(Landroid/content/Context;Ljava/lang/String;Ljava/io/File;)Landroid/net/Uri;
    move-result-object v1

    new-instance v2, Landroid/content/Intent;
    const-string v3, "android.intent.action.VIEW"
    invoke-direct {{v2, v3}}, Landroid/content/Intent;-><init>(Ljava/lang/String;)V
    const-string v3, "text/plain"
    invoke-virtual {{v2, v1, v3}}, Landroid/content/Intent;->setDataAndType(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;
    const/4 v3, 0x3
    invoke-virtual {{v2, v3}}, Landroid/content/Intent;->addFlags(I)Landroid/content/Intent;
    const-string v3, "Open lsfg.conf"
    invoke-static {{v2, v3}}, Landroid/content/Intent;->createChooser(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;
    move-result-object v2
    invoke-virtual {{p0, v2}}, Landroid/app/Activity;->startActivity(Landroid/content/Intent;)V
    return-void
    :try_end_view
    .catch Ljava/lang/Throwable; {{:try_start_view .. :try_end_view}} :catch_view

    :catch_view
    const-string v1, "No text editor app found for /sdcard/mpv/lsfg.conf"
    const/4 v2, 0x1
    invoke-static {{p0, v1, v2}}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {{v1}}, Landroid/widget/Toast;->show()V
    return-void
.end method"""

u = must_replace(u, old_end_oncreate, new_end_oncreate, "onCreate end + openConfExternal")

# 2f. Hook button 0x68 in onClick
old_onclick = """    :cond_c3
    invoke-virtual {{p0}}, Landroid/app/Activity;->finish()V
    return-void
.end method"""

new_onclick = """    :cond_c3
    const/16 v1, 0x68
    if-ne v0, v1, :cond_c4
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->openConfExternal()V
    return-void
    :cond_c4
    invoke-virtual {{p0}}, Landroid/app/Activity;->finish()V
    return-void
.end method"""

u = must_replace(u, old_onclick, new_onclick, "onClick")

open(ui_py, "w").write(u)
print("[OK] Updated scripts/upgrade_fg_ui.py")

# 3. Run upgrade_fg_ui.py to regenerate smali, build & sign APK
print("[INFO] Running upgrade_fg_ui.py to build & sign APK...")
out = run_cmd([sys.executable, ui_py])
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
