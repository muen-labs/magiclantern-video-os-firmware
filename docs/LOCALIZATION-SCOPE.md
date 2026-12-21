# Scope — complete Video OS localization

> **Status note:** All-25-language scope is on hold. A separate, narrower
> Japanese pass now covers the simplified ML settings renderer as well as the
> existing custom Video OS table; see `docs/ML-MENU-JAPANESE.md`. The matrix
> below remains the scope for all other Canon languages.

**Target:** every user-visible text in the custom Video OS menu, selectable in
all **25 Camera menu languages listed for the EOS 70D and EOS 6D**. This is a
scope, not an estimate of translation accuracy or a delivery promise for a
particular language.

The 25-language list was checked against Canon's published 70D/6D
specifications (for example the [70D specification](https://www.canon.hu/for_home/product_finder/cameras/digital_slr/eos_70d/specifications/)
and [6D specification](https://www.canon.fi/for_home/product_finder/cameras/digital_slr/eos_6d/specifications/)).
The current menu offers only English and 日本語.

## Language matrix

| Group | Languages | Status/cost |
|---|---|---|
| Existing | English, 日本語 | English source/fallback; Japanese table exists |
| Latin, expanded | Deutsch, Français, Nederlands, Dansk, Português, Suomi, Italiano, Norsk, Svenska, Español, Polski, Čeština, Magyar, Română, Türkçe | 15 new locales; accents/diacritics and longer strings |
| Greek | Ελληνικά | 1 new locale; additional Greek glyphs |
| Cyrillic | Русский, Українська | 2 new locales; additional Cyrillic glyphs including Ukrainian і/ї/є/ґ |
| CJK/Korean | 简体中文, 繁體中文, 한국어 | 3 new locales; hundreds of new glyphs, substantial memory work |
| Complex shaping / RTL | العربية, ไทย | 2 new locales; Arabic joining + RTL and Thai combining marks are a dedicated rendering problem |

**Total: 25 languages = 2 existing + 23 new.**

## Current baseline and size

- `modules/lvgl_ui/canon_i18n.c`: one sorted English→Japanese table with
  **339 entries**. **310** have different Japanese text; **29** are deliberately
  invariant technical strings (for example `24p`, `ISO`, `SDR104`, `f/2.8`,
  `HDR ISO A`, `Open gate 3:2`).
- About **310 semantic strings × 23 new locales = 7,130 translated segments**
  for the existing catalogue, before review and before filling gaps below.
- `canon_i18n_set_language()` recognizes only `English` and `日本語`; the
  choice is runtime-only and is not persisted today. Unsupported names fall
  back to English.
- The Language picker currently has two choices. The menu has six visible
  option slots with scrolling; a 25-entry picker needs explicit first/last,
  page-step and wrap testing.
- Current font generator embeds ASCII, fixed symbols/icons and a small set of
  Japanese glyphs at 18/22/28 px. It does not contain the full multilingual
  character sets.
- Current module is about 402 KB on disk; the i18n object alone is about
  25 KB of text/rodata for two languages. A naive 24-locale array plus CJK
  fonts could add hundreds of KB to megabytes and is not assumed viable.

## Coverage

### In scope

1. **All custom Video OS menu text:** seven tab titles, page headings, all 75
   row labels and help text, 228 option labels/details, readout captions and
   footer hints.
2. **Dynamic text:** save confirmations, “already selected” notes, apply
   failures, fallback warnings and formatted values such as steps/units.
   Current code constructs several of these with `snprintf()` and displays
   them without passing through `canon_i18n()`; those gaps must be converted
   to message IDs/templates, not just added to a table.
3. **Language picker:** all 25 endonyms visible and selectable, with a clear
   current-language indicator. The picker itself must render before all its
   languages’ body text is loaded.
4. **Persistence:** store a locale ID in `lvgl_ui.cfg` (for example
   `videoos.language`), restore it at boot and save on selection. Missing,
   corrupt or not-yet-installed catalogues fall back safely to English.
5. **Layout:** translated labels fit their real text, not the English byte
   length. Cover truncation, wrapping/abbreviation policy, long German and
   Cyrillic words, CJK line height/punctuation and right-to-left layout.
6. **Fonts and licensing:** ship/subset fonts for every delivered language,
   retain their licences, and render the glyphs at every font size that shows
   translated menu text.
7. **Quality evidence:** screenshots and native-speaker review for every
   completed locale. Machine drafts are useful for coverage, not a substitute
   for review of camera terms and destructive/apply messages.

### Out of scope for this work

- Canon's own menus, help screens and supplied firmware translations.
- Other-language translation of the simplified stock ML menu (`lvgl_menu.c`,
  Expo/Modules etc.). Japanese is covered by the separate ML-menu pass; the
  remaining 23 locales in this scope are for custom Video OS only unless that
  pass is extended.
- Native HUD symbols/abbreviations (`STBY`, `REC`, `RAW`, `MB/s`, `°C`) and
  numeric readouts; they stay unchanged. The red tally frame has no text.
- Translating camera-internal menu lookup names, config keys, option values
  used for comparisons, or file names. Those become stable IDs and must never
  change with display language.
- Adding languages not in the camera's 25-language list, automatic following
  of the Canon body's language property, and stock Canon font artwork.

## Recommended design

### 1. Separate messages from behaviour

Introduce stable message IDs/templates and a generated catalogue. Rendering
resolves an ID through the active locale; English is the built-in fallback.
Keep option IDs/values separate from their displayed translation because
current code compares labels such as `"Auto"`/`"OFF"` to choose real settings.
Never pass translated text into camera property writes, menu lookup or
`set_config_var()`.

Generate all tables from one reviewed source so missing/extra/duplicate keys
and placeholder mismatches fail the build. Existing English/Japanese can be
migrated automatically and must stay byte-for-byte equivalent for behaviour
keys.

### 2. Prefer loadable locale packs to embedding 24 full catalogues

Keep English built into `lvgl_ui.mo`; load only the selected locale's
translation strings into a bounded RAM arena from an SD-card pack (or another
explicitly measured format). Switching locale swaps that arena atomically.
Measure peak RAM and read latency on both cameras; reject the format if it
cannot coexist with recording, native HUD and stock modules.

An all-compiled-in build is acceptable only if measured module/RAM use fits
both targets. The design must not assume it does. A locale-pack failure must
show a clear English fallback, never partially translated rows or a crash.

### 3. Treat fonts as part of each locale pack

Use properly licensed families with the needed script coverage (for example
Noto families/SIL OFL where applicable; final choices depend on glyph coverage
and memory). Subset to the characters actually used by each locale rather than
shipping full CJK fonts. Cover **all sizes used by translated text**, not only
the current Japanese 18/22/28 px set.

The existing generator supports glyph lists, not complex shaping. Latin with
diacritics, Greek, Cyrillic and precomposed CJK/Korean are the lower-risk
group. Arabic requires joining forms and right-to-left visual order; Thai
requires mark positioning. Both need a real shaping/bidi design, authored
string tests, and on-screen checks on the 70D and 6D. A static Unicode list is
not sufficient evidence that Arabic/Thai render correctly.

### 4. Layout and navigation

- Measure translated text in pixels when choosing 28 px vs the long-label font;
  the current decision uses English `strlen()`.
- Fit or deliberately abbreviate all rows/options/help/error messages without
  changing row positions or hiding values. The 720×480 canvas and seven-row
  page geometry stay fixed.
- For Arabic, mirror text alignment and direction-dependent chevrons; keep
  numbers/units readable in their proper bidi runs. Test D-pad navigation and
  focus borders independently of text direction.
- Keep proper nouns and standards (`RAW`, `MLV`, `Magic Zoom`, `ISO`, `HDR`,
  `SDR104`, `Cropmarks` product choices, aspect ratios, colour names where they
  are camera values) consistent through a translator glossary.

## Suggested delivery stages

1. **Foundation:** message IDs, inventory of untranslated/dynamic strings,
   generated catalogue, persisted locale, English fallback, 25-item picker.
2. **Lower-risk packs:** 15 expanded-Latin locales plus Greek and the two
   Cyrillic locales. Add fonts, glossary, layout checks and native review.
3. **CJK/Korean:** Simplified Chinese, Traditional Chinese and Korean glyph
   subsets, pack/memory profiling and review.
4. **Arabic and Thai:** shaping/bidi implementation, pack format support and
   on-camera verification. Do not claim all 25 are complete before these pass;
   English fallback is an interim release state, not completion.

## Acceptance criteria

- All 25 Canon-listed languages can be selected, display their endonym and
  persist across reboot; the chosen language and Theme can be changed in
  either order without disturbing each other.
- With every pack present, no English placeholder or raw message ID appears
  on any Video OS screen; with a pack removed, the whole menu falls back
  consistently to English with a visible warning.
- Automated coverage checks report zero missing keys, zero unknown placeholders
  and correct printf argument order for all 23 new locales.
- Each locale is reviewed by a fluent speaker, especially settings names,
  warning/error notes and technical abbreviations.
- Arabic and Thai pass joined-glyph, combining-mark and bidi checks on both
  cameras; Arabic right-aligned/RTL screenshots are part of the review.
- No translated label alters camera state, config lookup, option comparison or
  RAW/record behaviour. Changing language alone writes only the locale setting.
- Full host tests pass; debug and release builds for 70D and 6D include the
  required font/licence packs. Record memory, boot time and menu redraw
  measurements on both cameras.
- Every delivered language has representative screenshots at 720×480:
  Preferences page 2 (Theme + Language), a dense row list, a long help hint,
  an open choice picker with long options, and an apply/error note.

## Estimate and risks

Engineering only, assuming translation drafts and native review are staffed
separately:

| Work package | Effort |
|---|---:|
| String inventory, ID refactor, catalogue generator, persistent locale + fallback, 25-item picker | 2–3 days |
| Locale-pack format/loader or measured alternative, memory and boot benchmarks on both cameras | 2–4 days |
| Font subset/pack pipeline for expanded Latin, Greek, Cyrillic | 1–2 days |
| CJK/Korean glyph subsets, sizes and pack sizing | 3–5 days |
| Arabic/Thai shaping + RTL rendering (time-boxed spike first) | 4–8 days |
| Layout/truncation/RTL QA across locales, host tests and documentation | 3–5 days |
| Integration, builds, package/install and camera verification | 2–3 days |

**Rough engineering range: 17–30 working days (3–6 engineer-weeks) after
translation content is available.** The Arabic/Thai shaping spike and CJK
memory use are the largest uncertainties; if either requires a renderer
change, re-estimate before proceeding.

**Translation work is additional:** roughly 7,130 segments for the existing
catalogue, plus dynamic strings identified by the audit, across 23 languages.
Budget for a glossary and qualified review per locale. Camera-critical terms
or error messages should not ship unreviewed.

## Decisions needed before implementation

1. Confirm all 25 stock Canon languages, including Arabic, Thai, Traditional
   Chinese and Korean, are required in the finished result.
2. Accept runtime locale packs/extra SD data for bounded RAM, or set a module
   size/RAM limit that alternative designs must meet.
3. Choose the translation source and native-review process. AI-drafted
   translations can provide coverage quickly but need reviewer sign-off for a
   release-quality claim.
4. Keep a separate persisted Video OS language setting, or also follow the
   Canon camera's own language automatically (the latter is not currently
   available and would be a separate investigation).
