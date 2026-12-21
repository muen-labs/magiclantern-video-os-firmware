/*
 * Video OS optional on-screen recording tally.
 *
 * The native HUD owns all four edges and their repaint/clear transitions;
 * no loadable module is required.  The feature is persisted in magic.cfg
 * and defaults to OFF.
 */
#ifndef VIDEOOS_TALLY_H
#define VIDEOOS_TALLY_H

#define VIDEOOS_TALLY_ENABLED_KEY "videoos.tally.enabled"
#define VIDEOOS_TALLY_WIDTH 720
#define VIDEOOS_TALLY_HEIGHT 480
#define VIDEOOS_TALLY_EDGE 4

#endif
