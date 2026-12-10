import os, re, shutil, subprocess, sys, zipfile

W          = os.path.expanduser("~/apk_ui_work")
ICON_SRC   = "/sdcard/Download/icon.png"
APK_WORK   = "/sdcard/lsfg-mpvrx/apk-work"
SIGNER_JAR = os.path.join(APK_WORK, "signer.jar")
STABLE_BAK = "/sdcard/lsfg-mpvrx/svp-vulkan-stable-bak"
OUT_DIR    = "/sdcard/Download"
OUT_APK    = os.path.join(OUT_DIR, "mpvFG-final-aligned-debugSigned.apk")
RAW_APK    = os.path.expanduser("~/mpvFG-final.apk")

OLD_PKG = "app.gyrolet.mpvrx"
NEW_PKG = "com.svp.mpvfg"

def run_cmd(cmd, cwd=None):
    res = subprocess.run(cmd, cwd=cwd, text=True, capture_output=True)
    if res.returncode != 0:
        sys.exit(f"[FAIL] {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")
    return res.stdout

assert os.path.isdir(W), f"Missing {W}"
assert os.path.isfile(ICON_SRC), f"Missing icon: {ICON_SRC}"

print("=== [1/6] Generating App Icons from /sdcard/Download/icon.png ===")
for folder, sz in [
    ("mipmap-mdpi", 48), ("mipmap-hdpi", 72), ("mipmap-xhdpi", 96),
    ("mipmap-xxhdpi", 144), ("mipmap-xxxhdpi", 192),
]:
    d = os.path.join(W, "res", folder)
    os.makedirs(d, exist_ok=True)
    out_png = os.path.join(d, "ic_mpvfg_icon.png")
    run_cmd(["ffmpeg", "-y", "-i", ICON_SRC, "-vf", f"scale={sz}:{sz}:flags=lanczos", out_png])

nodpi = os.path.join(W, "res", "drawable-nodpi")
os.makedirs(nodpi, exist_ok=True)
fg_png = os.path.join(nodpi, "ic_mpvfg_fg.png")
run_cmd([
    "ffmpeg", "-y", "-i", ICON_SRC,
    "-vf", "scale=288:288:force_original_aspect_ratio=decrease:flags=lanczos,pad=432:432:(ow-iw)/2:(oh-ih)/2:color=0x00000000",
    fg_png
])

anydpi = os.path.join(W, "res", "mipmap-anydpi")
os.makedirs(anydpi, exist_ok=True)
ADAPTIVE_XML = """<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@color/ic_mpvfg_bg" />
    <foreground android:drawable="@drawable/ic_mpvfg_fg" />
</adaptive-icon>
"""
open(os.path.join(anydpi, "ic_mpvfg_icon.xml"), "w", encoding="utf-8").write(ADAPTIVE_XML)

colors_p = os.path.join(W, "res/values/colors.xml")
ct = open(colors_p, "r", encoding="utf-8").read()
if 'name="ic_mpvfg_bg"' not in ct:
    ct = ct.replace("</resources>", '    <color name="ic_mpvfg_bg">#FF121216</color>\n</resources>', 1)
    open(colors_p, "w", encoding="utf-8").write(ct)
print("[OK] Generated adaptive & raster icons (@mipmap/ic_mpvfg_icon)")

print("=== [2/6] Renaming Package -> com.svp.mpvfg & Wiring Manifest ===")
man_p = os.path.join(W, "AndroidManifest.xml")
man = open(man_p, "r", encoding="utf-8").read()

man = man.replace(f'package="{OLD_PKG}"', f'package="{NEW_PKG}"', 1)
man = man.replace(f'{OLD_PKG}.DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION', f'{NEW_PKG}.DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION')
for suf in [".androidx-startup", ".crash-reports", ".provider", ".resources.AndroidContextProvider", ".tvdocuments"]:
    man = man.replace(f'android:authorities="{OLD_PKG}{suf}"', f'android:authorities="{NEW_PKG}{suf}"')

man = man.replace('android:icon="@mipmap/ic_launcher_solid_purple"', 'android:icon="@mipmap/ic_mpvfg_icon"')
man = man.replace('android:roundIcon="@mipmap/ic_launcher_solid_purple_round"', 'android:roundIcon="@mipmap/ic_mpvfg_icon"')
man = man.replace('android:icon="@mipmap/ic_launcher_black_solid"', 'android:icon="@mipmap/ic_mpvfg_icon"')

