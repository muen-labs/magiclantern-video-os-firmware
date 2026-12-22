# EOS 700D lvgl_ui bring-up

Status: **confirmed working on physical EOS 700D 1.1.5** (2026-12-22).

Base: upstream `lvgl_ui` branch `2bc965117`, built unmodified for
`platform/700D.115`.  The module was built as `lvgl_ui.mo` (187 kB) using the
LVGL 9.6 source required by its Makefile.  A clean card was populated from
the platform's `magiclantern.zip`, the module added to `ML/modules`, and
`lvgl_ui.en`, `mlv_lite.en`, `mlv_snd.en`, `mlv_play.en`, `file_man.en`,
`silent.en`, `sd_clock.en` and `bench.en` enabled.

The camera booted with the generic LVGL ML settings renderer, confirming the
renderer base works on 700D.  This baseline deliberately does not include the
70D/6D custom Canon-style Video OS page.  Earlier attempts that copied selected
newer menu sources onto the stock 700D core made the menu disappear; build the
whole matching tree instead.

Build:
  make -C platform/700D.115 -j
  make -C modules/lvgl_ui -j

Hashes of the hardware-tested build:
  autoexec.bin       0c4e8087a867ca18fbfd917b1d88a717b22df2b5999c2127549b85bef48f9d7f
  700D_115.sym       2086ce645b01e020db0819cbe17cd0cc2df79b03705cd3665031c0a996628f1e
  lvgl_ui.mo         d9e217aaf58e340eba2345ea7116b6a2bf226ff09cb10cff15bd7e1c9aee3c81

The matching `mlv_play2` module is from anibarro's `mlv_play2` branch and was
independently confirmed working on the 700D.
