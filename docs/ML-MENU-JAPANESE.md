# Simplified ML settings menu — Japanese pass

Status: implemented in `modules/lvgl_ui`, host-tested, ARM module built.
The first translations are **AI-drafted**, not reviewed by a native Japanese
speaker. Technical testing passes; wording can be refined from camera feedback.

## Behaviour

- Preferences → page 2 → Language selects English or 日本語. The choice is
  stored as `videoos.language` (0 English, 1 日本語) in `ML/SETTINGS/lvgl_ui.cfg`
  and restored when `lvgl_ui` initializes. No reboot is needed to switch.
- The setting applies to both renderers. Video OS already had its own table;
  its tab names were shortened where needed for the ML tab width:
  Audio → 音声, Overlay → 重ね表示, Focus → ピント, Modules → 拡張機能,
  File Manager → ファイル.
- The simplified ML menu is translated **only at display**, centrally after
  `lvgl_font_to_utf8()` in `set_text_if_changed()`. The ML menu tree keeps its
  original English names, choices and values, so callbacks, comparisons,
  overlay property names and camera writes are unchanged.
- ML's symbol font bytes (SYM_*) still convert before the Japanese lookup;
  translating beforehand corrupted UTF-8 into question marks (caught by the
  host screenshot and fixed).
- **Boot readout sync:** a saved `videoos.language=1` activates Japanese at
  module init, but the Language picker is initialized from the English
  prototype values. `sync_overlay_values_from_camera()` now writes the real
  selected language into that row as the menu is built, so first boot shows
  Japanese text with 日本語 already selected. Host test `HOST_BOOT_JAPANESE=1`
  reproduces the saved-language boot state and asserts both active translation
  and the picker readout. Switching the row now only changes the value as
  expected (and saves it).

## Coverage

The Japanese table grew from 339 to **932 entries**: 593 new display strings
plus the existing Video OS catalogue. Invariant technical identifiers,
equally-spelled units and proper names were left unchanged where appropriate.
The extracted English strings were filtered against the compiled 70D core
binary so the catalogue targets strings actually linked into the camera build.

![Simplified ML Expo screen in Japanese](images/ml-menu-japanese.png)

| Surface | Coverage |
|---|---|
| Stock ML setting names | 308 strings extracted; translated where human-facing |
| Primary help text | 220 strings |
| Secondary help (`help2`) | 23 strings |
| Static warnings | 45 complete warning sentences |
| Common choice/option labels and ML root tab names | 70 terms incl. shared ON/OFF/Auto etc. |
| Dynamic formatted warnings | **Not complete**: 28 `printf`-style templates still display in English unless the final text matches a static entry |
| ML module custom pages (`update_page` bodies), module-provided/dynamic status strings | **Not complete**; exact translated strings work, arbitrary page text stays as supplied |

No English was introduced into camera behavior keys. Missing lookup keys fall
back to the original English text, so untranslated rows remain usable rather
than blank.

## Fonts and size

- `japanese-chars.txt` now contains **554 glyphs** (was 363).
- `MPLUSRounded1c-Medium-subset.ttf` was regenerated from the full 3.3 MB
  upstream font under the existing SIL OFL licence; the tracked subset is
  about 209 KB.
- `ttf_font.py` now emits Japanese glyphs at 18, 20, 22, 24 and 28 px. The
  simplified ML renderer uses 20 px normal rows, 24 px low-resolution rows and
  28 px close/title text, so limiting Japanese to the old three sizes left
  ML labels blank/boxed.
- ARM `lvgl_ui.mo`: **648 KB**, `ca64214d228e465cced5f64fdeea087f89ea5b3e747997793e6545cd1dba9d4c`
  vs about 402 KB before. Text/rodata section reports about 555 KB of code/data.
  This adds roughly 246 KB RAM/load footprint; camera memory and redraw speed
  still need on-device confirmation. English mode uses the same module.

## Verification

- Host test PASS, including explicit Japanese lookup checks for new ML strings,
  language save count/value, fallback to English for an unsupported locale,
  and `37b_simplified_ml_japanese`: a simplified Expo screen with Japanese
  tabs, setting names, values and help. The Japanese Video OS frames also pass.
- The screenshot exposed and verified two fixes: UTF-8 conversion order and
  top-tab names that were too wide for the 88 px label area.
- The ARM module retains the three-entry module config table (theme, language)
  and resolves against the accepted 70D/6D core syms.

## Remaining work

1. Native-speaker review and terminology polish, especially abbreviations and
   camera-specific terms.
2. Translate the 28 formatted warning templates with proper placeholders
   (rolling-shutter, write-speed, intervalometer, module status, etc.).
3. Translate custom page bodies or convert dynamic module status messages to
   message IDs. Those are display-level follow-ups and do not affect the
   setting engine.
4. On-camera check of 6D/70D memory headroom, Japanese tab widths, help line
   wrapping and persistence across reboot.
