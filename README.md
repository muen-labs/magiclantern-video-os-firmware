# Video OS for Canon EOS 700D, 70D, 6D and EOS M

Video OS is an independent Magic Lantern fork for the Canon EOS 700D (1.1.5),
70D (1.1.2), 6D (1.1.6) and EOS M (2.0.2). It adds a camera-style LVGL menu,
quick overlay controls and a native LiveView HUD.

**Download:** [700D / 70D / 6D v0.2.0](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-700d-70d-6d-v0.2.0) · [700D quick-landing v0.2.1](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-700d-v0.2.1) · [6D quick-landing v0.2.1](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-6d-v0.2.1) · [EOS M v0.1.2](https://github.com/muen-labs/magiclantern-video-os-firmware/releases/tag/video-os-eosm-v0.1.2)

**Experimental:** 700D and EOS M. The 70D and 6D are validated targets. EOS M uses a separate branch and release. See [EOS M instructions](EOSM-INSTRUCTIONS.md) for its controls and install files.

Not an official Magic Lantern release; see [DISCLAIMER.md](DISCLAIMER.md).

## Install

1. Back up the SD card.
2. Download the ZIP for your camera from the release.
3. Extract it to the card root, replacing `autoexec.bin`, `ML/modules/lvgl_ui.mo`
   and the matching `.sym`.

Never mix builds or files from different camera models.

## Controls

These shortcuts apply to the 700D, 70D and 6D. EOS M has its own HUD controls;
see the EOS M release above.

**Before using the shortcuts, set the Canon SET button assignment to OFF (or
Disable) in Canon Custom Controls.** This is required on the 700D, 70D and 6D.
Otherwise Canon handles SET first and the shortcut does not receive the press.

In Movie LiveView:

- **SET** — open the quick landing
- **Trash** — open the normal Video OS menu
- **Q** — Back / close
- **D-pad** — move the selection; **SET** — toggle or activate

The quick landing has **eight overlay toggles in a 4×2 grid** — Zebra, False
color, Focus peak, Magic Zoom (top row), Vectorscope, Histogram, Waveform and
Spotmeter (bottom row) — plus **Video OS**, **Settings** and **X** (close).
Turning Magic Zoom on from quick access also selects its Always On trigger.
The 700D and 70D support touch; the 6D uses the D-pad.

## Screenshots

![Quick landing](docs/images/quick-landing.png)

*Quick landing.*

![Video OS Recording / Media Setup screen](docs/images/open-gate-focus.png)

*Video OS with the blue selection accent.*

![LVGL settings menu](docs/images/simplified-movie-tab.png)

*ML settings rendered in LVGL.*

## Features

- Seven-tab Video OS menu: Exposure, Look, Recording / Media Setup, Audio,
  Screen, Preferences and My Menu.
- Live controls for ISO, shutter angle and fine-tuning, lens aperture, Zebras,
  Focus Peaking, Magic Zoom, False color, Histogram, Waveform, Vectorscope and
  other monitoring tools.
- Native top HUD with stereo audio meters, STBY/REC timecode, RAW badge,
  temperature and predicted write speed.
- Cropmark guides, REC/STBY notification, recording tally, theme and language
  settings.

The capture baseline is **3:2 Open Gate / 3×3 MLV**. Crop Mood and 1×3 UHD are
not included. On the **70D only**, an experimental 60p option switches to
Canon's native 720p60 5×3 readout (16:9 raw, 1832 × 616-class, needs a 1.67×
vertical stretch in post); it is not yet validated on a physical 70D. The same
70D-only experimental area includes the GPL **PUNCH5X** 1×/5× punch-in
(`punch5x.mo`, with REC5X's zoom-switch recorder change merged into
`mlv_lite.mo`). It works only in 1080p 24/25p, is driven by the Canon Magnify
button, and is inactive in the 60p mode.

## Limitations

- 700D is experimental; use 3:2 Open Gate / 3×3 only.
- 70D experimental 60p: 720p line-skipped raw only, needs a fast card/overclock
  and a 1.67× vertical stretch in post; real camera test still pending.
- 70D experimental punch-in (PUNCH5X + REC5X): 1080p 24/25p only; the recorded
  punch-in is ~3× while Canon's screen shows 5×; a few frames are dropped at
  each switch.
- Some prototype rows are not wired to camera settings; use stock ML menus for
  those.
- Cropmark drawing has been intermittent on the 70D; a half-shutter press may be
  needed first.
- The recording tally defaults to ON on 700D and opt-in on 70D/6D.

## Porting to another camera

Ports are welcome. Video OS is GPL-2.0, so you can fork it and adapt it for a
camera you own without asking permission first. A new port needs working
[Magic Lantern](https://magiclantern.fm/) support for that camera and firmware,
physical access to the camera for testing, and patience for hardware testing.

Start with [PORTING.md](PORTING.md), then open a
[camera port proposal](https://github.com/muen-labs/magiclantern-video-os-firmware/issues/new?template=port-a-camera.yml)
with your camera model and firmware version. The existing platform folders and
`modules/lvgl_ui` are the reference for how Video OS is put together.

Community ports are welcome. You can use a qualified name such as "Video OS
Community Port for EOS [camera]" if the title and README clearly say that the
port is unofficial. Plain "Video OS" and "Official Video OS" are reserved for
this project. See [NAMING.md](NAMING.md).

## More information

- [Magic Lantern forum — Compiled list of card speeds](https://www.magiclantern.fm/forum/index.php?topic=12630.0)
- [70D implementation notes](VIDEO-MENU-70D.md)
- [6D build notes](VIDEO-MENU-6D.md)
- [Japanese menu support](docs/ML-MENU-JAPANESE.md)

Build: `make -C modules/lvgl_ui -j8`, then
`make -C platform/700D.115 -j8`, `make -C platform/70D.112 -j8` or
`make -C platform/6D.116 -j8`.

## Credits and licences

Video OS is an independent, GPL-2.0 fork of [Magic Lantern](https://magiclantern.fm/).
Its LVGL settings menu builds on the LVGL menu work by
[anibarro](https://github.com/anibarro/magiclantern_simplified) and remains
GPL-2.0 as part of this fork. The LVGL graphics library is MIT licensed; its
licence is at `modules/lvgl_ui/lvgl/LICENCE.txt` and its copyright notes are at
`modules/lvgl_ui/lvgl/COPYRIGHTS.md`. Bundled fonts and their notices are in
`modules/lvgl_ui/fonts/`.
