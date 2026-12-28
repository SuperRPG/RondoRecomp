/* Shaft (shaft.c) and his two orbs (shaft_orbs.c): what they look at in each other. */
#pragma once

#include "stage6.h"

enum { ORB_1_SLOT = 0x11, ORB_2_SLOT, RING_SLOT };           /* he himself is in BOSS */
enum { SHAFT_LEDGE = 0x3D, SHAFT_GLITTER, SHAFT_ORB_1, SHAFT_ORB_2, SHAFT_IMAGE, SHAFT_RING };       /* kinds */

/* What he has just told the orbs to do, for the one frame; 0 is nothing. */
#define shaft_command obj.v5
enum { ORBS_BURN = 1, ORBS_STRIKE, ORBS_CIRCLE };

/* an orb's states, and steps where others wait for it */
enum { ORB_FLOATS = 2, ORB_ATTACKS, ORB_DIES };
enum { ORB_CIRCLES = 9 };                                    /* of ORB_ATTACKS */
enum { ORB_FALLS_WITH_RING = 2 };                            /* of ORB_DIES */

/* The ring: an invisible object in the middle of the circle that the two orbs fly in. */
#define ring_orbs_angle obj.v2                               /* where the first is in it; the second is opposite */
#define ring_radius obj.v3
#define ring_radius_part obj.v4
