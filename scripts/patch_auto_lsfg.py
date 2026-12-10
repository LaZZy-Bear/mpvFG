import os, re, shutil, subprocess, sys

W          = os.path.expanduser("~/apk_ui_work")
SIGNER_JAR = "/sdcard/lsfg-mpvrx/apk-work/signer.jar"
STABLE_BAK = "/sdcard/lsfg-mpvrx/svp-vulkan-stable-bak"
OUT_DIR    = "/sdcard/Download"
OUT_APK    = os.path.join(OUT_DIR, "mpvFG-final-aligned-debugSigned.apk")
RAW_APK    = os.path.expanduser("~/mpvFG-final.apk")

def run_cmd(cmd):
    res = subprocess.run(cmd, text=True, capture_output=True)
    if res.returncode != 0:
        sys.exit(f"[FAIL] {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")

SMALI_DIR = os.path.join(W, "smali_classes3/com/svp/mpvfg")
os.makedirs(SMALI_DIR, exist_ok=True)
HELPER_PATH = os.path.join(SMALI_DIR, "LsfgAutoInit.smali")

HELPER_SMALI = r"""
.class public final Lcom/svp/mpvfg/LsfgAutoInit;
.super Ljava/lang/Object;

.method public static ensureConfig(Landroid/content/Context;)V
    .locals 6
    .param p0, "ctx"    # Landroid/content/Context;

    :try_start_0
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/lsfg.conf"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v1
    if-eqz v1, :cond_not_exists
    return-void

    :cond_not_exists
    sget v1, Landroid/os/Build$VERSION;->SDK_INT:I
    const/16 v2, 0x1e
    if-lt v1, v2, :cond_perm_ok
    invoke-static {}, Landroid/os/Environment;->isExternalStorageManager()Z
    move-result v1
    if-nez v1, :cond_perm_ok
    return-void

    :cond_perm_ok
    new-instance v1, Ljava/io/File;
    const-string v2, "/sdcard/mpv"
    invoke-direct {v1, v2}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v1}, Ljava/io/File;->exists()Z
    move-result v2
    if-nez v2, :cond_dir_ok
    invoke-virtual {v1}, Ljava/io/File;->mkdirs()Z

    :cond_dir_ok
    const/16 v1, 0x3c
    if-eqz p0, :cond_hz_done

    const-string v2, "display"
    invoke-virtual {p0, v2}, Landroid/content/Context;->getSystemService(Ljava/lang/String;)Ljava/lang/Object;
    move-result-object v2
    instance-of v3, v2, Landroid/hardware/display/DisplayManager;
    if-eqz v3, :cond_hz_done
    check-cast v2, Landroid/hardware/display/DisplayManager;
    const/4 v3, 0x0
    invoke-virtual {v2, v3}, Landroid/hardware/display/DisplayManager;->getDisplay(I)Landroid/view/Display;
    move-result-object v2
    if-eqz v2, :cond_hz_done
    invoke-virtual {v2}, Landroid/view/Display;->getRefreshRate()F
    move-result v2

    const/high16 v3, 0x43040000    # 132.0f
    cmpl-float v3, v2, v3
    if-ltz v3, :cond_chk_120
    const/16 v1, 0x90
    goto :cond_hz_done

    :cond_chk_120
    const/high16 v3, 0x42d20000    # 105.0f
    cmpl-float v3, v2, v3
    if-ltz v3, :cond_chk_90
    const/16 v1, 0x78
    goto :cond_hz_done

    :cond_chk_90
    const/high16 v3, 0x42960000    # 75.0f
    cmpl-float v3, v2, v3
    if-ltz v3, :cond_hz_done
    const/16 v1, 0x5a

    :cond_hz_done
    new-instance v2, Ljava/lang/StringBuilder;
    invoke-direct {v2}, Ljava/lang/StringBuilder;-><init>()V
    const-string v3, "on=1\nmult=2\ntarget=0\nhz="
    invoke-virtual {v2, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v2, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v3, "\nalgo=auto\nauto_delay=30\nauto_scan=15\nfsr=0\nsharp=0\nscale=1.0\nsmooth=1\nsad_cut=0\nsub_shield=1\nlog=0\n"
    invoke-virtual {v2, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v2}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2

    new-instance v3, Ljava/io/FileOutputStream;
    invoke-direct {v3, v0}, Ljava/io/FileOutputStream;-><init>(Ljava/io/File;)V
    const-string v4, "UTF-8"
    invoke-virtual {v2, v4}, Ljava/lang/String;->getBytes(Ljava/lang/String;)[B
    move-result-object v4
    invoke-virtual {v3, v4}, Ljava/io/FileOutputStream;->write([B)V
    invoke-virtual {v3}, Ljava/io/FileOutputStream;->flush()V
    invoke-virtual {v3}, Ljava/io/FileOutputStream;->close()V
    :try_end_0
    .catchall {:try_start_0 .. :try_end_0} :catchall_0

    :catchall_0
    return-void
.end method
""".lstrip()

open(HELPER_PATH, "w").write(HELPER_SMALI)
print("[OK] Wrote LsfgAutoInit.smali")

HOOK = "    invoke-static/range {p0 .. p0}, Lcom/svp/mpvfg/LsfgAutoInit;->ensureConfig(Landroid/content/Context;)V\n"

# 1. Hook MainActivity.onResume()
main_p = os.path.join(W, "smali/app/gyrolet/mpvrx/MainActivity.smali")
main_txt = open(main_p).read()
if "LsfgAutoInit;->ensureConfig" not in main_txt:
    pat = r'(\.method public final onResume\(\)V\s+\.locals \d+\s+(?:\.line \d+\s+)?invoke-super \{p0\}, Lpx;->onResume\(\)V\n)'
    new_txt, n = re.subn(pat, r'\g<1>' + HOOK, main_txt, count=1)
    assert n == 1, "Failed to hook MainActivity.onResume()"
    open(main_p, "w").write(new_txt)
    print("[OK] Hooked MainActivity.onResume()")
else:
    print("[SKIP] MainActivity already hooked")

# 2. Hook PlayerActivity.onCreate()
play_p = os.path.join(W, "smali/app/gyrolet/mpvrx/ui/player/PlayerActivity.smali")
play_txt = open(play_p).read()
if "LsfgAutoInit;->ensureConfig" not in play_txt:
    pat = r'(\.method public final onCreate\(Landroid/os/Bundle;\)V\s+\.locals \d+\s+(?:\.line \d+\s+)?move-object/from16 v0, p0\n)'
    new_txt, n = re.subn(pat, r'\g<1>' + HOOK, play_txt, count=1)
    assert n == 1, "Failed to hook PlayerActivity.onCreate()"
    open(play_p, "w").write(new_txt)
    print("[OK] Hooked PlayerActivity.onCreate()")
else:
    print("[SKIP] PlayerActivity already hooked")

# 3. Build & Sign
if os.path.exists(RAW_APK): os.remove(RAW_APK)
run_cmd(["apktool", "b", W, "-o", RAW_APK])

for p in [OUT_APK, OUT_APK + ".idsig"]:
    if os.path.exists(p): os.remove(p)
run_cmd(["java", "-jar", SIGNER_JAR, "-a", RAW_APK, "-o", OUT_DIR])

os.makedirs(STABLE_BAK, exist_ok=True)
shutil.copy2(OUT_APK, os.path.join(STABLE_BAK, "mpvFG-final-signed.apk"))
print(f"[SUCCESS] Auto-Init Ready -> {OUT_APK}")
