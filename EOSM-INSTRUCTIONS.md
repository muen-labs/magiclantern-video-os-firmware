# EOS M instructions

Experimental Video OS build for the **Canon EOS M, firmware 2.0.2** only.
Do not install these files on a 700D, 70D or 6D.

**Release:** [Video OS for EOS M v0.1.2](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-eosm-v0.1.2)

**2026-12-31 card update:** touch navigation in the Video OS and ML settings
menus, a My Menu → Menu beep toggle, recording-safe sound feedback, the
cropmark redraw fix, elapsed recording timecode and a 4 px tally frame on
all four sides are described below. The update also installed the matching
`mlv_lite.mo`.

**2026-12-31 menu-touch freeze fix:** menu/touch feedback no longer blocks
`gui_main_task` on a beep that never finishes, and short menu/touch clicks
now use Canon's stock TouchSound engine (ROM AudioSEPlay) instead of ML's
synthetic SoundDev tone. See "Menu beep and recording safety" below.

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

### Touch navigation

- **Video OS menu:** tap an icon tab or a numbered page to switch to it. Tap
  a setting row to select it and perform its normal SET action (toggle,
  open the choice list, or run the action). Tap a choice in an open list to
  apply it. Tapping the setting row again closes its choice list.
- **Stepper rows** (for example Shutter fine-tuning) step down when the left
  half is tapped and up when the right half is tapped.
- **Simplified ML settings menu:** tap a tab or setting row; tap a choice in
  an open pick list; tap outside a pick list to close it; tap a submenu title
  to go back one level. All other touches are still swallowed so a stray tap
  cannot be turned into a Q press.
- The 4×2 quick landing keeps its own round-button hit test. A held touch on
  one of its tiles still toggles only once per press.

### Menu beep and recording safety

- **Video OS → My Menu → Menu beep** enables or disables short sound feedback
  for accepted touch and menu actions. The setting is saved as
  `videoos.menu_beep` in `ML/SETTINGS/magic.cfg` (default ON).
- **Native Canon touch click (EOS M 2.0.2):** short menu/touch beeps call
  Canon's stock `AudioSEPlay` at `0xFF339DF4` with `(0, 0, 0)`, exactly
  matching Canon's `PlayClickSound` callback at `0xFF133CF8`. SE[0] is
  Canon's own UI click WAV at `0xFF906B5C` (1,018 bytes, 22.05 kHz mono
  16-bit, volume 7; `AudioSEStop 0xFF339DC4`). Canon's TouchSound state machine
  runs the sound asynchronously, checks the SoundDev lock and the
  ACTRL/ASIF busy state before touching the codec, and silently skips the
  click if the audio device is in use (for example movie-mode audio
  capture). It uses no heap or DMA buffer, so it is safe in Movie LiveView
  and does not need `beep.movie`.
- **Freeze fix:** UI feedback never waits in a loop on the GUI task.
  Overlapping short feedback beeps are dropped immediately and
  `beep_wait_done()` has a 1.5 s safety timeout. The previous
  `beep_playing = 1` wedge at shutdown could hang touch and power-off.
- **Longer ML beeps** (`beep_times`, custom tones) still use ML's synthetic
  SoundDev tone path. It takes a short 50 ms `SoundDevLock`, waits up to
  500 ms for `StopOut` completion before `StandbyOut`/`UnLock`, and is
  blocked while recording or shutting down. In Movie LiveView with Canon
  audio or RAW video active those synthetic beeps still require
  `beep.movie = 1` in `ML/SETTINGS/magic.cfg` (also exposed as
  Audio → Beep → **Beep in movie mode**).
- `mlv_lite` suppresses its own automatic RAW sync/start/stop beeps on the
  EOS M; the card also sets `raw.sync_beep = 0` in
  `ML/SETTINGS/mlv_lite.cfg`.
- If a build ever locks up around audio, pull the battery, reinsert the card
  and check its `CRASH*.LOG` / `log*.log` files.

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
- **Tally:** the EOS M recording frame is **4 px on all four sides** (top,
  left/right and bottom), with the top line starting below the stock top
  bar. The shared native HUD tally used by 6D / 70D / 700D builds is also
  4 px on all four edges.
- **Recording time:** the stock ML Time Indicator now defaults to
  **Elapsed** (current clip length, counting up once per second) instead of
  Remain.4GB. The Video OS **Time Indicator** row (Recording page 4 / My
  Menu) writes the real `time.indicator` setting: OFF, Elapsed, Remain.Card
  or Remain.4GB.
- **Cropmark redraw:** the pending cropmark redraw is armed only once,
  re-armed when Cropmarks settings change through Video OS, and not consumed
  while a menu covers LiveView.
