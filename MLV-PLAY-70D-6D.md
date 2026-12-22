# MLV Player refresh — EOS 70D / EOS 6D port

This is a port of the `mlv_play2` playback work from
[`anibarro/magiclantern_simplified`](https://github.com/anibarro/magiclantern_simplified/tree/mlv_play2)
to this independent EOS 70D / EOS 6D Video OS tree. Upstream head at import:
`de5c645bd` (2026-12-18), a merge of `feat/mlv-play-modern-controls` and
`fix/mlv-play-first-pass-audio`.

## What was ported

The complete upstream `modules/raw_video/mlv_play/` source at that head was
imported into the existing module directory, together with the host renderer
test (`tests/mlv_play/test_mlp_render.c`, `build_tools/test_mlp_render.py`).
No core source changes were needed. The module builds cleanly against this
tree's current core headers and links against both the current 70D and 6D
symbols. The same camera-independent `mlv_play.mo` serves both cameras.

The playback refresh includes:

- the new playback control bar with a timeline, Prev / Pause / Next / Color /
  All-or-Exact / Del / Grid / Exit controls;
- a pause-first clip browser, thumbnail grid, clip metadata, delete
  confirmation, and full-screen picture;
- seek, frame stepping and real-time / all-frames modes;
- a new CPU renderer (`mlp_render.h`) for packed 10/12/14-bit and 16-bit raw
  frames, with precomputed gamma tables and display-column layout;
- optional 16-bit output from ML's lossless decoder for compressed clips;
- EOS M 2.0.2 hardware acceleration: image-engine RAW develop, hardware
  resizer, double-buffered LCD output, and clip audio through the camera's
  sound driver.

### What runs on the EOS 70D / EOS 6D

The hardware-specific paths are guarded inside the imported headers with
`is_camera("EOSM", "2.0.2")`: `mlp_engine.h`, `mlp_resize.h`, `mlp_dbuf.h`,
`mlp_audio.h` and the touch code in `mlp_ui.h`. That guard was already in the
upstream source. On the 70D and 6D those helpers disable themselves and the
player uses the new **CPU renderer** with the same new UI and key controls.
The new renderer replaces the old preview path for packed
10/12/14/16-bit frames and is not EOS-M specific.

The 70D and 6D have no touchscreen, so the touch-only EOS M interactions do
not apply. Use the camera keys:

- **SET** shows the control bar; **Q** toggles it; Left/Right move the focus
  and SET activates the focused control.
- **Up** selects the timeline handle; Left/Right step it (one frame while
  paused, one second while playing); the wheel steps by one second.
- The wheel Left/Right chooses the previous / next clip.
- **INFO** toggles clip details; **TRASH** asks before deleting.
- **PLAY** while in Live View opens the latest recording paused.

These key paths are the upstream generic ones and compile for both cameras.
The touch path remains EOS M only. No 70D- or 6D-specific hardware addresses
were reverse engineered, so on these cameras the EOS M image-engine,
resizer, double-buffer and SoundDev audio accelerations are **not enabled**;
playback is CPU-rendered and silent. The new renderer/UI are the substantive
port on both cameras.

## Verification

- `make -C modules/raw_video/mlv_play -j8` for the 70D tree: **PASS**, no
  warnings. Module: 96,744 bytes. The 6D core also builds against the same
  camera-independent module; imports resolve against the 6D symbol file.
- `python3 build_tools/test_mlp_render.py`: **all ok** (10/12/14/16-bit
  packed extraction, LUTs, gamma, YUV conversion, and rendered UYV lines).
  This is the upstream host test for the generic CPU renderer.
- LVGL host test still **PASS** in 70D mode.
- Module dependency check against the 70D symbol file: every import resolves
  except `lossless_decompress_raw`, which comes from `silent.mo` exactly as it
  did in the old MLV player. `silent.mo` is part of the normal ML module set.
- **On-camera EOS 70D (initial):** the new UI and playback run; the user
  reports a large improvement. The full-color CPU path is still render-bound
  in a diagnostic timing run (~109 ms per frame for 1832x1222 14-bit LJ92),
  so 24 fps colour will need more work. **EOS 6D: not yet tested on camera.**
  In particular the new key-driven UI and compressed-clip 16-bit decode need
  a 6D camera test.

## Install / test on a 70D or 6D card

The delivered `ML/modules/mlv_play.mo` is the 70D/6D-built module (the same
binary serves both); add an empty `ML/SETTINGS/mlv_play.en` so Magic Lantern
loads it at boot. Keep `silent.mo` on the card (normal ML module). No
`mlv_play.cfg` is required for a first test; defaults are used.

1. Power the camera off and back up the card.
2. Replace `ML/modules/mlv_play.mo` with the delivered module and add
   `ML/SETTINGS/mlv_play.en`.
3. Boot, record a short MLV clip (or use an existing clip), then press PLAY in
   Live View. The player should open the latest clip paused with its control
   bar/info.
4. Try SET to show the bar, Left/Right to move focus, Up for the timeline,
   wheel for previous/next clip, and INFO.
5. Leave the camera's `mlv_play.cfg` at defaults for the first test. The EOS
   M hardware-related `play.*` options can remain at their defaults; on 70D
   the matching helpers are disabled at runtime.

If the module does not load, check `ML/LOGS` and confirm `mlv_play.en` exists
and that the card's core/symbol file matches this tree (or is the previous
70D core, against which the new module's imports also resolve). To roll back,
restore the old `ML/modules/mlv_play.mo` and remove `mlv_play.en`.

## Source and credit

Upstream: `anibarro/magiclantern_simplified`, branch `mlv_play2`, commit
`de5c645bd`. The module-level notes from that branch (`MLP.md` in the module
directory) describe the EOS M 2.0.2 hardware research and are kept for
reference. The hardware-specific addresses are not used on the 70D.

Licensing remains GPL-2.0-or-later, as in the imported MLV Player sources.
**This project is independent and NOT ASSOCIATED WITH MAGIC LANTERN** — see
[DISCLAIMER.md](DISCLAIMER.md).

## First 70D CPU optimization attempt (2026-12-21)

The on-camera diagnostic log shows full-color CPU rendering at about 109 ms
per 1832×1222 14-bit LJ92 frame (reader waiting 61 ms for the render task),
so the CPU renderer is the first target. `mlv_play.mo` for this test is built
with:

- the gray/color branch hoisted out of `mlp_render_line`'s per-word loop;
- per-module `-O3 -funroll-loops` (the rest of ML uses size-oriented `-Os`),
  with `-Wno-error=stringop-truncation` for two pre-existing warnings enabled
  only at this optimization level.

The test module is 132,096 bytes (SHA-256
`85798083e937b6afa73e36f113be69199903eff05ad026c29a11570fdf1203bb`)
and its imports resolve against the card's 70D symbol file. The card
`mlv_play.cfg` for this run is `play.quality=0`, `play.exact_fps=0`,
`play.engine=0`, `play.hw_resize=0` (full-color, all-frames CPU path).
**This is not yet camera-verified**; compare playback speed with the
previous non-optimized module (96,744 bytes).

## raw_twk hardware-path trial (2026-12-22)

The existing ML `raw_twk` module was built for the 70D and enabled alongside
the optimized `mlv_play` to see whether its EDMAC path could take over the
colour conversion. The user's on-camera result was **"same or slightly
worse"**. `raw_twk` is not an image-engine develop/resizer port: on this path
it only does hardware unpack (skipped when Canon's decoder already produces
16-bit output) and then uses its older CPU `bpp16_to_yuv` loop. It was
disabled again (`raw_twk.en` removed); the inactive module was kept on the
card for reference. No new crash log was produced.

## Second 70D CPU renderer pass (2026-12-22)

The next pass stays on the CPU and adds two opt-in options (both default 0,
so the stock behaviour on other cameras is unchanged):

- `play.fast_color = 1` — **16-bit colour at 2×2 lower resolution**. One
  RGGB cell is rendered per two UYVY words (both words duplicated), and every
  other display line is computed and copied to the next row. The OSD quality
  label shows `color+`. Only used for 16-bit colour with valid columns; other
  formats fall back to the full renderer.
- `play.async = 1` — use the MLP6 asynchronous LJ92 decoder task on the 70D
  without enabling the EOS M image engine. It needs a second decompression
  buffer; if the allocation fails, playback silently stays on the synchronous
  reader path.

The normal 16-bit colour path was also tightened: aligned 32-bit loads fetch
(R,G) and (G,B) pairs, and the 10-bit LUT holds one interleaved entry per
bucket with both gamma curves and pre-multiplied Y contributions. U/V use the
difference form `(B-Y)*577>>10`, `(R-Y)*730>>10`; against the original
integer renderer the host test measures at most 3 LSB error (1 LSB on the
test image). Gray and packed 10/12/14-bit paths still use the original
`mlp_render_line` function, now with the 10-bit shared LUT.

Host verification: `python3 build_tools/test_mlp_render.py` passes, including
the new 16-bit fast-path comparison and the duplicate-word check. ARMv5TE
module build succeeds (two pre-existing strncpy warnings only). A qemu-arm
microbenchmark (20..100 frames, 1832×1222 source, 720-wide LCD, relative
only) measured generic 117 ms / fast16 79 ms / fast16 half-2×2 39 ms /
gray 67 ms per 100 frames. Camera feedback is still needed; the card trial
uses the diagnostic build (see deliverable notes) so `ML/LOGS/MLP.LOG`
records the returned fps and an `MLP52 opts: fast_color 1, async 1` line.

Test module installed on the 70D card (diagnostic, 150,324 bytes, SHA-256
`39ffcf7202fb653dcc0bdb18286687c2786ccf3cf0e573270439c2fdc50df798`); clean
non-diagnostic build is 133,608 bytes, SHA-256
`fa3375849907d8c21ae32032f832c7aabcc800b61629620937eb0acf266053c7`.
The card `mlv_play.cfg` has `play.engine=0`, `play.hw_resize=0`,
`play.fast_color=1`, `play.async=1`.

### User result and 6D preparation (2026-12-22 ~00:22)

On the 70D the user reported the pass-2 trial **"very smooth now — a little
sped up looking but smooth"**. The sped-up look is all-frames mode
(`play.exact_fps=0`): frames are shown as fast as the CPU can produce them.
`play.exact_fps=1` paces playback to the clip's recorded fps (skipping
frames when behind). The user tested it and said **"0 flag was better"**;
the diagnostic log also showed an exact1 run at 8.2 fps versus 10.5 fps
with exact0 in the comparable run. The 70D card was restored to
`play.exact_fps=0`.

The same clean/diagnostic modules and flags were prepared for the 6D in
`deliverables/video-os-6d-mlv-play2-opt2-20261222/` (imports checked against
`6D_116.sym`: all resolve; `lossless_decompress_raw` still comes from
`silent.mo`). When the card was inserted for installation it reported
`Magic Lantern 2026-12-22.700D.115` with `700D_115.sym` (and the original
48,120-byte `mlv_play.mo`), so it was a 700D card and was left untouched.
The actual 6D card was then verified (`Magic Lantern 2026-12-21.6D.116`,
`6D_116.sym` matching the r8 build) and given the same diagnostic module
and trial config (`fast_color=1`, `async=1`, `engine=0`, `hw_resize=0`);
its trial was ejected after installation. The 6D camera test is pending.