act_decl = '        <activity android:exported="false" android:name="com.svp.mpvfg.FgSettingsActivity" android:theme="@android:style/Theme.DeviceDefault.NoActionBar"/>'
if "com.svp.mpvfg.FgSettingsActivity" not in man:
    man = man.replace("</application>", act_decl + "\n    </application>", 1)
open(man_p, "w", encoding="utf-8").write(man)

# Restore r75.smali / s43.smali if truncated to 0 bytes by previous run
r75 = os.path.join(W, "smali/r75.smali")
s43 = os.path.join(W, "smali/s43.smali")
if (os.path.isfile(r75) and os.path.getsize(r75) == 0) or (os.path.isfile(s43) and os.path.getsize(s43) == 0):
    print("[INFO] Restoring truncated r75.smali / s43.smali from base APK...")
    candidates = [
        os.path.expanduser("~/mpvFG.apk"),
        os.path.join(APK_WORK, "mpvFG.apk"),
        os.path.join(STABLE_BAK, "mpvFG-signed.apk"),
        os.path.join(OUT_DIR, "mpvFG.apk"),
    ]
    for folder in [os.path.expanduser("~"), APK_WORK, STABLE_BAK, OUT_DIR]:
        if os.path.isdir(folder):
            for fn in sorted(os.listdir(folder)):
                if fn.endswith(".apk") and "final" not in fn:
                    candidates.append(os.path.join(folder, fn))
    base_apk = next((p for p in candidates if os.path.isfile(p)), None)
    assert base_apk, "Cannot find base APK to restore r75.smali / s43.smali!"
    tmp_dec = os.path.expanduser("~/tmp_smali_restore")
    if os.path.exists(tmp_dec):
        shutil.rmtree(tmp_dec)
    run_cmd(["apktool", "d", "--no-res", "-f", base_apk, "-o", tmp_dec])
    for rel_s in ["smali/r75.smali", "smali/s43.smali"]:
        src_s = os.path.join(tmp_dec, rel_s)
        dst_s = os.path.join(W, rel_s)
        if os.path.isfile(src_s):
            shutil.copy2(src_s, dst_s)
    shutil.rmtree(tmp_dec, ignore_errors=True)
    print(f"[OK] Restored smali files from {base_apk}")

if os.path.isfile(r75):
    txt = open(r75, "r", encoding="utf-8").read()
    assert len(txt) > 0, "r75.smali is empty!"
    open(r75, "w", encoding="utf-8").write(txt.replace(f'"{OLD_PKG}.tvdocuments"', f'"{NEW_PKG}.tvdocuments"'))
if os.path.isfile(s43):
    txt = open(s43, "r", encoding="utf-8").read()
    assert len(txt) > 0, "s43.smali is empty!"
    open(s43, "w", encoding="utf-8").write(txt.replace(f'Package: {OLD_PKG}', f'Package: {NEW_PKG}'))
print("[OK] Manifest & hardcoded authorities updated to com.svp.mpvfg")

print("=== [3/6] Updating Settings Strings & Sanitizing '$' Resources ===")
for rel in ["res/values/strings.xml", "res/values-th/strings.xml"]:
    sp = os.path.join(W, rel)
    if not os.path.isfile(sp): continue
    st = open(sp, "r", encoding="utf-8").read()
    st = re.sub(r'(<string name="app_name">)[^<]*(</string>)', r'\1mpvFG\2', st)
    st = re.sub(r'(<string name="pref_hall_of_fame_title">)[^<]*(</string>)', r'\1Frame Generation\2', st)
    st = re.sub(r'(<string name="pref_hall_of_fame_summary">)[^<]*(</string>)', r'\1SVP-Vulkan GPU MEMC, Auto/Anime/Movie &amp; sharpness\2', st)
    open(sp, "w", encoding="utf-8").write(st)

res_dir = os.path.join(W, "res")
renamed_count = 0
for root, dirs, files in os.walk(res_dir):
    for fn in files:
        if fn.startswith("$"):
            os.replace(os.path.join(root, fn), os.path.join(root, "aapt_" + fn[1:]))
            renamed_count += 1

for root, dirs, files in os.walk(res_dir):
    for fn in files:
        if fn.endswith(".xml"):
            xp = os.path.join(root, fn)
            xt = open(xp, "r", encoding="utf-8").read()
            xt_new = re.sub(r'@([a-z0-9_]+)/\$', r'@\1/aapt_', xt)
            xt_new = xt_new.replace('name="$', 'name="aapt_')
            if xt_new != xt:
                open(xp, "w", encoding="utf-8").write(xt_new)
print(f"[OK] Strings updated & sanitized {renamed_count} '$' resource files for aapt2")

