/*
 * Video OS optional on-screen recording tally.
 *
 * The optional tally.mo owns the left, right and bottom edges.  The native
 * top HUD owns the top edge because it repaints that strip continuously.
 * Both users share these screen coordinates and the module config key.
 */
#ifndef VIDEOOS_TALLY_H
#define VIDEOOS_TALLY_H

#define VIDEOOS_TALLY_ENABLED_KEY "tally.enabled"
#define VIDEOOS_TALLY_WIDTH 720
#define VIDEOOS_TALLY_HEIGHT 480
#define VIDEOOS_TALLY_EDGE 4

#endif
