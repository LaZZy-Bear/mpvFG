import os, re, shutil, struct, subprocess, sys

REPO       = os.path.expanduser("~/mpvFG-repo")
LAYER_DIR  = os.path.join(REPO, "engine/lsfg-layer")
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

# 1. Clean lsfg_hotconf.h
hc_p = os.path.join(LAYER_DIR, "lsfg_hotconf.h")
hc = open(hc_p).read()
hc = re.sub(r'^[ \t]*if \(sscanf\(line, "flow=%d".*\n', '', hc, flags=re.M)
old_reload = (
    '    VLOG("Reloaded lsfg.conf -> on=%d, algo=%s(delay=%ds,scan=%ds), sad_cut=%d, smooth=%d, fsr=%d, sharp=%d%%, sub_shield=%d, scale=%d%%, hz=%d",\n'
    '         atomic_load(&g_on), (al_ == 2 ? "auto" : (al_ ? "movie" : "anime")),\n'
    '         atomic_load(&g_auto_delay), atomic_load(&g_auto_scan),\n'
    '         atomic_load(&g_sad_cut), atomic_load(&g_smooth),\n'
    '         atomic_load(&g_fsr), atomic_load(&g_sharp), atomic_load(&g_sub_shield), atomic_load(&g_scale), atomic_load(&g_hz));'
)
new_reload = (
    '    VLOG("Loaded lsfg.conf -> on=%d, mult=%d, target=%d, hz=%d, algo=%s(delay=%ds,scan=%ds), sad_cut=%d, smooth=%d, fsr=%d, sharp=%d%%, sub_shield=%d, scale=%d%%",\n'
    '         atomic_load(&g_on), atomic_load(&g_mult), atomic_load(&g_target), atomic_load(&g_hz),\n'
    '         (al_ == 2 ? "auto" : (al_ ? "movie" : "anime")),\n'
    '         atomic_load(&g_auto_delay), atomic_load(&g_auto_scan),\n'
    '         atomic_load(&g_sad_cut), atomic_load(&g_smooth),\n'
    '         atomic_load(&g_fsr), atomic_load(&g_sharp), atomic_load(&g_sub_shield), atomic_load(&g_scale));'
)
if old_reload in hc:
    hc = hc.replace(old_reload, new_reload, 1)
open(hc_p, "w").write(hc)
print("[OK] Cleaned lsfg_hotconf.h")

# 2. Clean vk_layer_lsfg.c
vk_p = os.path.join(LAYER_DIR, "vk_layer_lsfg.c")
vk = open(vk_p).read()

# 2a. Load lsfg.conf inside ensure_settings() BEFORE logging init settings (and drop flow)
old_init = (
    '    VLOG("init settings: on=%d, mult=%d, target=%d, flow=%d%%",\n'
    '         atomic_load(&g_on), atomic_load(&g_mult), atomic_load(&g_target), atomic_load(&g_flow));'
)
new_init = (
    '    lsfg_poll_conf();\n'
    '    VLOG("init settings: on=%d, mult=%d, target=%d, hz=%d, scale=%d%%",\n'
    '         atomic_load(&g_on), atomic_load(&g_mult), atomic_load(&g_target), atomic_load(&g_hz), atomic_load(&g_scale));'
)
if old_init in vk:
    vk = vk.replace(old_init, new_init, 1)

# 2b. Remove obsolete "Loaded 0 shaders from SVP-Vulkan-Builtin"
vk = re.sub(r'^[ \t]*VLOG\("Loaded %d shaders from %s", G\.mods\.n, dll\);\n', '', vk, flags=re.M)

# 2c. Update "LSFG+FSR ready" -> "SVP-Vulkan ready" (drop flow)
old_ready = (
    '    VLOG("LSFG+FSR ready: Screen %ux%u -> Chain %ux%u (scale=%d%%, flow=%d%%, fsr=%d, sharp=%d%%, sub_shield=%d)",\n'
    '         ext.width, ext.height, proc_ext.width, proc_ext.height, scale_pct, flow,\n'
    '         atomic_load(&g_fsr), atomic_load(&g_sharp), atomic_load(&g_sub_shield));'
)
new_ready = (
    '    VLOG("SVP-Vulkan ready: Screen %ux%u -> L0 %ux%u (scale=%d%%, fsr=%d, sharp=%d%%, sub_shield=%d)",\n'
    '         ext.width, ext.height, proc_ext.width, proc_ext.height, scale_pct,\n'
    '         atomic_load(&g_fsr), atomic_load(&g_sharp), atomic_load(&g_sub_shield));'
)
if old_ready in vk:
    vk = vk.replace(old_ready, new_ready, 1)

open(vk_p, "w").write(vk)
print("[OK] Cleaned vk_layer_lsfg.c")

# 3. Clean svp/svp_chain.c
sc_p = os.path.join(LAYER_DIR, "svp/svp_chain.c")
sc = open(sc_p).read()
sc = sc.replace('"Temp=%.1fC (Batt_W hidden by OS)"', '"Temp=%.1fC"')
sc = sc.replace(
    '"[SVP-VK] Phase 5 Eco-FP16 + GPU Telemetry ready (hwTimer=%d, period=%.2fns): L0=%ux%u, MV_8x8=%ux%u"',
    '"[SVP-VK] mpvFG Smart-L0 + Eco-FP16 ready (hwTimer=%d, period=%.2fns): L0=%ux%u, MV_8x8=%ux%u"'
)
open(sc_p, "w").write(sc)
print("[OK] Cleaned svp/svp_chain.c")

# 4. Rebuild libVkLayer_lsfg.so & strip DT_RUNPATH
run_cmd(["ninja", "-C", BUILD_DIR])
so_path = os.path.join(BUILD_DIR, "libVkLayer_lsfg.so")
assert os.path.isfile(so_path), f"Missing {so_path}"

def strip_runpath_elf64(path):
    buf = bytearray(open(path, "rb").read())
    e_phoff = struct.unpack_from("<Q", buf, 32)[0]
    e_phentsize, e_phnum = struct.unpack_from("<HH", buf, 54)
    removed = 0
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        if struct.unpack_from("<I", buf, off)[0] == 2:  # PT_DYNAMIC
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
    open(path, "wb").write(buf)
    return removed

rem = strip_runpath_elf64(so_path)
print(f"[OK] Rebuilt libVkLayer_lsfg.so ({os.path.getsize(so_path)} bytes, stripped {rem} RUNPATH)")

# 5. Inject into APK, build & sign
shutil.copy2(so_path, os.path.join(APK_WORK_W, "lib/arm64-v8a/libVkLayer_lsfg.so"))
if os.path.exists(RAW_APK): os.remove(RAW_APK)
run_cmd(["apktool", "b", APK_WORK_W, "-o", RAW_APK])

for p in [OUT_APK, OUT_APK + ".idsig"]:
    if os.path.exists(p): os.remove(p)
run_cmd(["java", "-jar", SIGNER_JAR, "-a", RAW_APK, "-o", OUT_DIR])

os.makedirs(STABLE_BAK, exist_ok=True)
shutil.copy2(OUT_APK, os.path.join(STABLE_BAK, "mpvFG-final-signed.apk"))
print(f"\n[SUCCESS] Clean-Log APK ready -> {OUT_APK}")