print("=== [4/6] Injecting FgSettingsActivity.smali (Native Dark UI -> lsfg.conf) ===")
SMALI_CODE = r""".class public Lcom/svp/mpvfg/FgSettingsActivity;
.super Landroid/app/Activity;
.implements Landroid/view/View$OnClickListener;
.implements Landroid/widget/SeekBar$OnSeekBarChangeListener;

.field private static sHost:Landroid/app/Activity;
.field private static sLastOpen:J

.field private fOn:I
.field private fAlgo:I
.field private fMult:I
.field private fTarget:I
.field private fScale:I
.field private fFsr:I
.field private fSharp:I
.field private fSub:I
.field private fDelay:I
.field private fScan:I
.field private fSad:I
.field private fSmooth:I
.field private fLog:I
.field private fHz:I

.field private swOn:Landroid/widget/Switch;
.field private spAlgo:Landroid/widget/Spinner;
.field private spFps:Landroid/widget/Spinner;
.field private sbScale:Landroid/widget/SeekBar;
.field private tvScale:Landroid/widget/TextView;
.field private swFsr:Landroid/widget/Switch;
.field private sbSharp:Landroid/widget/SeekBar;
.field private tvSharp:Landroid/widget/TextView;
.field private swSub:Landroid/widget/Switch;
.field private sbDelay:Landroid/widget/SeekBar;
.field private tvDelay:Landroid/widget/TextView;
.field private sbScan:Landroid/widget/SeekBar;
.field private tvScan:Landroid/widget/TextView;
.field private sbSad:Landroid/widget/SeekBar;
.field private tvSad:Landroid/widget/TextView;
.field private sbSmooth:Landroid/widget/SeekBar;
.field private tvSmooth:Landroid/widget/TextView;
.field private swLog:Landroid/widget/Switch;

.method public constructor <init>()V
    .locals 0
    invoke-direct {p0}, Landroid/app/Activity;-><init>()V
    return-void
.end method

.method public static setHost(Landroid/app/Activity;)V
    .locals 0
    sput-object p0, Lcom/svp/mpvfg/FgSettingsActivity;->sHost:Landroid/app/Activity;
    return-void
.end method

.method public static openAndPop(Ljava/util/List;)V
    .locals 6
    :try_start_pop
    if-eqz p0, :cond_nopop
    invoke-interface {p0}, Ljava/util/List;->size()I
    move-result v0
    const/4 v1, 0x1
    if-le v0, v1, :cond_nopop
    add-int/lit8 v0, v0, -0x1
    invoke-interface {p0, v0}, Ljava/util/List;->remove(I)Ljava/lang/Object;
    :cond_nopop
    :try_end_pop
    .catch Ljava/lang/Throwable; {:try_start_pop .. :try_end_pop} :catch_pop
    :catch_pop

    invoke-static {}, Ljava/lang/System;->currentTimeMillis()J
    move-result-wide v0
    sget-wide v2, Lcom/svp/mpvfg/FgSettingsActivity;->sLastOpen:J
    sub-long v2, v0, v2
    const-wide/16 v4, 0x1f4
    cmp-long v2, v2, v4
    if-gez v2, :cond_launch
    return-void

    :cond_launch
    sput-wide v0, Lcom/svp/mpvfg/FgSettingsActivity;->sLastOpen:J
    sget-object v0, Lcom/svp/mpvfg/FgSettingsActivity;->sHost:Landroid/app/Activity;
    if-eqz v0, :cond_done
    new-instance v1, Landroid/content/Intent;
    const-class v2, Lcom/svp/mpvfg/FgSettingsActivity;
    invoke-direct {v1, v0, v2}, Landroid/content/Intent;-><init>(Landroid/content/Context;Ljava/lang/Class;)V
    invoke-virtual {v0, v1}, Landroid/app/Activity;->startActivity(Landroid/content/Intent;)V
    :cond_done
    return-void
.end method

.method private dp(I)I
    .locals 2
    invoke-virtual {p0}, Landroid/app/Activity;->getResources()Landroid/content/res/Resources;
    move-result-object v0
    invoke-virtual {v0}, Landroid/content/res/Resources;->getDisplayMetrics()Landroid/util/DisplayMetrics;
    move-result-object v0
    iget v0, v0, Landroid/util/DisplayMetrics;->density:F
    int-to-float v1, p1
    mul-float/2addr v1, v0
    float-to-int v0, v1
    return v0
.end method

.method private resetDefaults()V
    .locals 2
    const/4 v0, 0x1
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fOn:I
    const/4 v0, 0x2
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    const/4 v0, 0x0
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    const/16 v0, 0x41
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScale:I
    const/4 v0, 0x1
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fFsr:I
    const/16 v0, 0x37
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSharp:I
    const/4 v0, 0x1
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSub:I
    const/16 v0, 0x50
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fDelay:I
    const/16 v0, 0xf
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScan:I
    const/16 v0, 0x2d
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSad:I
    const/16 v0, 0x3c
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSmooth:I
    const/4 v0, 0x0
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fLog:I
    const/16 v0, 0x78
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fHz:I
    return-void
.end method

.method private loadConfig()V
    .locals 7
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->resetDefaults()V
    :try_start_rd
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/lsfg.conf"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v1
    if-nez v1, :cond_open
    return-void

    :cond_open
    new-instance v1, Ljava/io/BufferedReader;
    new-instance v2, Ljava/io/FileReader;
    invoke-direct {v2, v0}, Ljava/io/FileReader;-><init>(Ljava/io/File;)V
    invoke-direct {v1, v2}, Ljava/io/BufferedReader;-><init>(Ljava/io/Reader;)V

    :loop_rd
    invoke-virtual {v1}, Ljava/io/BufferedReader;->readLine()Ljava/lang/String;
    move-result-object v2
    if-eqz v2, :cond_eof
    invoke-virtual {v2}, Ljava/lang/String;->trim()Ljava/lang/String;
    move-result-object v2
    const-string v3, "#"
    invoke-virtual {v2, v3}, Ljava/lang/String;->startsWith(Ljava/lang/String;)Z
    move-result v3
    if-nez v3, :loop_rd
    const/16 v3, 0x3d
    invoke-virtual {v2, v3}, Ljava/lang/String;->indexOf(I)I
    move-result v3
    if-lez v3, :loop_rd

    const/4 v4, 0x0
    invoke-virtual {v2, v4, v3}, Ljava/lang/String;->substring(II)Ljava/lang/String;
    move-result-object v4
    invoke-virtual {v4}, Ljava/lang/String;->trim()Ljava/lang/String;
    move-result-object v4
    add-int/lit8 v3, v3, 0x1
    invoke-virtual {v2, v3}, Ljava/lang/String;->substring(I)Ljava/lang/String;
    move-result-object v5
    invoke-virtual {v5}, Ljava/lang/String;->trim()Ljava/lang/String;
    move-result-object v5

    const-string v6, "algo"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_not_algo
    const-string v6, "anime"
    invoke-virtual {v5, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_a1
    const/4 v6, 0x0
    iput v6, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    goto/16 :loop_rd
    :cond_a1
    const-string v6, "movie"
    invoke-virtual {v5, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_a2
    const/4 v6, 0x1
    iput v6, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    goto/16 :loop_rd
    :cond_a2
    const/4 v6, 0x2
    iput v6, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    goto/16 :loop_rd

    :cond_not_algo
    :try_start_num
    invoke-static {v5}, Ljava/lang/Integer;->parseInt(Ljava/lang/String;)I
    move-result v5
    :try_end_num
    .catch Ljava/lang/Throwable; {:try_start_num .. :try_end_num} :loop_rd

    const-string v6, "on"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k1
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fOn:I
    goto/16 :loop_rd

    :cond_k1
    const-string v6, "mult"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k2
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    goto/16 :loop_rd

    :cond_k2
    const-string v6, "target"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k3
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    goto/16 :loop_rd

    :cond_k3
    const-string v6, "scale"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k4
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScale:I
    goto/16 :loop_rd

    :cond_k4
    const-string v6, "fsr"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k5
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fFsr:I
    goto/16 :loop_rd

    :cond_k5
    const-string v6, "sharp"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k6
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSharp:I
    goto/16 :loop_rd

    :cond_k6
    const-string v6, "sub_shield"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k7
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSub:I
    goto/16 :loop_rd

    :cond_k7
    const-string v6, "auto_delay"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k8
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fDelay:I
    goto/16 :loop_rd

    :cond_k8
    const-string v6, "auto_scan"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k9
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScan:I
    goto/16 :loop_rd

    :cond_k9
    const-string v6, "sad_cut"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k10
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSad:I
    goto/16 :loop_rd

    :cond_k10
    const-string v6, "smooth"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k11
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSmooth:I
    goto/16 :loop_rd

    :cond_k11
    const-string v6, "log"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k12
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fLog:I
    goto/16 :loop_rd

    :cond_k12
    const-string v6, "hz"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :loop_rd
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fHz:I
    goto/16 :loop_rd

    :cond_eof
    invoke-virtual {v1}, Ljava/io/BufferedReader;->close()V
    :try_end_rd
    .catch Ljava/lang/Throwable; {:try_start_rd .. :try_end_rd} :catch_rd
    :catch_rd
    return-void
.end method

.method private saveConfig()V
    .locals 5
    :try_start_wr
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->mkdirs()Z

    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {v1}, Ljava/lang/StringBuilder;-><init>()V

    const-string v2, "on="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "algo="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spAlgo:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    if-nez v2, :cond_al1
    const-string v3, "auto"
    goto :cond_al_end
    :cond_al1
    const/4 v3, 0x1
    if-ne v2, v3, :cond_al2
    const-string v3, "anime"
    goto :cond_al_end
    :cond_al2
    const-string v3, "movie"
    :cond_al_end
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spFps:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    const/4 v3, 0x1
    if-ne v2, v3, :cond_fps2
    const-string v3, "mult=3\ntarget=60\n"
    goto :cond_fps_end
    :cond_fps2
    const/4 v3, 0x2
    if-ne v2, v3, :cond_fps0
    const-string v3, "mult=3\ntarget=0\n"
    goto :cond_fps_end
    :cond_fps0
    const-string v3, "mult=2\ntarget=0\n"
    :cond_fps_end
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "scale="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    add-int/lit8 v2, v2, 0x23
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "fsr="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swFsr:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "sharp="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "sub_shield="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swSub:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "auto_delay="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "auto_scan="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    add-int/lit8 v2, v2, 0x5
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "sad_cut="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    add-int/lit8 v2, v2, 0xf
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "smooth="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "log="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swLog:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "hz="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fHz:I
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    new-instance v2, Ljava/io/FileWriter;
    const-string v3, "/sdcard/mpv/lsfg.conf"
    const/4 v4, 0x0
    invoke-direct {v2, v3, v4}, Ljava/io/FileWriter;-><init>(Ljava/lang/String;Z)V
    invoke-virtual {v1}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v3
    invoke-virtual {v2, v3}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {v2}, Ljava/io/FileWriter;->close()V

    const-string v2, "Frame Generation saved (applies in 2s)"
    const/4 v3, 0x0
    invoke-static {p0, v2, v3}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v2
    invoke-virtual {v2}, Landroid/widget/Toast;->show()V
    invoke-virtual {p0}, Landroid/app/Activity;->finish()V
    return-void
    :try_end_wr
    .catch Ljava/lang/Throwable; {:try_start_wr .. :try_end_wr} :catch_wr

    :catch_wr
    move-exception v0
    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {v1}, Ljava/lang/StringBuilder;-><init>()V
    const-string v2, "Save failed (grant All Files Access): "
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v0}, Ljava/lang/Throwable;->getMessage()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v1}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v1
    const/4 v2, 0x1
    invoke-static {p0, v1, v2}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {v1}, Landroid/widget/Toast;->show()V
    return-void
.end method

.method private syncViewsFromState()V
    .locals 3
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fOn:I
    const/4 v2, 0x0
    if-eqz v1, :cond_on0
    const/4 v2, 0x1
    :cond_on0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    const/4 v2, 0x0
    if-nez v1, :cond_sa1
    const/4 v2, 0x1
    goto :cond_sa_set
    :cond_sa1
    const/4 v0, 0x1
    if-ne v1, v0, :cond_sa_set
    const/4 v2, 0x2
    :cond_sa_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spAlgo:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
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
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScale:I
    add-int/lit8 v1, v1, -0x23
    if-gez v1, :cond_sc1
    const/4 v1, 0x0
    :cond_sc1
    const/16 v2, 0x2d
    if-le v1, v2, :cond_sc2
    const/16 v1, 0x2d
    :cond_sc2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swFsr:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fFsr:I
    const/4 v2, 0x0
    if-eqz v1, :cond_fsr0
    const/4 v2, 0x1
    :cond_fsr0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSharp:I
    if-gez v1, :cond_sh1
    const/4 v1, 0x0
    :cond_sh1
    const/16 v2, 0x64
    if-le v1, v2, :cond_sh2
    const/16 v1, 0x64
    :cond_sh2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swSub:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSub:I
    const/4 v2, 0x0
    if-eqz v1, :cond_sub0
    const/4 v2, 0x1
    :cond_sub0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fDelay:I
    if-gez v1, :cond_dl1
    const/4 v1, 0x0
    :cond_dl1
    const/16 v2, 0xb4
    if-le v1, v2, :cond_dl2
    const/16 v1, 0xb4
    :cond_dl2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScan:I
    add-int/lit8 v1, v1, -0x5
    if-gez v1, :cond_sn1
    const/4 v1, 0x0
    :cond_sn1
    const/16 v2, 0x28
    if-le v1, v2, :cond_sn2
    const/16 v1, 0x28
    :cond_sn2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSad:I
    add-int/lit8 v1, v1, -0xf
    if-gez v1, :cond_sd1
    const/4 v1, 0x0
    :cond_sd1
    const/16 v2, 0x46
    if-le v1, v2, :cond_sd2
    const/16 v1, 0x46
    :cond_sd2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSmooth:I
    if-gez v1, :cond_sm1
    const/4 v1, 0x0
    :cond_sm1
    const/16 v2, 0x64
    if-le v1, v2, :cond_sm2
    const/16 v1, 0x64
    :cond_sm2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swLog:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fLog:I
    const/4 v2, 0x0
    if-eqz v1, :cond_lg0
    const/4 v2, 0x1
    :cond_lg0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->updateLabels()V
    return-void
.end method

.method private updateLabels()V
    .locals 3
    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Resolution Scale: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    add-int/lit8 v1, v1, 0x23
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "%"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScale:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "FSR Sharpness: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "%"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSharp:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Auto-Detect Intro Delay: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "s"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvDelay:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Auto-Detect Scan Window: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    add-int/lit8 v1, v1, 0x5
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "s"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScan:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Scene Cut Threshold (sad_cut): "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    add-int/lit8 v1, v1, 0xf
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSad:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Motion Smoothing (smooth): "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSmooth:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    return-void
.end method

.method private mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    .locals 4
    new-instance v0, Landroid/widget/Switch;
    invoke-direct {v0, p0}, Landroid/widget/Switch;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/Switch;->setText(Ljava/lang/CharSequence;)V
    const/4 v1, -0x1
    invoke-virtual {v0, v1}, Landroid/widget/Switch;->setTextColor(I)V
    const/high16 v1, 0x41700000
    invoke-virtual {v0, v1}, Landroid/widget/Switch;->setTextSize(F)V
    const/16 v1, 0x8
    invoke-direct {p0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/4 v3, 0x0
    invoke-virtual {v0, v3, v2, v3, v2}, Landroid/widget/Switch;->setPadding(IIII)V
    invoke-virtual {p1, v0}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method private mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    .locals 3
    new-instance v0, Landroid/widget/TextView;
    invoke-direct {v0, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const v1, -0x222223
    invoke-virtual {v0, v1}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v1, 0x41600000
    invoke-virtual {v0, v1}, Landroid/widget/TextView;->setTextSize(F)V
    const/16 v1, 0xa
    invoke-direct {p0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v1
    const/4 v2, 0x0
    invoke-virtual {v0, v2, v1, v2, v2}, Landroid/widget/TextView;->setPadding(IIII)V
    invoke-virtual {p1, v0}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method private mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    .locals 3
    new-instance v0, Landroid/widget/SeekBar;
    invoke-direct {v0, p0}, Landroid/widget/SeekBar;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/SeekBar;->setMax(I)V
    invoke-virtual {v0, p0}, Landroid/widget/SeekBar;->setOnSeekBarChangeListener(Landroid/widget/SeekBar$OnSeekBarChangeListener;)V
    const/4 v1, 0x6
    invoke-direct {p0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v1
    const/4 v2, 0x0
    invoke-virtual {v0, v2, v1, v2, v1}, Landroid/widget/SeekBar;->setPadding(IIII)V
    invoke-virtual {p1, v0}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method private mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    .locals 3
    invoke-direct {p0, p1, p2}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    new-instance v0, Landroid/widget/Spinner;
    invoke-direct {v0, p0}, Landroid/widget/Spinner;-><init>(Landroid/content/Context;)V
    new-instance v1, Landroid/widget/ArrayAdapter;
    const v2, 0x1090009
    invoke-direct {v1, p0, v2, p3}, Landroid/widget/ArrayAdapter;-><init>(Landroid/content/Context;I[Ljava/lang/Object;)V
    invoke-virtual {v0, v1}, Landroid/widget/Spinner;->setAdapter(Landroid/widget/SpinnerAdapter;)V
    invoke-virtual {p1, v0}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method protected onCreate(Landroid/os/Bundle;)V
    .locals 8
    invoke-super {p0, p1}, Landroid/app/Activity;->onCreate(Landroid/os/Bundle;)V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->loadConfig()V

    new-instance v0, Landroid/widget/ScrollView;
    invoke-direct {v0, p0}, Landroid/widget/ScrollView;-><init>(Landroid/content/Context;)V
    const v1, -0xededeb
    invoke-virtual {v0, v1}, Landroid/widget/ScrollView;->setBackgroundColor(I)V

    new-instance v1, Landroid/widget/LinearLayout;
    invoke-direct {v1, p0}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v2, 0x1
    invoke-virtual {v1, v2}, Landroid/widget/LinearLayout;->setOrientation(I)V
    const/16 v2, 0x14
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/16 v3, 0x24
    invoke-direct {p0, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v3
    invoke-virtual {v1, v2, v3, v2, v3}, Landroid/widget/LinearLayout;->setPadding(IIII)V
    invoke-virtual {v0, v1}, Landroid/widget/ScrollView;->addView(Landroid/view/View;)V

    new-instance v4, Landroid/widget/TextView;
    invoke-direct {v4, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    const-string v5, "Frame Generation"
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const/4 v5, -0x1
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v5, 0x41c00000
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextSize(F)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    new-instance v4, Landroid/widget/TextView;
    invoke-direct {v4, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    const-string v5, "SVP-Vulkan GPU MEMC  \u2022  /sdcard/mpv/lsfg.conf"
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const v5, -0x666667
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v5, 0x41400000
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextSize(F)V
    const/16 v5, 0xc
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v6, v6, v6, v5}, Landroid/widget/TextView;->setPadding(IIII)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    const-string v4, "Enable Frame Generation"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;

    const/4 v4, 0x3
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "Auto (Smart Lock)"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "Anime (2D Sharp)"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "Movie (Occlusion Mask)"
    aput-object v7, v5, v6
    const-string v6, "Detection Mode"
    invoke-direct {p0, v1, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spAlgo:Landroid/widget/Spinner;

    new-array v5, v4, [Ljava/lang/String;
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
    invoke-direct {p0, v1, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spFps:Landroid/widget/Spinner;

    const-string v4, "Resolution Scale"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScale:Landroid/widget/TextView;
    const/16 v4, 0x2d
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;

    const-string v4, "FSR 1 Upscaling"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swFsr:Landroid/widget/Switch;

    const-string v4, "FSR Sharpness"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSharp:Landroid/widget/TextView;
    const/16 v4, 0x64
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;

    const-string v4, "Subtitle Shield (Protect Subtitles)"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swSub:Landroid/widget/Switch;

    const-string v4, "Auto-Detect Intro Delay"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvDelay:Landroid/widget/TextView;
    const/16 v4, 0xb4
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;

    const-string v4, "Auto-Detect Scan Window"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScan:Landroid/widget/TextView;
    const/16 v4, 0x28
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;

    const-string v4, "Scene Cut Threshold"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSad:Landroid/widget/TextView;
    const/16 v4, 0x46
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;

    const-string v4, "Motion Smoothing"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSmooth:Landroid/widget/TextView;
    const/16 v4, 0x64
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;

    const-string v4, "Performance Telemetry Log"
    invoke-direct {p0, v1, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swLog:Landroid/widget/Switch;

    new-instance v4, Landroid/widget/Button;
    invoke-direct {v4, p0}, Landroid/widget/Button;-><init>(Landroid/content/Context;)V
    const/16 v5, 0x65
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setId(I)V
    const-string v5, "Save & Apply"
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setText(Ljava/lang/CharSequence;)V
    const v5, -0xbc7701
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setBackgroundColor(I)V
    const/4 v5, -0x1
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setTextColor(I)V
    invoke-virtual {v4, p0}, Landroid/widget/Button;->setOnClickListener(Landroid/view/View$OnClickListener;)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    new-instance v4, Landroid/widget/Button;
    invoke-direct {v4, p0}, Landroid/widget/Button;-><init>(Landroid/content/Context;)V
    const/16 v5, 0x66
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setId(I)V
    const-string v5, "Reset Recommended Defaults"
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setText(Ljava/lang/CharSequence;)V
    invoke-virtual {v4, p0}, Landroid/widget/Button;->setOnClickListener(Landroid/view/View$OnClickListener;)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    new-instance v4, Landroid/widget/Button;
    invoke-direct {v4, p0}, Landroid/widget/Button;-><init>(Landroid/content/Context;)V
    const/16 v5, 0x67
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setId(I)V
    const-string v5, "Close"
    invoke-virtual {v4, v5}, Landroid/widget/Button;->setText(Ljava/lang/CharSequence;)V
    invoke-virtual {v4, p0}, Landroid/widget/Button;->setOnClickListener(Landroid/view/View$OnClickListener;)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    invoke-virtual {p0, v0}, Landroid/app/Activity;->setContentView(Landroid/view/View;)V
    return-void
.end method

.method public onClick(Landroid/view/View;)V
    .locals 2
    invoke-virtual {p1}, Landroid/view/View;->getId()I
    move-result v0
    const/16 v1, 0x65
    if-ne v0, v1, :cond_c2
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    return-void
    :cond_c2
    const/16 v1, 0x66
    if-ne v0, v1, :cond_c3
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->resetDefaults()V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    return-void
    :cond_c3
    invoke-virtual {p0}, Landroid/app/Activity;->finish()V
    return-void
.end method

.method public onProgressChanged(Landroid/widget/SeekBar;IZ)V
    .locals 0
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->updateLabels()V
    return-void
.end method

.method public onStartTrackingTouch(Landroid/widget/SeekBar;)V
    .locals 0
    return-void
.end method

.method public onStopTrackingTouch(Landroid/widget/SeekBar;)V
    .locals 0
    return-void
.end method
"""

