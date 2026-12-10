# mpvFG (SVP-Vulkan MEMC + True 10-bit P010 Mod)

A custom Android video player mod based on **mpvRx** and **mpv**, featuring a native **SVP-Vulkan GPU Frame Generation (MEMC)** engine and a **Native Hardware 10-bit (`P010`) Pipeline Fix**.

---

## Key Features

- **SVP-Vulkan GPU Frame Generation (Eco-FP16):** Custom Vulkan Compute MEMC engine with FP16 shaders, Global Camera Pan compensation, Smart Sparse L0 foreground refinement, and **Subtitle Shield**.
- **One-Shot Auto-Detect (`algo=auto`):** Skips intros, samples L0 frames for film grain / 12fps anime cadence, and permanently locks the optimal mode (`anime` or `movie`) with 0% ongoing classifier overhead.
- **Native Hardware 10-bit (`P010`) Decoding:** Fixes the `COLOR_FormatYUVP010` (`0x36`) to `AV_PIX_FMT_P010LE` (`0x9e`) mapping in `libavcodec.so` so Android MediaCodec outputs true 10-bit `P010` buffers directly into `libplacebo` over Vulkan.
- **Native 10-bit Passthrough:** When Frame Generation is disabled (`on=0`), the Vulkan layer bypasses swapchain interception completely to preserve native 10-bit output.
- **1-Tap Dual Editable Profiles:** Switch between **Frame Gen (8-bit)** and **True 10-bit (Cinema)** from **Settings -> Frame Generation**, backed by two user-editable profile files.
- **In-App Settings & Config Editor:** Native Material 3 settings UI with separate **Multiplier (2x-5x)** and **Target FPS (Off / 60 / 90 / 120)** controls, automatic refresh-rate detection (`60 / 90 / 120 / 144 Hz`), and a built-in dark monospace editor for `/sdcard/mpv/lsfg.conf`.

---

## Configuration & Dual Profiles

On first launch (after granting storage permission), **mpvFG** automatically initializes `/sdcard/mpv/lsfg.conf` using your display's native refresh rate.

### 1-Tap Profile Switching (`Settings -> Frame Generation`)
Instead of overwriting your personal `mpv.conf`, **mpvFG** creates two separate profile files inside `/sdcard/mpv/` on first use and never overwrites your custom edits afterward:

| Profile File | Mode | Key Settings |
|---|---|---|
| `/sdcard/mpv/mpvfg_profile_fg.conf` | **Frame Gen (8-bit)** (`on=1`) | `vo=gpu-next`, `gpu-api=vulkan`, `hwdec=mediacodec-copy`, `video-sync=audio`, `interpolation=no`, `dither=fruit`, `dither-depth=8`, `temporal-dither=no` |
| `/sdcard/mpv/mpvfg_profile_10.conf` | **True 10-bit Cinema** (`on=0`) | `vo=gpu-next`, `gpu-api=vulkan`, `hwdec=mediacodec-copy`, `fbo-format=rgba16hf`, `target-colorspace-hint=yes`, `dither=fruit`, `dither-depth=10`, `temporal-dither=yes` |

Tapping a profile button in the UI simply toggles `#` in front of the `include=` lines inside `mpv.conf`:

```ini
# Frame Gen active:
include=/sdcard/mpv/mpvfg_profile_fg.conf
# include=/sdcard/mpv/mpvfg_profile_10.conf
```

### Why `hwdec=mediacodec-copy` is Required on Vulkan
On Android `mpv`, zero-copy `hwdec=mediacodec` relies on OpenGL ES `SurfaceTexture` and does not bind directly to the `gpu-api=vulkan` (`androidvk`) pipeline, causing playback to fall back to CPU software decoding (`Decoder: no`). Using `hwdec=mediacodec-copy` with the patched `libavcodec.so` enables true hardware-decoded **10-bit `P010`** frames directly into Vulkan (`libplacebo`) in both profiles.

### Recommended Base `mpv.conf`
See [`assets/mpv.conf.example`](assets/mpv.conf.example) for a clean starting configuration.

---

## Compatibility & Notes
- Built with **16 KB page alignment** (`-Wl,-z,max-page-size=16384`) and clean ELF headers (`DT_RUNPATH` stripped) for Android 15/16 compatibility.
- **Performance Tip:** On mid-range/flagship mobile GPUs (e.g., Mali-G615), **60-90 FPS** is the sweet spot for high-resolution playback with shaders and Subtitle Shield enabled. Match your device's per-app refresh rate to your target Hz (e.g., 120Hz) to prevent frame-pacing artifacts.

---

## Credits
- **Mod & SVP-Vulkan Engine:** [LaZZyBear](https://github.com/LaZZy-Bear)
- **Upstream Player:** [mpvRx](https://github.com/riteshpandit) & [mpv](https://mpv.io/)
