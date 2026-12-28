/* The minotaur (minotaur.c) and what belongs to it (minotaur_hall.c): where they are, and what they look at in it. */
#pragma once

#include "../level/rooms.h"

enum { MINOTAUR_SLOT = 0x10, AXE_SLOT = 0x11, LIGHT_SLOT = 0x11, BREATH_SLOT = 0x51 };
enum {                                                       /* kinds, in this area */
    ORB = 0x21, MINOTAUR = 0x24, BREATH, AXE, STONE, SPLINTER, DROPPED_AXE = 0x2D, LIGHT, REMAINS = 0x30
};
enum { CHIP = 0x9A, BIG_FLAMES = 0x9E };                     /* and in all */

/* the minotaur's states */
enum { WALKS_UP = 5, WALKS_BACK, CHOOSES, SWINGS_AXE, HOLDS_BACK, IS_THROWN_BACK = 0x0E, DIES };

/* its pictures that others wait for */
enum { AXE_STRIKES = 0x11, ROARS = 0x39 };

#define minotaur_is_seen obj.v5                              /* 1: its pictures are to be loaded */

/* pieces of the background that are drawn anew here (draw_picture) */
enum { OPEN_DOOR, HALL_SHUT, MEAT_WALL, WITHOUT_BRICKS = 6 };

enum { HALL_PAGE = 2 };                                      /* where the camera is when all of the hall is seen */
