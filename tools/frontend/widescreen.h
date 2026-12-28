/* Widescreen on the decompiled game (decomp/include/view.h): works out, each time the game has moved its camera,
 * which part of the level the picture shows, tells the game's code how far that is past its own 256 pixels, and
 * draws it from the level's data (level.h). Any width up to PCE_FB_MAX_W. */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

/* Before every emulated frame. side: extra pixels wanted on each side (0: 4:3). */
void view_frame(Pce *p, int side);

/* Diagnostics: where the last picture's room and the picture are, in the level: walls, the picture's left edge. */
typedef struct { int wall_left, wall_right, picture_left, side; } ViewPlace;
ViewPlace view_place(void);
