# Video OS for EOS 700D — 4×2 quick landing v0.2.1

Experimental prerelease for **Canon EOS 700D, firmware 1.1.5 only**.

This is a **complete fresh-card package** built from main with the shared
4×2 quick-landing module. It contains a matched main-line 700D.115 core, its
symbol file, all built modules, ML support files and the tested card settings.

## Download

- **`video-os-700d-v0.2.1.zip`** — complete card-root package for a freshly
  formatted 700D card.
- Standalone `lvgl_ui.mo`, package README, these release notes,
  quick-landing preview, source patch and `SHA256SUMS`.

## What changed

- The shared quick landing is now a complete **4×2 grid** of eight overlay
  toggles:
  - Top row: Zebra, False color, Focus peak, **Magic Zoom**.
  - Bottom row: Vectorscope, Histogram, Waveform, **Spotmeter**.
- The existing **Video OS**, **Settings** and **X** action row remains below
  the grid, with the same footer hint.
- Magic Zoom now uses the Lucide zoom-in glyph and is reachable from the
  top-right tile. Turning it on from quick access also selects its
  **Always On** trigger, so the box is visible immediately when the landing
  closes. The full Overlay page can still choose Zoom.REC, Focus+ZREC,
  ZoomIn (+) or Always On.
- Spotmeter uses the Lucide crosshair glyph and writes
  `Overlay → Spotmeter`.
- D-pad navigation follows the 4×2 layout, and touch hit-testing uses the
  same four-column grid. The 700D supports both touch and D-pad.

## What is in the card package

- `autoexec.bin` — matched main-line 700D.115 core
  (`e4587dcd8ba94b2e68301bc359d45ea4703dbb61b81d64c2b5b53997b3a6decb`).
- `ML/modules/700D_115.sym` — matching symbol file
  (`55b673922d9ef382586fe267335548e80272971b1f3b6c5329e8f33fdeb5147f`).
- `ML/modules/lvgl_ui.mo` — shared eight-toggle 4×2 quick landing
  (`f900729e40723a085b9206ec808e62bc04201e6909b17f3e46e8538ebfcbd571`).
- All 20 `.mo` modules built with the same core, plus ML support files,
  scripts, fonts and LUTs.
- Tested card settings: `lvgl_ui`, `mlv_lite`, `mlv_snd`, `mlv_play`,
  `sd_clock`, `bench`, `file_man` and `silent` enabled. The included
  `sd_clock.cfg` uses `sd.sd_overclock = 1` (160 MHz preset).
- Only the five thin Video OS guides in `ML/cropmks`: Academy, Cinemascope,
  Square, Vertical, Widescreen.
- `ML-SETUP.FIR` for the one-time first Magic Lantern installation.

## Install on a freshly formatted card

1. Back up any data on the card. The package includes `ML/SETTINGS`, so treat
   it as a complete card image rather than an overlay for an existing setup.
2. Format the card as FAT32, volume name `EOS_DIGITAL`.
3. Extract the ZIP contents to the card root (`autoexec.bin`, `ML-SETUP.FIR`
   and `ML/`).
4. Eject safely, insert the card and power on the 700D.
5. One-time only: **MENU → last settings tab → Firmware ver. → Update** to run
   `ML-SETUP.FIR`, then power the camera off and on.
6. In Canon Custom Controls, assign **SET to OFF/Disable** so Video OS receives
   the quick-landing shortcut.

In Movie LiveView: **SET** opens the quick landing, **Trash** opens the normal
Video OS menu, and **Q** is Back/close.

### Existing v0.2.0 700D cards

If you already run the v0.2.0 700D package and want to keep your settings, back
up the card first and replace only `ML/modules/lvgl_ui.mo` with the standalone
module from this release. All 61 module imports resolve against the v0.2.0
700D symbol file. That module-only path was import-checked but not separately
camera-tested; the complete fresh-card package is the validated configuration
for this release.

## Verification

- Built with `arm-none-eabi-gcc 13.2.1`; core, symbol file, modules and
  `ML-SETUP.FIR` all come from the same main-line build.
- All 20 modules were checked: every undefined symbol resolves against the
  matched `700D_115.sym` or is provided by another included module. The
  cross-module imports of `mlv_play`, `mlv_snd` and `pic_view` are supplied by
  `mlv_lite.mo`, which is included and enabled.
- The complete 71-file payload was copied to a freshly formatted 256.4 GB
  FAT32 card; 71/71 files matched SHA-256. The card was then used on a physical
  EOS 700D and confirmed working.
- The shared module passes the focused host checks in normal (700D/70D touch)
  and `HOST_6D=1` modes. The generic host suite shows the same 25 pre-existing
  failures as the baseline.

## Notes and limits

- 700D support remains **experimental**. Use the 3:2 Open Gate / 3×3 MLV
  baseline; Crop Mood and 1×3 UHD are not included.
- SD overclock is enabled in the included settings at the 160 MHz preset.
  Compatibility varies by card; if Canon falls back to 48 MHz, the
  **SD Overclock → SD Frequency** menu reports `SAFE MODE`. Lowering or turning
  off SD overclock does not affect the quick landing.
- Magic Zoom quick enable deliberately selects Always On. Use the full
  Overlay → Magic Zoom page if a different trigger mode is preferred.
- The shared source change is used by the 700D, 70D and 6D. This release
  supports the 700D only; the 6D has its own module-only v0.2.1 release and the
  70D remains on the v0.2.0 package.

## Source

- Repository: `muen-labs/magiclantern-video-os-firmware`
- Branch: `main`
- Shared quick-landing change: `bc0197842e8be5e5cbd94dc5a93db28fcc50ac9e`
- Release tag: `video-os-700d-v0.2.1`
