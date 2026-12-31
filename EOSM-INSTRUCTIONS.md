# EOS M instructions

Experimental Video OS build for the **Canon EOS M, firmware 2.0.2** only.
Do not install these files on a 700D, 70D or 6D.

**Release:** [Video OS for EOS M v0.1.2](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-eosm-v0.1.2)

## Install

Always replace `autoexec.bin`, `ML/modules/EOSM_202.sym` and
`ML/modules/lvgl_ui.mo` together from the same release.

### Existing EOS M Video OS card

1. Power the camera off, remove the card and back it up.
2. Download and unzip `eosm-video-os-v0.1.2-update.zip`.
3. In Terminal, from the unzipped folder, run:

   ```sh
   sh install-update.sh "/Volumes/EOS_DIGITAL"
   ```

   Use your card's actual mount path if it differs. The installer replaces
   the three matched firmware files and docs. It also moves the five opaque
   stock cropmarks into `ML/CROPMKS-STOCK-BACKUP` and installs the five thin
   Video OS guides in `ML/cropmks`. Your `ML/SETTINGS` and `DCIM` are not
   changed.
4. Eject safely, insert the card and boot the camera. ML is already installed.

If you copy manually instead of using the installer, move the stock
`CineSco2.bmp`, `CrssMtr2.bmp`, `Passport.bmp`, `PhiPhoto.bmp` and
`PhiVideo.bmp` out of `ML/cropmks` before adding the Video OS five. ML loads
at most nine cropmark BMPs, so keeping both sets fails with
"TOO MANY CROPMARKS".

### Fresh card / first ML install

1. Back up the card. For a first ML install, use a card formatted in the camera.
2. Download the complete `eosm-video-os-v0.1.2.zip` and extract **its contents**
   to the card root: `autoexec.bin`, `ML-SETUP.FIR`, `ML/`, and the docs. The
   full package already contains only the five thin Video OS cropmarks.
3. With the card inserted, open **MENU → last settings tab → Firmware ver. →
   Update** once to run `ML-SETUP.FIR`, then power the camera off and on.

## Controls

On-camera button:

- **Short Q/SET** — normal SET action.
- **Long-press Q/SET** — opens the eight-toggle LVGL quick landing.
- **Short Trash** — normal down/erase action.
- **Long-press Trash** — opens the normal Video OS menu.
- **Q** — Back inside Video OS or close the quick landing.

HUD touch buttons in one evenly spaced vertical rail on the right side (shown
in Movie LiveView while not recording):

- **Q** (top) — opens Canon's Q screen.
- **Layout-grid** (second) — opens the eight-toggle quick landing.
- **Settings-2** (third) — opens the Video OS menu.
- **5x** (bottom) — toggles 5× LiveView magnification for manual focus.
  Tap once for 5× and again to return to normal 1×. The circle turns white
  while 5× is active. It is unavailable while recording or in Canon movie
  crop mode. In ML crop modes, the same zoom control can enter or leave the
  mode's zoomed preview, so use it only when you intend that switch.

The quick landing is a **4×2 grid**: Zebra, False color, Focus peak and Magic
Zoom on top; Vectorscope, Histogram, Waveform and Spotmeter below. Tap an
overlay tile to toggle it. Press the shutter
**halfway**, tap the top-right **X**, or press **Q/BACK** to close it and return
to the HUD. You can also use the D-pad: **SET** toggles the focused overlay.

**Half-press is also the way back from 5× focus view:** while magnified, press
the shutter halfway to return to the 1× HUD. In ordinary 1× LiveView,
half-press keeps its normal autofocus and Magic Zoom behavior.

![EOS M quick landing — LVGL host render](docs/images/eosm-overlay-modal-host.png)

*Quick landing — LVGL host render.*

A camera photo of the HUD touch buttons will be added here when available.

## Notes

- EOS M is experimental. Use the normal 3:2 Open Gate / 3×3 MLV mode.
- The overlay changes from the quick landing are applied immediately; they
  become visible when the menu closes because ML's overlay renderers are
  inactive during the menu state.
- **Magic Zoom** is a separate, default-off Magnification overlay, not the 5×
  LiveView zoom button. It is the fourth tile in the quick landing and appears
  as a Lucide zoom-in icon. Turning it on there also selects **Trigger mode →
  Always On** so it works without a focus-reporting lens or a Zoom In button;
  close the landing to see the box. The full Video OS menu → Overlay → Magic
  Zoom page can still choose HalfShutter, Focus Ring, FocusR+HalfS or Always
  On. Magic Zoom only draws in normal 1× view, and focus-ring triggering needs
  a lens that reports focus changes.
- **Cropmarks** use five thin red Video OS guide files in `ML/CROPMKS`:
  `Academy.bmp`, `Cinemascope.bmp`, `Square.bmp`, `Vertical.bmp` and
  `Widescreen.bmp`. They draw only the picture frame and a dithered 90%
  action-safe frame over LiveView; they are never recorded. The five stock ML
  cropmarks (`CineSco2`, `CrssMtr2`, `Passport`, `PhiPhoto`, `PhiVideo`) are
  opaque and produce black bars or extra marks. ML loads at most nine BMPs,
  so replace the stock five rather than keeping both sets. Updates move the
  stock files into `ML/CROPMKS-STOCK-BACKUP` before copying the Video OS five.
- The EOS M build is separate from the 700D / 70D / 6D build and does not use
  the Canon SET=OFF prerequisite.
