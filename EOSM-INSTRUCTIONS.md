# EOS M instructions

Experimental Video OS build for the **Canon EOS M, firmware 2.0.2** only.
Do not install these files on a 700D, 70D or 6D.

**Base release:** [Video OS for EOS M v0.1.1](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-eosm-v0.1.1)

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

HUD touch buttons in one evenly spaced vertical rail on the right side (shown
in Movie LiveView while not recording):

- **Q** (top) — opens Canon's Q screen.
- **Layout-grid** (second) — opens the six-toggle quick landing.
- **Settings-2** (third) — opens the Video OS menu.
- **5x** (bottom) — toggles 5× LiveView magnification for manual focus.
  Tap once for 5× and again to return to normal 1×. The circle turns white
  while 5× is active. It is unavailable while recording or in Canon movie
  crop mode. In ML crop modes, the same zoom control can enter or leave the
  mode's zoomed preview, so use it only when you intend that switch.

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
- **Magic Zoom** is a separate, default-off Magnification overlay, not the 5×
  LiveView zoom button. Open the Video OS menu → Overlay → Magic Zoom, enable
  it, and use a trigger available on EOS M (HalfShutter, Focus Ring,
  FocusR+HalfS, or Always On). Magic Zoom only draws in normal 1× view and
  focus-ring triggering needs a lens that reports focus changes.
- The EOS M build is separate from the 700D / 70D / 6D build and does not use
  the Canon SET=OFF prerequisite.
