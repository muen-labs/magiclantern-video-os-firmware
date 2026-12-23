# Video OS for EOS 70D, EOS 6D and EOS 700D — independent project

> [!IMPORTANT]
> **NOT ASSOCIATED WITH MAGIC LANTERN.** This is an independent,
> community-built project. It is not an official Magic Lantern release and it
> is not affiliated with, endorsed by, sponsored by, or associated with the
> Magic Lantern project, its maintainers, or its contributors. "Magic Lantern"
> is used only to identify the open-source codebase this project builds on.
> This project is also not affiliated with or endorsed by the camera
> manufacturer. Use at your own risk. See [DISCLAIMER.md](DISCLAIMER.md).

This is an independent, work-in-progress fork of the GPL-licensed Magic
Lantern codebase for the **EOS 70D** (firmware 1.1.2), **EOS 6D** (firmware
1.1.6) and, experimentally, **EOS 700D** (firmware 1.1.5). It adds a
camera-style, seven-tab LVGL settings menu and connects the controls to real
Magic Lantern settings.

[![Buy me a coffee — link placeholder](https://img.shields.io/badge/Buy%20me%20a%20coffee-link%20placeholder-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black)](#support-this-project)

> **EOS 6D port — 2026-12-21 (r6, 3:2-only baseline).** This tree also builds
> for **EOS 6D, firmware 1.1.6**: the same seven-tab Video OS menu and native
> top HUD, with the 6D's 1824 × 1216 3:2 readout and button (no-touch)
> navigation. Physical 6D boot and LVGL menu rendering have been observed.
> The experimental 1:1/1:3 crop presets were trialled and removed because
> their previews were not usable; the shipped readout is the normal
> **3:2 Open Gate / 3x3** baseline. Built and LVGL host-tested in both 70D
> and 6D modes. See [VIDEO-MENU-6D.md](VIDEO-MENU-6D.md).

> **EOS 700D experimental port — 2026-12-22.** The shared LVGL Video OS and
> native top HUD now build and run on **EOS 700D, firmware 1.1.5**
> (`700D.115`). This build also has the shared real lens-driven Aperture,
> camera-driven ISO and automatic shutter-angle fine-tuning controls. The
> recording tally is implemented in-core and defaults **ON for 700D only**;
> `Screen → Tally` can disable it. 700D remains experimental: use the normal
> **3:2 Open Gate / 3×3** MLV baseline only. Crop Mood and 1×3 UHD preview are
> not part of this release because mode switching was unstable on 700D.
> For SD overclock, use the stock official-dev `sd_clock.mo` and 160 MHz;
> the Video OS-tree `sd_clock.mo`/240 MHz combination was not reliable on the
> test card. See [RELEASE-NOTES-700D-20261222.md](RELEASE-NOTES-700D-20261222.md).

## Why this project exists

**Inspired by the EOS R5 C, this is a “hybrid” camera project.** Stills
stay on **stock camera firmware**, while video uses **Magic Lantern RAW Video
(MLV)**. It does not replace the camera's still capture or firmware. The Video OS
menu and its focus hierarchy take the **R5 C video menu** as their reference.

The **EOS 70D** was chosen as the first test camera because it was the only
established Magic Lantern RAW-video camera with **phase-detect autofocus
(PDAF / Dual Pixel CMOS AF) during recording** — a strong basis for a compact
hybrid rig. It is not the only ML camera with *any* autofocus in RAW today:
2026 experimental projects add contrast AF to the 5D Mark III and EOS M, but
those are unfinished third-party modules/forks outside this stable baseline.
To work around Magic Lantern RAW's limitations, the readout is **locked to
native 3×3 full-width Open Gate 3:2 at 1832×1222**. **14-bit lossless** is the
recommended production target for **B or C camera** work; the Data format
selector remains available for experiments. Unstable alternative readouts and
resolution experiments are not exposed. **Sustained-recording stability is
not yet verified** — no sufficiently long full-resolution take has been
recorded. The ML menu's green/amber write-speed colour is only a predictive
estimate, not proof of stable recording.

## SD cards tested on the 70D

The project's test camera has been used with these cards:

- **SanDisk Extreme Pro**
- **Lexar Professional 1067X** (UHS) — tested and confirmed working
- **Samsung EVO**
- **Samsung PRO Plus**

This is the card set exercised during on-camera testing, not a guarantee for
every capacity, revision or seller variant. Exact capacities and separate
throughput results are not recorded here yet.

Owner's field note: most UHS cards work, but UHS cards are more expensive.
That is practical guidance from testing, not a compatibility guarantee for
every UHS card.

> **Paused WIP snapshot — 2026-12-20.** This is not release-ready.
> The menu works, but LiveView cropmark drawing is still intermittent.
> See [Known bugs](#known-bugs).

Pause tag: `wip-70d-20261220`

Prototype: [muen-labs/magiclantern-video-os-design](https://github.com/muen-labs/magiclantern-video-os-design)

Detailed build notes: [VIDEO-MENU-70D.md](VIDEO-MENU-70D.md)

## Screenshots

These GitHub screenshots show the **blue selection accent** used by the
published build. Warning/advice text (and HUD temperature/peak colours) remain
orange.

### Cropmark guides — rendered preview

![Five Video OS cropmark guides](docs/images/cropmarks-preview.png)

Composite of the five actual 720×480 BMPs over a test frame. **This is a
preview, not a camera capture.** Academy, Cinemascope, Square, Vertical and
Widescreen all use a plain 2px red frame plus a 90% safe frame rendered as a
25% red dither.

### Tab-row focus — LVGL host-test render

![Top-level tab row active](docs/images/tab-focus-top.png)

Only one tab row looks active. Changing a top-level tab leaves the page
numbers neutral, keeps a quiet grey underline under the current page, and
makes the active icon a blue pill. Changing a page (shown in the Marker
picker below) makes that number and underline blue and turns the parent
icon into a grey pill. Navigation has three levels: Down moves from the icon
row to the numbered page row, and another Down reveals the blue item
outline on the first setting. Up from the first setting returns to the page
row, and another Up returns to the icon row. Left/Right changes top tabs on
the icon row and pages on the numbered row.

![Item outline revealed by Down](docs/images/row-focus-after-down.png)

### Merged RAW VIDEO page — LVGL host-test render

![Merged RAW page compact layout](docs/images/raw-video-merged-bottom.png)

Recording now has one compact four-row RAW VIDEO page: **RAW video** switch
as row1, then locked **Aspect ratio 3:2 Open Gate** with gray **1832 × 1222**,
**Frame rate** with 24p/30p choices, and **Data format**. The separate Frame,
Resolution, Quality and Sensor Mode rows were removed.

### Media — unwired custom Benchmark rows removed

![Media page with only Playback, SD Frequency and Access Mode](docs/images/media-no-benchmarks.png)

The custom UI's Benchmarks toggle and three actions were removed because they
only changed local state and never launched the benchmark. They did not
remove Magic Lantern's real benchmark module: `ML/modules/bench.mo` is on the
card together with `ML/SETTINGS/bench.en`, and the stock simplified menu's
**Modules** tab can now be reached to check/manage it. Media in the custom
Video OS shows only Playback, SD Frequency and Access Mode.

### Simplified ML menu — every stock tab stays reachable

![Stock Movie tab rendered by the simplified LVGL menu](docs/images/simplified-movie-tab.png)

![Stock Modules tab rendered by the simplified LVGL menu](docs/images/simplified-modules-tab.png)

After Back hands over from Video OS, the simplified menu is fully browsable.
Its Movie, Modules and later tabs remain stock ML instead of snapping back
to Video OS. Close the settings menu and press MENU again to reopen Video OS.
This lets you inspect module load state on the Modules tab.

### Marker picker — LVGL host-test render

![Marker picker](docs/images/marker-picker.png)

`Screen → CROPMARKS → Marker`. The menu shows friendly names and gray ratios,
with no `.bmp` extension. The files behind them are still
`Academy.bmp`, `Cinemascope.bmp`, `Square.bmp`, `Vertical.bmp` and
`Widescreen.bmp`.

### Shutter fine-tuning — LVGL host-test render

![Shutter fine-tuning](docs/images/shutter-fine-tuning.png)

Shutter fine-tuning now sits directly under **Shutter** on the Exposure tab.
Left/Right changes the real ML timer trim; the value shows the resulting
shutter speed instead of a raw offset. The host stub uses the 70D's 1/50
timer at 24p: +2 steps reads 1/49.9 (shown), +3 reads 1/49.8, and about +37
steps reaches 1/48.0 — the shutter the 70D cannot select directly.
**This is a host-test render; camera verification is still pending.**

### Screen overlays — LVGL host-test render

![Overlay controls](docs/images/screen-overlays.png)

The Screen tab exposes real ML overlay switches. Overlays, scopes and
REC/STBY notify are wired to their ML settings; this page is the entry point
for the monitoring stack.

### Vectorscope — accepted design prototype

![Vectorscope design](docs/images/vectorscope-prototype.png)

Premiere-style vectorscope design used by the prototype and
`src/vectorscope.c`: white outer circle and skin-tone axis, six hue targets
with paired outer/inner tilted boxes, white target polygon, labels, and a
centre crosshair. **This image is a prototype render**, not a native
always-on camera HUD capture.

## What this branch adds

- **Quick landing shortcuts on 700D, 70D and 6D:** in Movie LiveView, **SET**
  opens the LVGL quick landing and **Trash** opens the normal Video OS home.
  **Canon requirement:** assign the SET button to **OFF** in Canon Custom
  Controls (C.Fn III-4). This applies to all three cameras; otherwise Canon
  handles SET first and the ML shortcut does not receive the press.
- **camera-style LVGL menu** with seven tabs: Exposure, Look, Recording /
  Media Setup, Audio, Screen, Preferences (wrench), and My Menu.
- **Two-level tab focus**: the top icon row and the numbered page row never
  both look active. Changing a top-level tab leaves page numbers neutral with
  a grey underline under the current page (blue icon pill); changing a page
  makes the number blue with underline and turns the parent icon grey.
No item focus border appears on open or after changing tab/page. Down moves
  from the icon row to the numbered page row, then again to the first setting;
  that second Down reveals the blue outline around the current row. Up from
  the first setting returns to the page row, and another Up returns to the
  icon row. Left/Right switches top tabs on the icon row and pages on the
  numbered row.
- **Real ML wiring** for:
  - Global Draw;
  - Zebras, over/under thresholds, colour space and when-recording;
  - Focus Peaking + threshold, Magic Zoom, Ghost image, Level Indicator and
    False color;
  - Histogram + type, Waveform + size, Vectorscope and Spotmeter;
  - Shutter fine-tuning under Shutter (real ML timer trim; displays the
    resulting shutter speed, e.g. 1/50.0 → 1/49.9 at +2 steps on 24p);
  - Cropmarks master, Marker choice, Show in photo mode and Show in PLAY mode;
  - REC/STBY notify (`OFF`, Red Crossout, REC/STBY);
  - Tally (`videoos.tally.enabled` in core config, default OFF; native HUD
    red recording frame with the top line below the black header, no module).
  - Video OS accent theme: **Orange** (default), Dark Red, Dark Blue or Dark
    Green in Preferences → page 2 → Theme. Stored as `videoos.theme` in
    `lvgl_ui.cfg`. Only the Video OS renderer follows it; the simplified ML
    menus stay blue. Language sits beside Theme on the same page.
  - Startup HUD sync: the first custom top-strip draw now draws the stock
    bottom strip in the same BMP-locked pass, removing the visible boot delay
    before the bottom strip appeared. Normal later cadence is unchanged.
  - Shared Japanese language setting: Preferences → page 2 → Language now
    persists as `videoos.language` in `lvgl_ui.cfg`. In addition to Video OS,
    the simplified ML settings renderer translates setting names, choices,
    help and static warnings at display time. ML's original English strings
    remain the behavior keys. Dynamic numeric warning templates and custom
    pages are not covered yet. See `docs/ML-MENU-JAPANESE.md`.
- **Five custom cropmark BMPs** in `data/cropmks_videoos/`:
  - `Academy.bmp` — 1.37:1, 527×384
  - `Cinemascope.bmp` — 2.39:1, 720×301
  - `Square.bmp` — 1:1, 384×384
  - `Vertical.bmp` — 9:16, 216×384
  - `Widescreen.bmp` — 16:9, 683×384
- **Cropmark generator**: `tools/make_videoos_cropmarks.py`. The guides are
  plain red rectangles with one 90% safe frame in red 25% dither. They are
  centred in the HUD-safe band y48..431 so the full box stays visible between
  ML's top and bottom strips.
- **Stock ML stock cropmark cleanup**: the five stock photo-oriented BMPs were
  removed from the card and the Marker picker now lists only the five Video
  OS guides.

The cropmark BMPs are display-only. They never burn into recorded video.
Because ML's 8-bit BMP path supports binary transparency only, the 25%
opacity is approximated by a periodic red dither, not real alpha blending.

## Status

### Video OS and native HUD

- **70D.112 and 6D.116:** the shared custom Video OS renders on physical cameras
  and is the validated target pair. Both use native core rendering; LVGL is
  used for the settings surface.
- **700D.115:** experimental but working Video OS port. The custom LVGL menu
  and native HUD are compiled into the confirmed build (`autoexec.bin`
  `065d4869…`, module `cb873bbd…`). The same hardware checks are still
  required before treating it as production-ready.
- The native top strip is core code in `src/videoos_hud_native.c`: white-only
  L/R audio meters from live audio levels, STBY/REC and HH:MM:SS, RAW badge,
  live EFIC temperature and MLV Lite's predicted write rate. The stock
  coloured ML meter layer is suppressed while the native HUD is active, fixing
  blue/grey bars and text bleeding through the white meters. This core fix is
  installed on 70D and 6D and enabled for 700D in the current tree.

### Capture and exposure controls

- The supported readout is **3:2 Open Gate / 3×3 MLV**. Crop Mood is disabled
  by default; the experimental 1×3 16:9 UHD mode and its ×5 preview are not
  part of the stable Video OS surface.
- **Aperture:** editable. Choices come from the attached lens's reported raw
  aperture range and are written through `lens_set_rawaperture()` with live
  read-back and rollback on rejection.
- **ISO:** editable. Choices come from ML's native ISO table; D+ raises the
  minimum to ISO 200 and ML digital ISO gain is shown as equivalent ISO with
  its gain offset preserved. Writes use `lens_set_rawiso()`.
- **Shutter angle:** selecting an angle computes the nearest native camera shutter
  and automatically sets ML's fine-tuning timer offset. The manual fine-tune
  stepper remains available as a trim. Precision is approximate (the intended
  result is close to 180° → 1/48 s at 24p).
- **Recording tally:** in-core native border. It defaults **ON for 700D** and
  remains opt-in on 70D/6D; `Screen → Tally` toggles the persisted setting.
  Camera-confirmed on 70D/6D; 700D hardware confirmation is pending.
- **SD Frequency / Access Mode:** wired to `sd_clock`. On the 700D test card,
  160 MHz with the stock official-dev `sd_clock.mo` (`4f036196…`) was verified
  working; the 240 MHz trial dropped to about 17 MB/s, so 160 MHz is the
  documented setting. Restart is required after changing SD frequency.
- Themes, Japanese/English labels, cropmark guides, REC/STBY notification,
  waveform/vectorscope/histogram controls and the shared Simplified ML menus
  remain available as described below.

### Presentation-only / not yet wired

Other prototype rows such as **Expo Lock**, parts of the Audio/Media pages and
some Movie Tools remain presentation state and must not be relied on as real
settings. The proven manual path is the camera's **M** mode with a fixed numeric ISO,
Aperture from the live lens list, and a selected Shutter Angle. Use stock ML
menus for features not listed as wired above.


## Known bugs

### Current blocker — intermittent LiveView cropmark drawing

Observed on the 70D after the latest install:

- cropmarks sometimes do **not** appear until the shutter is half-pressed
  once;
- sometimes only some lines are painted — the full rectangle or the safe
  frame may be incomplete.

This persisted after the menu lookup fix, boot-time redraw request, thicker
2px dither and HUD-safe inset geometry. It is an intermittent LiveView
draw/refresh problem and the root cause has not yet been isolated. Treat
cropmarks as experimental until this is fixed.

### Fixes already in the tree

- The stock ML cropmark entry renamed itself to `Bitmap (n/N)`, which broke
  the custom menu's name lookup and left the picker stuck on Academy. The
  entry now keeps the stable name `Bitmap`.
- The cropmark task starts with `crop_dirty = 0`; a redraw is now requested
  after the directory scan so the first bitmap can appear at boot.
- Original full-frame guides had their top/bottom lines under ML's HUD
  strips. All guides are now inset into the visible HUD-safe area while
  preserving their ratios.
- The simplified LVGL ML menu's top-right X sent the 70D touch tap through
  Q/BACK into the first row instead of exiting. Q/BACK at its top level now
  calls `gui_stop_menu()`; submenus and help still go back one level.
- Selecting the simplified menu's stock **Movie** or **Modules** tab no
  longer snaps back into Video OS. The home screen is latched only on a
  fresh menu open; Back hands over fully, so benchmark/module settings can
  be inspected. Close and reopen the menu to return to Video OS.
- Conditional child rows (Marker, Zebra tuning, etc.) no longer get an
  extra 16px label indent. All page labels now share the same left edge and
  the value column stays aligned.
- Safe-frame dither was too faint at 1px; it is now 2px wide at the same
  nominal 25% coverage.

### Other limitations

- The five guides are scaled into the HUD-safe band and are therefore not
  the exact full recorded pixel extent. They are framing guides only.
- `crop.enable=1` and Global Draw must be on for cropmarks to draw.
- A half-shutter temporarily clears overlays by design; distinguish that
  from the current "half-press makes it appear" bug.
- 70D.112 and 6D.116 are camera-validated targets. The 700D.115 port is
  experimental and the new exposure editors/tally still need dedicated
  700D hardware verification. Do not install one camera's `autoexec.bin` or
  symbol file on another model.
- The working tree includes development-only experiments and stock modules;
  they are not all part of the Video OS menu.

## Repository guide

| Path | Purpose |
|---|---|
| [modules/lvgl_ui/](modules/lvgl_ui/) | camera-style LVGL menu, menu data, i18n, host tests |
| [src/vectorscope.c](src/vectorscope.c) | Vectorscope renderer |
| [src/cropmarks.c](src/cropmarks.c) | Stock bitmap cropmark engine plus fixes |
| [data/cropmks_videoos/](data/cropmks_videoos/) | Five 720×480 palette-indexed BMP guides |
| [tools/make_videoos_cropmarks.py](tools/make_videoos_cropmarks.py) | Reproducible cropmark generator |
| [VIDEO-MENU-70D.md](VIDEO-MENU-70D.md) | Exact wiring, settings keys, addresses and test notes |
| [docs/images/](docs/images/) | Screenshots and previews used above |

## Testing

The LVGL host test renders every menu page to 720×480 PPMs and asserts the
settings writes. Build/run it from the module's `host_test` directory:

```sh
make -j4
./build/host_test out
```

The last host run passed (`PASS`) with no unhandled l8 pixels or unused draws.
That does not cover the LiveView refresh bug above — that requires camera
testing.

On a prepared card use the matching core and symbol pair:
`autoexec.bin`, `ML/modules/lvgl_ui.mo` (`cb873bbd…` in the current tree), and
`ML/modules/70D_112.sym`, `ML/modules/6D_116.sym` or `ML/modules/700D_115.sym`
for 70D, 6D or 700D respectively. Keep `crop_rec` disabled for this baseline.
The 70D pause-test card had `crop.enable=1`, `crop.movieonly=1`, `crop.index=0`
(Academy).

## Support this project

> **Placeholder — link coming soon.** The project owner's Buy Me a Coffee URL
> has not been added yet. Replace `YOUR_BMC_USERNAME` with the real handle
> and remove this note before sharing the link. The badge at the top links
> to this section until then.

**☕ [Buy me a coffee](https://www.buymeacoffee.com/YOUR_BMC_USERNAME)**

## Credit and licence

**NOT ASSOCIATED WITH MAGIC LANTERN.** This is an independent fork; see
[DISCLAIMER.md](DISCLAIMER.md).

Magic Lantern is an independent, GPL-licensed open framework that runs
alongside stock camera firmware. This fork keeps the original ML authors' notices
and GPL-2.0 licensing. Upstream project: [Magic Lantern](https://magiclantern.fm/).
