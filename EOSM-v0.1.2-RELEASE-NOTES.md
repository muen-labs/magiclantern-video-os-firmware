# Video OS for EOS M — v0.1.2

Experimental prerelease for **Canon EOS M, firmware 2.0.2 only**.
Do not install on a 700D, 70D, 6D or another camera model.

Tested on a physical EOS M at firmware 2.0.2.

## Downloads

- **`eosm-video-os-v0.1.2-update.zip`** — for a card already running EOS M
  Video OS. Contains the matched `autoexec.bin`, `EOSM_202.sym`, `lvgl_ui.mo`,
  the five thin cropmark guides, docs, and `install-update.sh`.
- **`eosm-video-os-v0.1.2.zip`** — complete EOS M ML card overlay with the
  same firmware files and only the five thin Video OS cropmarks.
- Standalone `autoexec.bin`, `EOSM_202.sym`, `lvgl_ui.mo`,
  `EOSM-INSTRUCTIONS.md`, previews, release notes and `SHA256SUMS`.

Always replace `autoexec.bin` and `EOSM_202.sym` together, and use the
`lvgl_ui.mo` from this release.

## What changed since v0.1.1

### 5× focus zoom and the HUD rail

- The right-side HUD is now one evenly spaced rail of four 58 px circular
  controls: Q, overlay quick access, Video OS settings, and **5x**.
- The rail uses an 84 px pitch (26 px gaps) and is balanced between the top
  strip and Canon's bottom bar.
- Tap **5x** for Canon 5× LiveView magnification for manual focus; tap again
  to return to 1×. The button turns white while 5× is active.
- Touch controls remain hidden while recording.

### Quick access is now a 4×2 grid

- Eight 80 px tiles in two aligned rows of four, with 44 px spacing:
  - Top: Zebra, False color, Focus peak, Magic Zoom.
  - Bottom: Vectorscope, Histogram, Waveform, **Spotmeter**.
- Magic Zoom now has a Lucide zoom-in (magnifier-plus) glyph. Turning it on
  from quick access also selects `Magic Zoom → Trigger mode = Always On`, so
  the box needs no focus-reporting lens or Zoom In button. Close the quick
  sheet to see the box in normal 1× LiveView.
- Spotmeter uses the Lucide crosshair glyph and writes the real
  `Overlay → Spotmeter` setting.
- Touch hit-testing and D-pad navigation follow the 4×2 layout.

### Half-press returns to the HUD

- Pressing the shutter halfway while a Video OS menu or quick sheet is open
  closes it and returns to the HUD.
- While in 5×/10× Movie LiveView magnification, half-press returns to the
  normal 1× HUD.
- In ordinary 1× LiveView with no menu open, half-press is left alone for
  autofocus and Magic Zoom's selected half-shutter trigger.

### Cropmarks now use thin Video OS guides

- The v0.1.1 card package contained only ML's stock cropmarks. The first stock
  guide, `CineSco2.bmp`, is opaque outside 2.39:1, which caused black bars and
  an ultrawide letterbox instead of a clean guide.
- v0.1.2 supplies the five Video OS guide BMPs that the Marker picker expects:
  **Academy** (1.37:1), **Cinemascope** (2.39:1), **Square** (1:1),
  **Vertical** (9:16), and **Widescreen** (16:9).
- They draw a plain 2 px red frame and a dithered 90% action-safe guide with
  transparency elsewhere. They are never recorded.
- The update installer moves the opaque stock guides `CineSco2`, `CrssMtr2`,
  `Passport`, `PhiPhoto`, and `PhiVideo` into `ML/CROPMKS-STOCK-BACKUP` before
  installing the Video OS five. This matters because ML loads at most nine
  cropmark BMPs from `ML/CROPMKS`.

## Install

### Existing EOS M Video OS card

1. Power the camera off, remove the card and back it up.
2. Unzip `eosm-video-os-v0.1.2-update.zip`.
3. From the unzipped folder, run:

   ```sh
   sh install-update.sh "/Volumes/EOS_DIGITAL"
   ```

   Use the card's actual mount path if it differs. The installer does not
   change `ML/SETTINGS`, `DCIM`, logs, or other modules.
4. Eject safely, insert the card and boot in Movie mode.

The installer is also safe when the five thin guides are already active; it
replaces them with the same files and preserves the settings.

### Fresh card

Use `eosm-video-os-v0.1.2.zip`. It already contains only the five thin Video
OS guides. Extract its contents to the card root, then follow
`EOSM-INSTRUCTIONS.md` for the one-time `ML-SETUP.FIR` first-install step.

## Verification

- EOS M core and `lvgl_ui.mo` built with `arm-none-eabi-gcc 13.2.1`.
- All 43 undefined `lvgl_ui.mo` imports resolve against the matching
  `EOSM_202.sym`.
- Focused LVGL host checks verified the Magic Zoom tile writes
  `Overlay → Magic Zoom = 1` and `Trigger mode = 4`, and the Spotmeter tile
  writes `Overlay → Spotmeter = 1`.
- The 4×2 modal was rendered by the LVGL host test and inspected: eight tiles,
  aligned rows, all labels, crosshair and zoom-in glyphs, close X and footer
  fit.
- The cropmark-aware installer was tested on simulated card trees: exactly
  five active guides, with the five stock guides moved to the backup folder.
- Installed on a physical EOS M 2.0.2 card and confirmed by the tester.

## Known limitations

- EOS M remains experimental. Use normal 3:2 Open Gate / 3×3 MLV.
- Magic Zoom only draws in normal 1× view. Turning it on from quick access
  always selects Always On; the full Overlay → Magic Zoom page can choose
  HalfShutter, Focus Ring, FocusR+HalfS or Always On instead.
- Only `lvgl_ui.mo` is enabled by default. The other installed modules are
  present but disabled until enabled in ML settings and rebooted.
- The Video OS RAW video / Data format / Preview rows need `mlv_lite` enabled.
  SD Frequency / Access Mode need `sd_clock` enabled.
- Audio rows (`mlv_snd`), Playback (`mlv_play`), `crop_rec`, Dual ISO, ETTR,
  Auto Expo, Deflicker and utility modules are not wired into Video OS home.
- ISO, shutter, aperture, white balance and several other exposure/audio rows
  are still display-only prototypes. Use Canon's exposure controls and the
  stock ML menu for advanced settings.
- ML loads at most nine cropmark BMPs. Keep only the five Video OS guides in
  `ML/CROPMKS`; do not mix the five stock guides back in.

## Source

- Branch: `feature/eosm-videoos-app-hud`
- Firmware commits: `b090dbe14`, `3435845df`, `48169501f`, `d0d86c5eb`
- Cropmark packaging/docs follow-up: `f0e078cf5` and later docs/release commits
