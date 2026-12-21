# Canon-style Video OS — EOS 6D port (firmware 1.1.6)

> **NOT ASSOCIATED WITH MAGIC LANTERN.** This is an independent project, not
> an official Magic Lantern release and not affiliated with, endorsed by, or
> sponsored by the Magic Lantern project or its contributors. See
> [DISCLAIMER.md](DISCLAIMER.md).

**Status:** first 6D build of the 70D Video OS branch. The first card install
booted and ran the LVGL menu on a physical EOS 6D (`ML/LOGS/LVGL_UI.LOG` has
five rendered sessions, `l8 unhandled 0, unused draws 0, overdrawn 0`).
Revision 2 below fixes the first on-camera feedback: the meters were not
right and the touch-only close X could not be reached with the 6D buttons.
Those two changes compile and pass the host test.

Revision 3 imported Levas's 2020 6D 1:1/1:3 `crop_rec` presets and added three
Crop rows to Recording page 1. After the on-camera feedback that crop modes
could preview but the baseline was wanted back, **Revision 4 removes the
Crop rows and the 6D crop_rec import again, and the card is restored to the
3:2 Open Gate (3x3 binning) 1824x1216, 24p, 14-bit-lossless baseline**. The
r3 implementation remains in git history (`7fd076da6`); it is not in the
current binary/package.

**Revision 6 — back to 3:2 only (2026-12-21).** After the r5 restore, the user
confirmed that the crop modes' previews were not working. r6 removes the crop
rows and the Levas crop_rec import again, exactly as r4 did. The delivered
baseline is now 3:2 Open Gate / 3x3 only (1824x1216, 24-pixel/24p base readout,
14-bit lossless, 24p); the card's `crop_rec.en` and `crop_rec.cfg` are removed.
The r3/r5 crop experiment remains in git history but is not part of the
current build. r2's D-pad close and stock-white-meter changes remain.

**Revision 7 — Tally + video theme switcher (2026-12-21).** Built from the
accepted shared `feature/theme-switcher` branch. The 6D now has the native
tally recording frame (core config, default OFF) and the four Video OS accent
themes. The former SD-card tab is a wrench **Preferences** tab with page 1
Playback/SD controls and page 2 Theme then Language. The simplified ML
renderer keeps its fixed blue palette. 6D r7 core `5d6cdb5b…` / sym
`d9516016…` and the shared lvgl_ui.mo `ff167f1e…` are installed for camera
test; camera confirmation of tally/theme on 6D is pending.

**Revision 8 — startup HUD sync (2026-12-21).** The first native top-strip
draw now also draws the stock bottom strip in the same BMP-locked pass, so
the bottom strip no longer appears after the top at boot. Shared source change;
6D autoexec `708212090e17…` / sym `a598e5901b44…` installed over r7. The UI
module, settings, SD overclock, Tally and Theme are unchanged.

**Localization scope:** [all 25 stock Canon menu languages](docs/LOCALIZATION-SCOPE.md).

**Japanese ML settings menu (2026-12-21).** The shared LVGL module now
translates the simplified ML renderer's setting names, option labels, help
and static warnings when Preferences → Language is 日本語. The choice persists
as `videoos.language` in `lvgl_ui.cfg`. Source: `modules/lvgl_ui`; same
camera-neutral `lvgl_ui.mo` for both bodies. Dynamic numeric warnings and
custom pages remain follow-up work; see [ML menu Japanese](docs/ML-MENU-JAPANESE.md).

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
  Audio, Screen, Preferences (wrench), My Menu.
- Real writes for RAW video enable, Aspect ratio, Data format, Preview,
  frame-rate (`PROP_VIDEO_MODE` 24p/30p), Screen → Overlays / Scopes,
  cropmarks, REC/STBY notify, shutter fine-tuning, SD Frequency / Access
  Mode and language.
- Optional Tally toggle/red recording frame and Video OS accent themes
  (Orange default, Dark Red, Dark Blue, Dark Green); ML menus stay blue.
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
  focus the blue X tile, or press **Right** from the last tab (My Menu).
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

## Revision 3 — EOS 6D crop readout presets (1:1 and 1:3) — reverted in r4

**Research result.** The current mainline `crop_rec` source in this tree only
exposes the basic 6D option (`OFF`, `3x3 720p`); it has no 6D 1:1 or 1:3
readout presets. The working 6D presets come from Levas's 2020
`crop_rec_4k_mlv_snd_Levas6D` experiments (Magic Lantern forum topic 25782).
The 2020-06-14 source snapshot he shared (`1DXL5ExJHjRhXqicMNXEcZ2GAv4ejrcEq`)
was imported into `modules/crop_rec/crop_rec.c` and compiled against this
branch's current headers/core. Only a `-Wswitch` diagnostic pragma and a
provenance header were added; its 6D preset register tables and 6D ENGIO timer
hook are intact. All its module imports resolve against the final
`6D_116.sym`.

The Levas source is the 2020-06-14 snapshot, not Levas's 2020-07-16 build.
The July build's specific fix (change the 1:1 `2496x1404@25fps` option to
`2480x1396@25fps` after a HEAD4-timer bug) was not published separately as
source in the thread, so it is not in this port. Our UI blocks the known-bad
`2496x1404@25fps` option and the "Custom" entries (their resolution fields are
only in the stock crop_rec submenu). Everything else in Levas's 1:1 / 1:3
tables is selectable.

