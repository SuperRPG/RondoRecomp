/* The Dullahan (dullahan.c), its head (dullahan_head.c) and what else belongs to it (dullahan_things.c): where they
 * are, and what they are. */
#pragma once

#include "../level/rooms.h"

enum {                                                       /* slots: of the last two there are more from there on */
    DULLAHAN_SLOT = 0x10, SWORD_SLOT, HEAD_SLOT = 0x50, FIREBALL_SLOT = 0x18, PIECE_SLOT = 0x20
};
enum {                                                       /* kinds, in this area */
    ORB = 0x21, DULLAHAN = 0x23, SWORD, FLYING_HEAD, HEAD_FIREBALL, ICE_PILLAR, ROCK, LAST_HEAD = 0x2A, ARMOR_PIECE
};
enum { SMALL_FLAMES = 0x9B, SMOKE = 0x9C };                  /* and in all */

enum { SCREAMS = 1 };                                        /* obj.param of the head: it stays above and screams */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLICKERS = 0x10 };                                    /* obj.palette: seen in every other picture */
