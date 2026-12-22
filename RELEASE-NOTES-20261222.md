# Video OS for EOS 70D / 6D — exposure controls and native HUD cleanup

**Build date:** 22 December 2026  
**Targets:** Canon EOS 70D firmware 1.1.2 (`70D.112`) and EOS 6D firmware 1.1.6 (`6D.116`)  
**Status:** experimental / prerelease

> **Not associated with Magic Lantern or Canon.** This is an independent Video OS build on the Magic Lantern codebase. Back up the card before updating. Use the matching firmware folder and symbol file for each camera.

## Highlights

### Real aperture control from the lens

The Aperture row is no longer a fixed prototype list.

- Choices are built from `lens_info.raw_aperture_min/max` reported by the attached lens.
- Values are labelled through ML's Canon aperture table.
- Selecting a value writes `PROP_APERTURE` through `lens_set_rawaperture()` and rereads the live lens state.
- Values the camera rejects are rolled back to the actual aperture with an on-screen message.
- The displayed value mirrors aperture changes made with Canon's own controls.
- Only chipped lenses can be adjusted, matching ML's native shutter/aperture rules.

### Real ISO control, with D+ and ML gain awareness

The ISO row now uses ML's actual Canon ISO table.

- Round/native stops and intermediate low-gain ISOs come from the camera/ML table, not a Video OS preset list.
- **D+ / Highlight Tone Priority:** the minimum becomes ISO 200 and the row shows `D+`.
- **ML digital ISO gain:** choices show the resulting equivalent ISO, preserve the gain offset, and display the gain in EV beside the row.
- Selecting a value calls `lens_set_rawiso()` and refreshes from `lens_info.iso_equiv_raw`.
- Rejected values restore the actual ISO.

### Automatic shutter-angle fine-tuning

The Shutter row now performs the manual ML fine-tune calculation for the selected angle.

- Target exposure is computed from the active movie frame rate: `angle / 360 / fps`.
- Video OS chooses the nearest valid Canon base shutter.
- It clears the previous trim, reads the resulting sensor shutter timer, and computes the nearest fine-tuning offset in timer ticks.
- The offset is limited to ML's supported `-500...+500` range.
- The manual Shutter fine-tuning row remains available for optional final trim.
- Current angles: 180°, 90°, 45°, 270°, 360°. Precision is intentionally approximate; "180°" at 24p should land near 1/48 s.

### Native HUD meter contamination fixed on both cameras

The native Video OS header draws its own white-only audio meters. ML's stock coloured audio-meter renderer was still running concurrently and leaking blue bars, grey peaks and dB text through the header.

- The stock audio-meter painter is now skipped whenever the native Video OS header owns the LiveView top strip.
- Native white meters continue drawing from live audio levels.
- The native header remains a core-level BMP overlay: black 720×32 strip, L/R white meters, STBY/REC and HH:MM:SS, RAW badge, EFIC temperature and estimated write speed.
- This fix requires the updated core `autoexec.bin`; replacing `lvgl_ui.mo` alone is not sufficient.

## Included Video OS capabilities

- Canon-style LVGL settings UI for 70D/6D with 3:2 Open Gate / 3×3 baseline.
- Native top LiveView header with white audio meters, recording state/timecode, temperature, RAW status and estimated write speed.
- Editable lens-driven Aperture, camera-driven ISO and automatic shutter-angle setup described above.
- Persistent Video OS accent themes and Japanese/English menu support from the shared Video OS line.
- Optional recording tally and existing overlay/cropmark tools.
- Simplified ML menus remain reachable for settings not exposed in Video OS.

## Build artifacts

| Camera | Artifact | SHA-256 |
| --- | --- | --- |
| 70D | `autoexec.bin` | `d8d1f02cdd15f8bc422984138c66e7111bf13151ff012a7b3c4a72ccaf974bcc` |
| 70D | `70D_112.sym` | `88f137581e423dad8c1be901f65f2360f45c6ecfb9ed494c419ddea9861695ee` |
| 6D | `autoexec.bin` | `6e3c7910c764226a7738748cc5af0052801d081c632d4022e5d60611a4d3695c` |
| 6D | `6D_116.sym` | `fcb73ae78cd35a8a1655f687d23b48b20487f531f5ad21b664c8586e53ac5585` |
| both | `lvgl_ui.mo` | `cb873bbd00970531a573766279c4f2eccc2098b86f93c6831671f08d23415c27` |

The core and symbol files must be installed as a matching pair. Do not mix 70D and 6D artifacts.

## Update notes

1. Power off the camera and back up the card, including `ML/SETTINGS` and recordings.
2. Replace `autoexec.bin` with the matching camera build above.
3. Replace `ML/modules/70D_112.sym` or `ML/modules/6D_116.sym` with its matching symbol file.
4. Replace `ML/modules/lvgl_ui.mo` with the common module above.
5. Keep `crop_rec` disabled. This release's usable baseline is normal 3:2 Open Gate / 3×3 MLV; the 1×3 Crop Mood experiments remain separate and are not part of this update.
6. Reboot and verify the Video OS screen and the native top header. For playback, use the separately validated `mlv_play2` build and keep its configuration appropriate for the camera.

## Verification status

- Both 70D and 6D images build cleanly; Video OS module imports resolve against both symbol tables.
- Camera-confirmed: Video OS renders on 70D and 6D, and the native HUD meter-layer cleanup is reported working on both after installing the updated cores.
- Aperture, ISO and shutter-angle controls are compiled, linked and installed, but their final on-camera behaviour (including lens-specific rejection paths and D+/ML-gain presentation) still needs dedicated verification.
- Sustained RAW recording, long-take thermal behaviour, HDMI and card-speed endurance are not certified by this note.

## Known limits

- Aperture choices are derived from the lens's reported raw min/max plus Canon-compatible stop increments. An unusual lens may reject a candidate; Video OS then restores the actual value.
- ISO choices follow ML's table and current D+/digital-gain state. ML digital ISO gain is an advanced exposure-override feature and can produce equivalent values beyond the basic Canon list.
- Shutter-angle precision is limited by the nearest Canon base shutter, integer timer ticks and the ±500 tick fine-tune range. Treat the displayed angle as the target; verify critical shots with the resulting shutter readout.
- Only the 3:2 Open Gate / 3×3 capture baseline is usable in this release. Crop Mood 1×3 UHD preview and mode-switching remain experimental and unstable on 700D-class testing.
- Other rows in the custom UI may still be presentation-only. In particular, do not rely on the Video OS **Expo Lock** row yet; use Canon's own manual mode/AE lock or stock ML controls. Set the mode dial to M and choose a fixed ISO to disable auto exposure for movie recording.
- Experimental software; no affiliation with Magic Lantern or Canon.

## Source and packages

- Repository: <https://github.com/muen-labs/magiclantern-video-os-firmware>
- Branch: `feature/700d-videoos-full` (contains the shared 70D/6D changes despite the historical branch name)
- Core HUD meter fix commit: `43eaeaf00`
- Automatic shutter-angle commit: `8095ff077`
- ISO control commit: `43980affb`
- Aperture control commits: `2d90b0f4e`, `f8a4e45f7`

The SD-card payloads and camera-specific backups are kept outside git under `deliverables/` and `backups/` in the project workspace.
