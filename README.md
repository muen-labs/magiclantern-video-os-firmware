# Video OS for Canon EOS 700D, 70D and 6D

Video OS is an independent, GPL-licensed Magic Lantern fork for the **EOS 700D**,
**EOS 70D** and **EOS 6D**. It adds a camera-style LVGL settings menu, quick
overlay controls, a native LiveView top HUD, and Video OS shortcuts on the camera
buttons.

This project is **not** an official Magic Lantern release and is not affiliated
with or endorsed by Magic Lantern, Canon, or their contributors. See
[DISCLAIMER.md](DISCLAIMER.md).

**Current release:** [Video OS v0.2.0](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-700d-70d-6d-v0.2.0)

## Supported cameras

| Camera | Firmware | Platform | Status |
|---|---|---|---|
| EOS 700D | 1.1.5 | `700D.115` | Experimental |
| EOS 70D | 1.1.2 | `70D.112` | Supported |
| EOS 6D | 1.1.6 | `6D.116` | Supported |

Each camera has its own build. Do not mix `autoexec.bin`, `.sym` files or modules
between camera models.

## How to use

- **Before using SET as the Video OS shortcut, assign the SET button to OFF (or
  Disable) in Canon Custom Controls.** This applies to the 700D, 70D and 6D.
  The usual menu path is **Canon menu → Custom Controls → SET → OFF**. If SET is
  still assigned to a Canon function, Canon handles the press first and the
  Video OS shortcut does not receive it.
- **SET** in Movie LiveView opens the quick landing.
- **Trash** opens the normal Video OS menu.
- **Q** is Back / close. It closes the quick landing and works as Back inside
  Video OS. Outside Video OS screens it remains Canon's Q button.
- **D-pad** moves the selection. **SET** toggles an overlay or activates the
  selected button.
- **700D and 70D** also accept touch in the quick landing and menus. The **6D** is
  D-pad only.

The quick landing contains six overlay toggles (Zebra, False color, Focus peak,
Vectorscope, Histogram and Waveform) plus three buttons:

| Button | Action |
|---|---|
| **Video OS** | Opens the normal Video OS home screen |
| **Settings** | Opens ML settings (Expo) |
| **X** | Closes the menu |

The quick landing is shown while the native HUD is active in Movie LiveView.
Trash continues to open the normal Video OS menu.

## Install

1. Back up the SD card.
2. Download the ZIP for your camera from the
   [v0.2.0 release](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-700d-70d-6d-v0.2.0).
3. Copy its contents to the card root, replacing the existing files:
   - `autoexec.bin`
   - `ML/modules/lvgl_ui.mo`
   - `ML/modules/700D_115.sym` (700D), `70D_112.sym` (70D) or `6D_116.sym` (6D)

Install `autoexec.bin` and its matching `.sym` together. Copying a single file
from another camera or mixing versions can leave the camera unbootable.

For SD-card compatibility reports, see the Magic Lantern forum's
[Compiled list of card speeds](https://www.magiclantern.fm/forum/index.php?topic=12630.0).

## Screenshots

These are host-test renders, not camera captures.

![Quick landing](docs/images/quick-landing.png)

*Quick landing: six overlay toggles, Video OS, Settings and close.*

![Video OS Open Gate screen](docs/images/open-gate-focus.png)

*Video OS settings screen.*

![Screen overlay controls](docs/images/screen-overlays.png)

*Screen overlay controls.*

## Features

- Seven-tab Video OS menu: Exposure, Look, Recording / Media Setup, Audio,
  Screen, Preferences and My Menu.
- Real ML controls for Global Draw, Zebras, Focus Peaking, Magic Zoom, Ghost
  Image, Level Indicator, False Color, Histogram, Waveform, Vectorscope and
  Spotmeter.
- Shutter-angle control with ML shutter fine-tuning, camera-driven ISO choices
  and lens-driven aperture choices.
- Cropmark guides, REC/STBY notification, recording tally, and theme and language
  settings.
- Native LiveView top HUD with stereo audio meters, STBY/REC timecode, RAW badge,
  temperature and predicted write speed.
- Simplified ML settings menu for stock ML pages not covered by Video OS.

The supported capture baseline is **3:2 Open Gate / 3×3 MLV**. Crop Mood and
1×3 UHD are not included in this release. Use a fixed ISO, a lens aperture and a
selected shutter angle for manual movie exposure.

## Known limitations

- The 700D port is experimental. Use the normal 3:2 Open Gate / 3×3 mode.
- Some prototype rows, including parts of Expo Lock, Audio and Media, are not
  wired to camera settings. Use stock ML menus for anything not listed above.
- Cropmark drawing has been intermittent on the 70D. A half-shutter press may be
  needed before a guide appears.
- The cropmark guides are framing guides inset into the HUD-safe area; they do
  not exactly match the full recorded frame.
- 700D SD overclock: 160 MHz with the stock official-dev `sd_clock.mo` has been
  reliable. A 240 MHz trial was not.
- The recording tally is ON by default on the 700D; it is Opt-in on 70D and 6D.

## Build

The shared LVGL module is built once, then each camera core is built separately:

```sh
make -C modules/lvgl_ui -j8
make -C platform/700D.115 -j8
make -C platform/70D.112 -j8
make -C platform/6D.116 -j8
```

The host render/test harness is in
[`modules/lvgl_ui/host_test`](modules/lvgl_ui/host_test). It covers the menu
layout and settings calls; it is not a substitute for a camera test.

## Documentation

- [VIDEO-MENU-70D.md](VIDEO-MENU-70D.md) — implementation notes and settings keys
- [VIDEO-MENU-6D.md](VIDEO-MENU-6D.md) — 6D build notes
- [docs/ML-MENU-JAPANESE.md](docs/ML-MENU-JAPANESE.md) — Japanese menu support
- [docs/images/](docs/images/) — screenshots and previews

## Credits and licence

Video OS is built on the GPL-licensed [Magic Lantern](https://magiclantern.fm/)
codebase. Original Magic Lantern authors' notices and the GPL-2.0 licence are
retained. This fork is independent of the Magic Lantern project.
