# mpvFG (MEMC-Vulkan Frame Generation + True 10-bit P010 Mod)

A custom Android video player mod based on **mpvRx** and **mpv**, featuring an independent **MEMC-Vulkan GPU Frame Generation** engine and a **Native Hardware 10-bit (`P010`) Pipeline Fix**.

---

## Key Features

- **Dual MEMC Quality Modes (`quality=0/1`):**
  - **Eco (`quality=0`):** Fast L3 -> L2 hierarchical block matching paired with **5-Tap L0 Micro-Patch & 4-Neighbor Edge-Snap** refinement (~2 ms/frame on Mali-G615) for sharp object boundaries at minimal GPU load.
  - **Ultra (`quality=1`):** Full 3-level **L3 -> L2 -> L1 (100%)** motion estimation with 4x finer vector & occlusion grids.
- **Strong Photometric Artifact Masking:** Per-pixel color consistency fallback in Movie mode prevents broken lines and datamosh artifacts during fast motion or occlusions.
- **3-Mode Subtitle Shield (`sub_shield=0/1/2`):** Choose between **Off**, **Bottom Only (Subtitles)**, or **Full Screen (UI + Subs)** directly from Settings.
- **One-Shot Auto-Detect (`algo=auto`):** Skips intros, samples L0 frames for film grain / 12fps anime cadence, and permanently locks the optimal mode (`anime` or `movie`) with 0% ongoing classifier overhead.
- **Native Hardware 10-bit (`P010`) Decoding:** Fixes the swapped `COLOR_FormatYUVP010` (`0x36`) to `AV_PIX_FMT_P010LE` (`0x9e`) mapping in `libavcodec.so` so Android MediaCodec outputs true 10-bit `P010` frames directly into `libplacebo` over Vulkan.
- **Native 10-bit Passthrough:** When Frame Generation is disabled (`on=0`), the Vulkan layer completely bypasses swapchain interception to preserve native 10-bit output.
- **1-Tap Dual Editable Profiles:** Switch between **Frame Gen (8-bit)** and **True 10-bit (Cinema)** from **Settings -> Frame Generation**, backed by two user-editable profile files.
- **In-App Settings & Config Editor:** Native Material 3 settings UI with **MEMC Quality**, **Subtitle Shield (3-mode)**, **Multiplier (2x-5x)**, **Target FPS (Off / 60 / 90 / 120)**, automatic display refresh-rate detection (`60 / 90 / 120 / 144 Hz`), and a built-in dark monospace editor for `/sdcard/mpv/mpvfg.conf`.

---

## Configuration & Dual Profiles

On first launch (after granting storage permission), **mpvFG** automatically creates `/sdcard/mpv/mpvfg.conf` using your display's native refresh rate. Runtime logs (when `log=1`) are written to `/sdcard/mpv/mpvfg_log.txt`.

### 1-Tap Profile Switching (`Settings -> Frame Generation`)
Instead of overwriting your personal `mpv.conf`, **mpvFG** generates two separate profile files inside `/sdcard/mpv/` on first use and preserves any manual edits you make afterward:

| Profile File | Mode | Key Settings |
|---|---|---|
| `/sdcard/mpv/mpvfg_profile_fg.conf` | **Frame Gen (8-bit)** (`on=1`) | `vo=gpu-next`, `gpu-api=vulkan`, `hwdec=mediacodec-copy`, `video-sync=audio`, `interpolation=no`, `dither=fruit`, `dither-depth=8`, `temporal-dither=no` |
| `/sdcard/mpv/mpvfg_profile_10.conf` | **True 10-bit Cinema** (`on=0`) | `vo=gpu-next`, `gpu-api=vulkan`, `hwdec=mediacodec-copy`, `fbo-format=rgba16hf`, `target-colorspace-hint=yes`, `dither=fruit`, `dither-depth=10`, `temporal-dither=yes` |

Tapping a profile button in the UI toggles `#` in front of the `include=` lines inside `/sdcard/mpv/mpv.conf`:

```ini
# Frame Gen active:
include=/sdcard/mpv/mpvfg_profile_fg.conf
# include=/sdcard/mpv/mpvfg_profile_10.conf
```

### Why `hwdec=mediacodec-copy` is Required on Vulkan
On Android `mpv`, zero-copy `hwdec=mediacodec` is tied to OpenGL ES `SurfaceTexture` and cannot bind directly to `gpu-api=vulkan` (`androidvk`), which causes playback to fall back to CPU software decoding (`Decoder: no`). Pairing `hwdec=mediacodec-copy` with the patched `libavcodec.so` unlocks native hardware-decoded **10-bit `P010`** frames directly into Vulkan (`libplacebo`) in both profiles.

### Recommended Base `mpv.conf`
See [`assets/mpv.conf.example`](assets/mpv.conf.example) for a clean starting configuration.

---

## Compatibility & Performance Notes
- Built with **16 KB page alignment** (`-Wl,-z,max-page-size=16384`) and clean ELF headers (`DT_RUNPATH` stripped) for Android 15/16 compatibility.
- **Performance Tip:** On mid-range and flagship mobile GPUs (e.g., Mali-G615), **60-90 FPS** is the sweet spot for high-resolution playback with shaders and Subtitle Shield enabled. Set your device's per-app refresh rate to match your configured `hz=` value (e.g., 120Hz) to avoid frame-pacing artifacts.

---

## Naming & Disclaimer
- **Independent MEMC Engine:** The **MEMC-Vulkan** shaders and C engine in this repository are written from scratch using standard motion-estimation and motion-compensation techniques. This project is **not affiliated with** SmoothVideo Project (SVP) or Lossless Scaling, and contains **no proprietary binaries** (no `Lossless.dll` or closed-source third-party libraries).
- **Legacy Internal Names (`svp` / `lsfg`):** Some internal filenames, symbols, and the Android package ID (`com.svp.mpvfg`, `libVkLayer_lsfg.so`, `svp_*.comp`) retain their early development names to preserve Vulkan layer loader compatibility and allow seamless in-place APK upgrades for existing users.

---

## Credits & License
- **Mod & MEMC-Vulkan Engine:** [LaZZyBear](https://github.com/LaZZy-Bear)
- **Upstream Player:** [mpvRx](https://github.com/riteshpandit) & [mpv](https://mpv.io/) (GPL)
- **Vulkan Layer Scaffolding:** Initial Vulkan layer structure based on **lsfg-vk** (MIT License). All frame-generation shaders and the **MEMC-Vulkan** compute engine in this repository are independently implemented from scratch.
- **License Notes:** Upstream GPL/LGPL components (`mpvRx`, `mpv`, `FFmpeg`) remain under their respective open-source licenses, and original MIT license attribution is retained for the `lsfg-vk` layer scaffolding.
