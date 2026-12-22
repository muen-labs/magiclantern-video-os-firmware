MLV Player
==========

Plays MLV and RAW. Open a file through file_man, or press the camera's
PLAY button in Live View to open the latest recording in pause.

This tree ports the upstream ``mlv_play2`` refresh to the EOS 70D.  The new
control bar, clip browser, thumbnail grid, pause/seek and CPU renderer work
with the 70D keys (SET shows the bar, Q toggles it, Left/Right move focus,
Up selects the timeline, wheel changes clip, INFO toggles details).  The
EOS M 2.0.2-only touch, image-engine, resizer, double-buffer and sound paths
stay disabled on other cameras.  See ``MLV-PLAY-70D.md`` at the repository
root for the port notes, test status and install steps.

* Press SET (or tap the picture on EOS M) to show controls.
* On-screen Play/Pause controls playback; camera PLAY exits.
* Use the time bar to seek, or Clips to browse thumbnails.
* Timing: Real time drops frames if needed; All frames plays them all.
* SET activates the focused control; INFO toggles clip details.

:License: GPL
:Summary: Play MLV/RAW
:Authors: g3gg0, a1ex, ayshih
:Forum: http://www.magiclantern.fm/forum/index.php?topic=9062.0
