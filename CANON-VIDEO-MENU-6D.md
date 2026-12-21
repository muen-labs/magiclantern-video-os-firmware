# Canon-style Video OS — EOS 6D port (firmware 1.1.6)

**Status:** first 6D build of the 70D Video OS branch. The first card install
booted and ran the LVGL menu on a physical EOS 6D (`ML/LOGS/LVGL_UI.LOG` has
five rendered sessions, `l8 unhandled 0, unused draws 0, overdrawn 0`).
Revision 2 below fixes the first on-camera feedback: the meters were not
right and the touch-only close X could not be reached with the 6D buttons.
Those two changes compile and pass the host test; **camera retest pending**.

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
| Navigation | The 6D has no touchscreen. The same menu renderer keys come from the 6D four-way controller / Quick Control Dial, SET, and Q. `Q` at Video OS level hands over to ML's simplified LVGL menu (`Expo`), as on the 70D. In revision 2 both top-right X buttons are D-pad targets: see below. The touch route is unchanged. |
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


## Revision 2 — D-pad close buttons and stock white meters

First physical 6D feedback found two issues: the close X could only be
tapped (the 6D has no touchscreen) and the custom segmented VU meter was not
behaving. Revision 2 merges the latest 70D HUD fix `361eb6a3f` and adds
button navigation to both X controls.

### Meters

`audio_draw_hud_meters()` now calls ML's stock `draw_meter()` twice with
`draw_ticks()` between them, using the existing `LEFT`/`RIGHT` labels,
numeric dB readout, `peak_fast` bar, decayed `peak` marker and ticks. The
`white_only` argument forces the bar and peak palette entries to white in
the Video OS header while the normal ML audio-meter page keeps stock
colours. The custom segment/hold/hysteresis implementation is removed.
See `LIVEVIEW-HUD-70D.md` revision 9 for the exact change.

### Close buttons

- **Video OS (Canon-style menu):** from the top icon row press **Up** to
  focus the orange X tile, or press **Right** from the last tab (My Menu).
  **SET** calls `gui_stop_menu()`. **Down** or **Left** returns to the icon
  row; **Back/Q** cancels. While focused, the hint line reads
  `Close the Magic Lantern menu.` The X is now a 44×40 tile at the same
  top-right position; touch hit-testing is unchanged.
- **Simplified LVGL menu (after Back/Q):** from the first visible row press
  **Up** to focus the blue X at the top right. **SET** closes the whole ML
  menu via the same `gui_stop_menu()` path as the touch X and top-level
  Back. **Down/Left/Right/Back** returns to the unchanged row selection.
  The row highlight and selected-tab accent are hidden while the X has
  focus, so only the focused close control is highlighted. This works in
  top-level menus and submenus; edit/pick mode, help, text pages and the
  transparent LiveView menu keep their normal key handling and do not
  steal Up for the close focus.

The host test now covers both menus: Up focuses close, SET closes, and
Back restores the list. It passes for the default 70D build and
`HOST_6D=1`; see `previews/` in the r2 deliverable for the two focus frames.
