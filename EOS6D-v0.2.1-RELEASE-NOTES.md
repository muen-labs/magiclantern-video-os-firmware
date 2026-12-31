# Video OS for EOS 6D — 4×2 quick landing v0.2.1

Experimental prerelease for **Canon EOS 6D, firmware 1.1.6**.

This is a **module-only update** for 6D cards running the validated v0.2.0 or
SET-quick build. It replaces only `ML/modules/lvgl_ui.mo`; keep the existing
`autoexec.bin` and `ML/modules/6D_116.sym`.

## Download

- **`video-os-6d-v0.2.1-update.zip`** — contains
  `ML/modules/lvgl_ui.mo` and `README.md`.
- Standalone `lvgl_ui.mo`, release notes, module README, quick-landing preview,
  source patch and `SHA256SUMS`.

No new core or symbol file is included, because no core change is required.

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
- D-pad navigation follows the 4×2 layout:
  - Left/Right wraps within the tile row or action row.
  - Up/Down moves between top and bottom tile rows.
  - Down from the bottom row reaches Video OS, Settings or X.
- Touch hit-testing uses the same four-column grid for the shared 700D/70D
  module; the 6D remains D-pad only.

## Install

1. Back up the card's `ML/modules/lvgl_ui.mo`.
2. Unzip `video-os-6d-v0.2.1-update.zip` to a temporary folder.
3. Copy its `ML/modules/lvgl_ui.mo` to the card at
   `ML/modules/lvgl_ui.mo`, replacing the old module.
4. Leave `autoexec.bin`, `ML/modules/6D_116.sym`, `ML/SETTINGS`, logs,
   cropmarks and all other files untouched.
5. Eject safely, insert the card and power on in Movie mode.

The validated 6D requirement still applies: assign Canon's **SET** button to
**OFF** in Canon Custom Controls, otherwise Canon handles SET before the Video
OS quick landing receives it.

## Verification

- `lvgl_ui.mo` built with `arm-none-eabi-gcc 13.2.1` (696,464 bytes; SHA-256
  `f900729e40723a085b9206ec808e62bc04201e6909b17f3e46e8538ebfcbd571`).
- 61 undefined module imports; all 61 resolve against the 6D `6D_116.sym`.
  The new module introduces no new imported symbols.
- Focused host checks pass in normal (70D) and `HOST_6D=1` modes:
  Magic Zoom wraps from Zebra, SET enables it and selects Always On; Down
  reaches Spotmeter and SET enables it; Video OS, Settings, Back and existing
  D-pad toggle routes still work.
- The generic host suite reports the same 25 pre-existing failures as the
  baseline `main` build in both modes; the new checks introduce none.
- The `HOST_6D=1` quick-landing render was inspected: eight aligned tiles,
  zoom-in/crosshair glyphs, labels, action row, close button and footer fit.
- Installed on two physical 6D cards with matching module SHA-256. On-camera
  visual confirmation of the new landing is still pending.

## Notes and limits

- The source change is on the shared main-line `lvgl_ui` used by 700D, 70D and
  6D. This release packages and supports the 6D module update only; no new
  700D or 70D core or card package is included.
- The module was installed on cards using the validated 6D SET-quick core
  (`autoexec.bin` `1d394120…`, `6D_116.sym` `23c16807…`). Existing settings,
  logs, other modules, cropmarks and user media were preserved.
- Magic Zoom quick enable deliberately selects Always On. Use the full
  Overlay → Magic Zoom page if a different trigger mode is preferred.
- The shared generic host suite has 25 known failures unrelated to this
  quick-landing change.

## Source

- Repository: `muen-labs/magiclantern-video-os-firmware`
- Branch: `main`
- Commit: `bc0197842e8be5e5cbd94dc5a93db28fcc50ac9e`
- Release tag: `video-os-6d-v0.2.1`
