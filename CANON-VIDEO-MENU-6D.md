# Canon-style Video OS — EOS 6D port (firmware 1.1.6)

**Status:** first 6D build of the 70D Video OS branch. Core, modules and
LVGL host test compile and pass. **Not yet tested on a physical EOS 6D.**
Treat every camera-side claim below as pending until it is.

Branch: `video-os-6d`, forked from `video-os-canon-menu` at `481e7a3a2`.
The 6D is Magic Lantern platform `6D.116` (DIGIC 5+, 720 × 480 main LCD,
**no touchscreen**). The official ML reference is the 2025-06-20
`magiclantern.2025-06-20.6D.116.zip` dev build.

## What the 6D port changes

| Area | 6D change |
|---|---|
| Native top HUD | The 70D-specific `videoos_hud_70d.c/.h` and `FEATURE_VIDEOOS_HUD_70D` were renamed to the camera-neutral `videoos_hud_native.c/.h` and `FEATURE_VIDEOOS_HUD_NATIVE`. Both 70D.112 and 6D.116 enable it. The strip itself (L/R VU, STBY/REC + `HH:MM:SS`, RAW, EFIC °C, MLV Lite write rate) is unchanged. |
| Raster readout | The canon menu clamps the derived 3:2 height to the camera's 1080p 3×3 movie readout: **1832 × 1222 on 70D**, **1824 × 1216 on 6D**. The 6D raster is applied at menu build and recomputed whenever aspect/quality changes. |
| Help text | Removed 70D-only wording from the shared help strings (and the Japanese translation keys). |
| Navigation | The 6D has no touchscreen. The same menu renderer keys come from the 6D four-way controller / Quick Control Dial, SET, and Q. `Q` at Video OS level hands over to ML's simplified LVGL menu (`Expo`), as on the 70D. The 70D touch gear/top-right-X affordances do not apply and are not advertised for 6D. |
| RAW defaults | `ML/SETTINGS/mlv_lite.cfg` sets `raw.video.enabled=1`, `raw.aspect.ratio=12` (3:2), `raw.preview=1` (Real-time), `raw.output_format=3` (14-bit lossless). `raw.res_x_fine` stays 0; `mlv_lite` clamps 1920 to `max_res_x=1824`. |

The port is a runtime check, not a second module binary: `lvgl_ui.mo` remains
one camera-independent build and uses `is_camera("6D", "1.1.6")`.

## Shared Video OS features on the 6D

- Seven-tab Canon-style LVGL menu: Exposure, Look, Recording / Media Setup,
  Audio, Screen, Media & Playback, My Menu.
- Real writes for RAW video enable, Aspect ratio, Data format, Preview,
  frame-rate (`PROP_VIDEO_MODE` 24p/30p), Screen → Overlays / Scopes,
  cropmarks, REC/STBY notify, shutter fine-tuning, SD Frequency / Access
  Mode and language.
- Premiere-style transparent vectorscope and the five Video OS cropmarks
  (Academy, Cinemascope, Square, Vertical, Widescreen).
- Always-on native top HUD in Movie LiveView.
- mlv_lite's Video OS behaviour: Real-time preview is not swapped for ML's
  slow Framing preview on a half-shutter press (same change as 70D), and it
  publishes its write-speed estimate to the HUD.

## Known limits / not in this port

- **Not camera-tested.** Boot, module loading, HUD drawing, the 6D button
  map, RAW recording, and all writes still need a physical 6D test.
- Same mock/presentation rows as the 70D branch: Exposure, Look, Audio,
  Media & Playback and Movie Tools rows outside the wired controls above
  are **not** camera settings. Use the stock simplified ML menu via Back/Q.
- Levas's 2019 `crop_rec_4k` 6D experiments (high-resolution crop presets,
  custom crop_rec) are a different, older branch and are **not** merged.
  This tree carries ML's current `crop_rec` 6D basic preset only.
- No touchscreen or on-screen gear; that part of the R5 C-style HUD was never
  implemented on the 70D either. The stock ML bottom bar remains.
- The 70D cropmark refresh bug is unresolved; whether it exists on 6D is
  unknown.
- 25p: the menu exposes 24p/30p as on the 70D. If the 6D is set to PAL 25p,
  the row shows 25p from `video_mode_fps` but the picker still offers
  24p/30p.
- HDMI/monitor scaling and all SD-card write-speed claims are unverified on
  the 6D.

## Build

```sh
cd modules/lvgl_ui && ./fetch_lvgl.sh && cd ../..
make -C platform/6D.116 -j8
make -C modules -j8
make -C modules/lvgl_ui -j8
make -C platform/6D.116 build/magiclantern.zip -j8
make -C modules/lvgl_ui/host_test -j8
./modules/lvgl_ui/host_test/build/host_test out-70d
HOST_6D=1 ./modules/lvgl_ui/host_test/build/host_test out-6d
```

The host test renders every screen and asserts the settings writes. The
6D run prints `canon raster readout: 1824 × 1216 (6D)` and `PASS`; the
default run prints `1832 × 1222 (70D)` and `PASS`. That is a rendering and
logic test only: it does not prove DryOS/module loading or LiveView on the
camera.

## Artifacts on the card

`autoexec.bin` and `ML/modules/6D_116.sym` must come from the same build
(module.c checks the build stamp). `lvgl_ui.mo` goes in `ML/modules/` and is
enabled by an empty `ML/SETTINGS/lvgl_ui.en`. Enable `mlv_lite`, `mlv_snd`
and `sd_clock`; replace the stock `ML/cropmks/*.bmp` with the five guides in
`data/cropmks_videoos/`. A complete card-root zip is produced by the
deliverable under `deliverables/video-os-6d-20261221/`.
