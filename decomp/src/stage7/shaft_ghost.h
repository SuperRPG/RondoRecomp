/* Shaft's ghost, the boss at the end of Stage 7: what he (shaft_ghost.c) and the beasts he calls (ghost_beasts.c) know
 * of each other. */
#pragma once

#include "../stage6/stage6.h"

enum { GHOST = 0x10, BEAST = 0x16 };                         /* slots; what goes with the beast is around it */
enum { FLOOR_FRONT = 0xBF };                                 /* the line where the floor begins */

/* fields of the ghost */
#define ghost_wyverns obj.v8                                 /* counts them, for their attacks to take turns */
