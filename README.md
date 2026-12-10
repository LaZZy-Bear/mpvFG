# mpvFG (SVP-Vulkan GPU MEMC + Native 10-bit Mod)

An experimental Android mod based on **mpvRx** & **mpv**, featuring a custom **SVP-Vulkan GPU Frame Generation** layer and a **Native 10-bit (`p010`)** playback pipeline fix.

> **Status:** Experimental Beta — Tested primarily on MediaTek Dimensity / ARM Mali-G615 (Android 16, 16 KB page size). Feedback on Adreno (Snapdragon) and Xclipse (Exynos) devices is welcome!

## ✨ Key Features
- **SVP-Vulkan GPU Frame Generation (`libVkLayer_lsfg`):** Custom Vulkan Compute MEMC engine with built-in FSR 1 & Subtitle Shield (no external `Lossless.dll` or `FSR.glsl` required).
- **Smart Sparse L0 Foreground Refinement:** Adaptive 5-tap full-resolution L0 micro-patch & sparse diamond refinement on fast-moving, high-detail foreground boundaries — eliminates blocky 8×8 edge artifacts while keeping native 24fps playback rock-solid.
- **Eco-FP16 Optimization:** Ultra-low GPU overhead (~2.0–3.7 ms/frame on Mali-G615 at 120Hz) with Early-Out static block skipping.
- **One-Shot Auto-Detect (Anime / Movie):** Samples true L0 frames to detect film grain & 12fps anime cadence, then locks the winning mode to eliminate mid-playback flickering and drop analysis overhead to 0%.
- **Native 10-bit (`p010`) Pipeline Fix:** Preserves true 10-bit video output instead of downconverting to 8-bit.
- **Material 3 Frame Generation Settings UI:** Configure multiplier, target FPS, algorithm, and display refresh rate directly inside **Settings → Frame Generation**.
- **Plug-and-Play Auto-Init:** Automatically creates `/sdcard/mpv/lsfg.conf` on first launch (after storage permission is granted) and auto-detects your screen's refresh rate.
- **Android 15/16 Ready:** Built with 16 KB ELF page alignment and cleaned `DT_RUNPATH`.

## 📱 Installation & Setup
1. Download the latest APK from the **[Releases](../../releases)** page (requires `arm64-v8a` & Vulkan 1.2+).
2. Open **mpvFG** and grant **All Files Access** permission.
3. **Enable Vulkan & HW+ (`mediacodec-copy`):** Make sure **Vulkan** rendering is enabled and hardware decoding uses **`mediacodec-copy`** (required for both the SVP-Vulkan layer and true 10-bit `p010` output).
4. **Match Display Refresh Rate:** Allow **mpvFG** to run at your screen's full refresh rate (e.g., 120Hz) in your phone's system settings, and verify that `Display Refresh Rate (Hz)` in **Settings → Frame Generation** matches your actual display rate.

## ⚙️ Recommended `mpv.conf`
Place this in `/sdcard/mpv/mpv.conf` (or copy from `assets/mpv.conf.example`):

```ini
# Required for SVP-Vulkan Frame Generation & Native 10-bit (p010)
vo=gpu-next
gpu-api=vulkan
hwdec=mediacodec-copy
hwdec-codecs=all
video-sync=audio
interpolation=no

# Scaling, Static Dithering & Debanding
scale=ewa_lanczossharp
dscale=mitchell
cscale=mitchell
dither=yes
dither-depth=8
dither-size-fruit=8
temporal-dither=no
deband=yes
deband-iterations=1
deband-threshold=35
deband-range=16
hdr-compute-peak=yes

# Optional visual tuning (adjust to taste)
contrast=3
saturation=5
sharpen=0.15
```

> **Note on FSR / Shaders:** FSR 1 is already compiled into the SVP-Vulkan layer — you do **not** need to load `FSR.glsl` in `mpv.conf`. If you want to use custom mpv shaders (like Anime4K), turn off `FSR` (`fsr=0`) in **Settings → Frame Generation** to avoid double sharpening and extra GPU load.

## 📂 Repository Structure
- `engine/lsfg-layer/` — SVP-Vulkan Compute MEMC layer (C & GLSL compute shaders)
- `engine/vkshim/` — Vulkan loader shim (`libvkshim`)
- `android/smali/com/svp/mpvfg/` — Native Material 3 Settings UI & `LsfgAutoInit`
- `scripts/` — Build & APK patching automation scripts
- `assets/` — App icon and example `lsfg.conf` / `mpv.conf`

## 🙏 Credits & License
- **Mod & SVP-Vulkan Engine:** [LaZZyBear](https://github.com/LaZZy-Bear)
- **Original App:** [mpvRx](https://github.com/Riteshp2001/mpvRx) by **Ritesh Pandit**
- **Core Media Engine:** [mpv](https://mpv.io/) & [FFmpeg](https://ffmpeg.org/)
- Licensed under **GPL-3.0** in compliance with upstream open-source projects.
