import glob, os, re, shutil, subprocess, sys

W          = os.path.expanduser("~/apk_ui_work")
ICON_SRC   = "/sdcard/Download/icon.png"
APK_WORK   = "/sdcard/lsfg-mpvrx/apk-work"
SIGNER_JAR = os.path.join(APK_WORK, "signer.jar")
STABLE_BAK = "/sdcard/lsfg-mpvrx/svp-vulkan-stable-bak"
OUT_DIR    = "/sdcard/Download"
OUT_APK    = os.path.join(OUT_DIR, "mpvFG-final-aligned-debugSigned.apk")
RAW_APK    = os.path.expanduser("~/mpvFG-final.apk")

def run_cmd(cmd, cwd=None):
    res = subprocess.run(cmd, cwd=cwd, text=True, capture_output=True)
    if res.returncode != 0:
        sys.exit(f"[FAIL] {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")
    return res.stdout

assert os.path.isdir(W), f"Missing {W}"
assert os.path.isfile(ICON_SRC), f"Missing {ICON_SRC}"

print("=== [1/4] Replacing ALL Launcher Icons (Adaptive + Raster) ===")
nodpi = os.path.join(W, "res", "drawable-nodpi")
os.makedirs(nodpi, exist_ok=True)
fg_png = os.path.join(nodpi, "ic_mpvfg_fg.png")
run_cmd([
    "ffmpeg", "-y", "-i", ICON_SRC,
    "-vf", "scale=288:288:force_original_aspect_ratio=decrease:flags=lanczos,pad=432:432:(ow-iw)/2:(oh-ih)/2:color=0x00000000",
    fg_png
])

# 1a. Replace every adaptive-icon XML in res/mipmap-anydpi/ic_launcher*.xml
ADAPTIVE_XML = """<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@color/ic_mpvfg_bg" />
    <foreground android:drawable="@drawable/ic_mpvfg_fg" />
</adaptive-icon>
"""
anydpi_cnt = 0
for p in glob.glob(os.path.join(W, "res/mipmap-anydpi*/ic_launcher*.xml")):
    open(p, "w").write(ADAPTIVE_XML)
    anydpi_cnt += 1

# 1b. Replace every raster ic_launcher* in res/mipmap-*/
SIZES = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
cache_png = {}
for dpi, sz in SIZES.items():
    tmp_p = os.path.join(W, f"_tmp_icon_{dpi}.png")
    run_cmd(["ffmpeg", "-y", "-i", ICON_SRC, "-vf", f"scale={sz}:{sz}:flags=lanczos", tmp_p])
    cache_png[dpi] = tmp_p

raster_cnt = 0
for dpi, sz in SIZES.items():
    for d in glob.glob(os.path.join(W, f"res/mipmap-{dpi}*")):
        for p in glob.glob(os.path.join(d, "ic_launcher*")):
            if p.endswith(".xml"): continue
            base, ext = os.path.splitext(p)
            if ext.lower() == ".webp":
                os.remove(p)
                shutil.copy2(cache_png[dpi], base + ".png")
            else:
                shutil.copy2(cache_png[dpi], p)
            raster_cnt += 1
for tmp_p in cache_png.values():
    if os.path.exists(tmp_p): os.remove(tmp_p)

# 1c. Replace Splash & Logo drawables with crisp PNG (safe for both Compose painterResource & SplashScreen)
DRAWABLE_REPLACE = [
    "ic_splash_logo",
    "ic_splash_classic_inset",
    "ic_splash_solid_purple_animated",
    "ic_splash_purple_animated",
    "ic_splash_black_animated",
    "ic_splash_white_animated",
    "ic_splash_solid_purple_foreground",
    "ic_splash_purple_foreground",
    "ic_launcher_solid_purple_foreground",
    "ic_launcher_purple_foreground",
    "ic_launcher_black_foreground",
    "ic_launcher_classic_foreground",
    "ic_launcher_white_foreground",
]
drw_cnt = 0
for name in DRAWABLE_REPLACE:
    old_xml = os.path.join(W, "res/drawable", name + ".xml")
    if os.path.isfile(old_xml):
        os.remove(old_xml)
        shutil.copy2(fg_png, os.path.join(nodpi, name + ".png"))
        drw_cnt += 1

print(f"[OK] Replaced {anydpi_cnt} adaptive XMLs, {raster_cnt} raster icons, {drw_cnt} splash/logo drawables")

print("=== [2/4] Updating About Screen Texts & GitHub Link (Keeping Original Layout) ===")
REPLACEMENTS = {
    "ui_by_ritesh_pandit": "Mod by LaZZyBear (Based on mpvRx by Ritesh Pandit)",
    "github_repo_url": "https://github.com/LaZZy-Bear",
    "ui_if_you_enjoy_mpvrx_consider_supporting_its_development_every_bit":
        "SVP-Vulkan GPU Frame Generation &amp; Native 10-bit (p010) Pipeline Mod by LaZZyBear. Based on mpvRx &amp; mpv.",
    "pref_about_summary": "LaZZyBear • SVP-Vulkan &amp; 10-bit Mod",
}

for sp in glob.glob(os.path.join(W, "res/values*/strings.xml")):
    st = open(sp, errors="ignore").read()
    changed = False
    for k, v in REPLACEMENTS.items():
        pat = rf'(<string name="{k}">)[^<]*(</string>)'
        new_st, n = re.subn(pat, rf'\g<1>{v}\g<2>', st)
        if n > 0:
            st = new_st
            changed = True
    if changed:
        open(sp, "w").write(st)

z_path = os.path.join(W, "smali/z.smali")
zt = open(z_path).read()
if 'const-string v' in zt and '"3.3.0"' in zt:
    zt = zt.replace('"3.3.0"', '"3.3.0 • SVP-Vulkan + 10-bit"')
    open(z_path, "w").write(zt)
print("[OK] Updated About strings, version tag & GitHub link -> LaZZyBear")

print("=== [3/4] Building APK via apktool b & Signing ===")
if os.path.exists(RAW_APK): os.remove(RAW_APK)
run_cmd(["apktool", "b", W, "-o", RAW_APK])

for p in [OUT_APK, OUT_APK + ".idsig"]:
    if os.path.exists(p): os.remove(p)
run_cmd(["java", "-jar", SIGNER_JAR, "-a", RAW_APK, "-o", OUT_DIR])

print("=== [4/4] Updating Golden Backup ===")
os.makedirs(STABLE_BAK, exist_ok=True)
shutil.copy2(OUT_APK, os.path.join(STABLE_BAK, "mpvFG-final-signed.apk"))
print(f"\n[SUCCESS] mpvFG Complete! Signed APK -> {OUT_APK}")
