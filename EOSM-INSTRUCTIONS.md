# EOS M instructions

Experimental Video OS build for the **Canon EOS M, firmware 2.0.2** only.
Do not install these files on a 700D, 70D or 6D.

**Download:** [Video OS for EOS M v0.1.1](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-eosm-v0.1.1)

## Install

1. Back up the SD card.
2. Download the EOS M ZIP from the release.
3. Copy these EOS M files to the card:

   - `autoexec.bin`
   - `ML/modules/EOSM_202.sym`
   - `ML/modules/lvgl_ui.mo`

Use the core, symbol file and `lvgl_ui.mo` from the same EOS M release.

## Controls

On-camera button:

- **Short Q/SET** — normal SET action.
- **Long-press Q/SET** — opens the six-toggle LVGL quick landing.
- **Short Trash** — normal down/erase action.
- **Long-press Trash** — opens the normal Video OS menu.
- **Q** — Back inside Video OS or close the quick landing.

HUD touch buttons on the right side (shown in Movie LiveView while not recording):

- **Q** (top) — opens Canon's Q screen.
- **Layout-grid** (middle) — opens the six-toggle quick landing.
- **Settings-2** (bottom) — opens the Video OS menu.

In the quick landing, tap an overlay tile to toggle it. Tap the top-right **X** to
close it. You can also use the D-pad: **SET** toggles the focused overlay and
**Q** closes the landing.

![EOS M quick landing — LVGL host render](docs/images/eosm-overlay-modal-host.png)

*Quick landing — LVGL host render.*

A camera photo of the HUD touch buttons will be added here when available.

## Notes

- EOS M is experimental. Use the normal 3:2 Open Gate / 3×3 MLV mode.
- The overlay changes from the quick landing are applied immediately; they
  become visible when the menu closes because ML's overlay renderers are
  inactive during the menu state.
- The EOS M build is separate from the 700D / 70D / 6D build and does not use
  the Canon SET=OFF prerequisite.