fg_dir = os.path.join(W, "smali_classes3/com/svp/mpvfg")
os.makedirs(fg_dir, exist_ok=True)
open(os.path.join(fg_dir, "FgSettingsActivity.smali"), "w", encoding="utf-8").write(SMALI_CODE)

ma_p = os.path.join(W, "smali/app/gyrolet/mpvrx/MainActivity.smali")
ma = open(ma_p, "r", encoding="utf-8").read()
if "FgSettingsActivity;->setHost" not in ma:
    ma = ma.replace(
        ".method public final onCreate(Landroid/os/Bundle;)V\n    .locals 4",
        ".method public final onCreate(Landroid/os/Bundle;)V\n    .locals 4\n    invoke-static {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->setHost(Landroid/app/Activity;)V",
        1
    )
    open(ma_p, "w", encoding="utf-8").write(ma)

so4_p = os.path.join(W, "smali/so4.smali")
so4 = open(so4_p, "r", encoding="utf-8").read()
if "FgSettingsActivity;->openAndPop" not in so4:
    assert "check-cast v23, Lrp7;" in so4, "check-cast v23, Lrp7; not found!"
    so4 = so4.replace(
        "check-cast v23, Lrp7;",
        "check-cast v23, Lrp7;\n    invoke-static/range {v23 .. v23}, Lcom/svp/mpvfg/FgSettingsActivity;->openAndPop(Ljava/util/List;)V",
        1
    )
    open(so4_p, "w", encoding="utf-8").write(so4)
