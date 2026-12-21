=====
Tally
=====

Optional on-screen red recording frame for Magic Lantern Video OS.

The module itself is enabled with an empty ``ML/SETTINGS/tally.en`` file.
The feature defaults to OFF; enable it in the Video OS **Screen > Tally**
row.  It is saved as ``tally.enabled = 1`` in ``ML/SETTINGS/tally.cfg``.

Only while Movie LiveView is actually recording does tally draw the left,
right and bottom red frame edges.  The native Video OS HUD paints the top
edge because it owns the top strip.  Standby, photo mode, playback, the ML
menu and Global Draw OFF show no tally.  Removing ``tally.en`` restores the
no-tally behavior without touching recording or other settings.

This is a visual tally only: it does not write Canon settings or MLV data.

:Author: Video OS
:License: GPL-2.0
:Summary: Optional red on-screen recording tally frame.