### Where it is in the Video OS menu

Recording / Media Setup → page 1 now has seven rows: the existing four
(RAW video, Aspect ratio, Frame rate, Data format) and below them:

| Row | Meaning |
|---|---|
| **Crop mode** | `crop.preset`: OFF (0), 1:3 anamorphic (1), 1:1 pixel readout (2), Full-res 2.5fps (3, 5464x3072 x5), 720p 50fps (4, 1824x818) |
| **1:1 preset** | `crop.CropReadoutPresetChoice_1_1` (index 0–15) — 5x zoom preset, default `2560x1440@24fps` (index 8) |
| **1:3 anamorphic** | `crop.CropReadoutPresetChoice_1_3` (index 0–4) — normal 1x preset, default `5496/3x1960@24fps` (index 2) |

These three rows write the real crop_rec config variables through
`set_config_var()` and `config_save()` (the same path as the SD rows), and
read them back when the Canon menu builds. **Close the ML menu after a
change** so crop_rec's polling CBR can apply it. For 1:1 presets also press
the camera's zoom button to enter **x5 zoom**; 1:3 presets are for normal
**1x** movie mode. Existing 3:2 Open Gate readout above is the normal
non-crop raster; a crop preset overrides the raw readout while it is ON.

**1:1 presets (5x zoom, no pixel binning/line skipping, ~3x sensor crop):**
`3072x1152@25fps`, `2880x1200@25fps`, `2560x1072@25fps`, `5120x2160@8.33fps`,
`5120x2880@6fps`, `5120x2880@5fps`, `2560x1440@24fps`, `1840x908@48fps`,
`2240x1260@30fps`, `1664x640@60fps`, `2560x1072@30fps`, `2880x1200@24fps`,
`4096x2304@10fps`, `3072x1728@16fps`. (`2496x1404@25fps` and `Custom` are
shown but locked.) Thread caveats: 2880x1200@25 needs the AF box centred;
high-resolution presets are at the edge of the 6D's readout and may have a
corrupt first frame or need lower bit depth / a fast card for long takes.

**1:3 presets (normal 1x zoom, horizontal 3-column binning):**
`4896/3x2160@24fps`, `4896/3x2040@25fps`, `5496/3x1960@24fps`,
`5496/3x1872@25fps`. Recorded width is the raw 3x-binned width (e.g.
1832x1960), so stretch 3x in post (MLVApp does this automatically). Per the
thread, the 4896 presets have broken Canon LiveView (use ML preview); 5496
presets have squeezed/zoomed but working Canon LiveView. `Custom` is locked.

`ML/SETTINGS/crop_rec.en` is now included (and has to be present for these
rows to write; if crop_rec is not loaded the menu reports it). The r3 card
update replaces only `ML/modules/crop_rec.mo`, `ML/modules/lvgl_ui.mo`, the
matching `6D_116.sym` / `autoexec.bin` and adds `crop_rec.en`; previous
settings/logs are preserved.

The crop presets are new to this Video OS port and **not yet validated on
the 6D by us**. The host test exercises the menu rows/config writes; it cannot
test sensor readout. Remember after a change: turn Global Draw/ML preview on
as required, leave the menu, switch zoom mode, and test a short clip first.


## Revision 4 — revert to the 3:2 Open Gate (3x3) baseline

Requested after the r3 camera trial: remove the crop readout rows and set the
camera back to 3:2 3x3. The current source and card are therefore based on
r2 again:

- `modules/crop_rec/crop_rec.c` is back to the pre-r3 mainline file (6D basic
  `OFF` / `3x3 720p` only). The Levas import is in git commit `7fd076da6` if
  it is ever wanted; the r4 commit reverts the code only.
- `modules/lvgl_ui/canon_menu*.c/.h` and the host test are back to r2: the
  Recording page 1 has the original four rows (RAW video, Aspect ratio,
  Frame rate, Data format). No Crop mode / 1:1 / 1:3 rows appear.
- `ML/SETTINGS/crop_rec.en` and `crop_rec.cfg` are removed from the card;
  the pre-r3 `crop_rec.mo` (mainline basic) is restored.
- `ML/SETTINGS/mlv_lite.cfg` is reset to the r1/r2 3:2 3x3 Open Gate baseline:
  `raw.video.enabled=1`, `raw.aspect.ratio=12`, `raw.preview=1`,
  `raw.output_format=3` (14-bit lossless), `raw.res_x_fine` 0/absent.
  With 6D 1080p this is the normal 3x3 readout at **1824 x 1216** (3:2).
- The camera-saved `fps.override = 1` in `magic.cfg` (set during crop
  testing) is set back to 0 so the normal 24p/30p movie timing is restored.
  Other user settings, `sd_clock.cfg` (160 MHz), menus, logs and ROM dumps
  are left in place.
- The r2 D-pad close buttons and stock white HUD meters remain. r4 binary
  is rebuilt from the reverted source; host tests pass in 70D and HOST_6D
  modes (and the old e2e crop-row tests are gone with the code).