print("[OK] Injected FgSettingsActivity & hooked Settings -> Frame Generation")

# Prevent 64K DEX method limit (65536) in classes.dex by offloading heavy UI libs to smali_classes4
for pkg_rel in ["com/google", "androidx/appcompat", "androidx/recyclerview", "androidx/transition"]:
    src_pkg = os.path.join(W, "smali", pkg_rel)
    dst_pkg = os.path.join(W, "smali_classes4", pkg_rel)
    if os.path.isdir(src_pkg) and not os.path.exists(dst_pkg):
        os.makedirs(os.path.dirname(dst_pkg), exist_ok=True)
        shutil.move(src_pkg, dst_pkg)
        print(f"[INFO] Offloaded smali/{pkg_rel} -> smali_classes4/{pkg_rel} (64K DEX fix)")

print("=== [5/6] Building APK via apktool b & Signing ===")
if os.path.exists(RAW_APK): os.remove(RAW_APK)
run_cmd(["apktool", "b", W, "-o", RAW_APK])

with zipfile.ZipFile(RAW_APK, "r") as z:
    info_avc = z.getinfo("lib/arm64-v8a/libavcodec.so")
    assert info_avc.file_size >= 30 * 1024 * 1024, "libavcodec.so too small!"
    assert "lib/arm64-v8a/libVkLayer_lsfg.so" in z.namelist()
    assert "lib/arm64-v8a/libvkshim.so" in z.namelist()

for p in [OUT_APK, OUT_APK + ".idsig"]:
    if os.path.exists(p): os.remove(p)
run_cmd(["java", "-jar", SIGNER_JAR, "-a", RAW_APK, "-o", OUT_DIR])

print("=== [6/6] Updating Golden Backup ===")
os.makedirs(STABLE_BAK, exist_ok=True)
shutil.copy2(OUT_APK, os.path.join(STABLE_BAK, "mpvFG-final-signed.apk"))
print(f"\n[SUCCESS] mpvFG Final APK Ready!")
print(f"  Package : {NEW_PKG}")
print(f"  App Name: mpvFG")
print(f"  Output  : {OUT_APK}")
