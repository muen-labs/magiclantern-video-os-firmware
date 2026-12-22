# Video OS for EOS 700D — native HUD, exposure controls and in-core tally (trial)

Build date: 22 December 2026. Target: EOS 700D firmware 1.1.5 (`700D.115`). Status: experimental; hardware confirmation of this update pending.

- Enabled `FEATURE_VIDEOOS_HUD_NATIVE` for 700D (`platform/700D.115/features.h`), bringing the shared native top HUD into `autoexec.bin`.
- The shared HUD meter-layer fix applies: the stock coloured ML audio meter is suppressed while the native HUD is active; only the native white L/R meters, STBY/REC timecode, RAW, temperature and write estimate are drawn.
- Recording tally is implemented in core and defaults ON for 700D only. `videoos.tally.enabled=1` by compile-time default; Screen -> Tally can toggle it. The border is painted only while RECORDING.
- Includes the Video OS aperture, ISO and shutter-angle controls built for the shared 70D/6D branch. Aperture and ISO are editable against live camera/lens APIs; shutter angle computes the nearest base shutter plus ML fine-tuning timer offset.
- Crop Mood remains disabled: normal 3:2 Open Gate / 3x3 MLV is the supported baseline.
- Install: matching autoexec.bin + 700D_115.sym + common lvgl_ui.mo. Back up the previous card first.

Artifacts:
- `autoexec.bin` SHA-256 065d48698534f987336e933e17894302af86317e2b80482db4d92f0dcea8a323
- `700D_115.sym` SHA-256 0ad0d76c0636c86efaac9183afb867c25f79bfb29dcfda573c54b3a28d13b6de
- `lvgl_ui.mo` SHA-256 cb873bbd00970531a573766279c4f2eccc2098b86f93c6831671f08d23415c27

Source commit 0a464ade1 on `feature/700d-videoos-full`.

## SD overclock follow-up — verified working configuration

After the native-HUD update, SD overclock was re-verified with the **stock official-dev `sd_clock.mo`**, SHA-256 `4f03619687079cede2ba28f0a85cebad195a3edefae95ce34866ab82b92b9e24`, and `sd.sd_overclock = 1` (**160 MHz**). User-confirmed overclock works again in this configuration.

A 240 MHz trial on this card dropped to about 17 MB/s and changed the saved setting; 160 MHz with the stock module is the known-good 700D setup. Keep `sd_clock.mo` from official dev rather than the Video OS tree build when diagnosing SD speed.
