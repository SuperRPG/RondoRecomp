/* The giant eye (giant_eye.c) and what belongs to it (giant_eye_spells.c): where they are, and what they are. */
#pragma once

#include "../level/rooms.h"

enum {                                                       /* slots; the arrows have three from the first */
    EYE_SLOT = 0x10, PUPIL_SLOT, RUNE_SLOT, ARROW_SLOT, POINT_SLOT = 0x16, LAST_RUNE_SLOT = 0x18, STONE_SLOT = 0x30
};
enum {                                                       /* kinds, in this area */
    GIANT_EYE = 0x24, PUPIL, ARROW, FIRE, SPELL_RUNE, STAR, SPELL_STONE, FIRST_RUNE, LAST_RUNE, BURST, ORB
};

/* which spell the rune before its mouth is for (obj.timer) */
enum { FOR_FIRE, FOR_ARROWS, FOR_STONES };

enum { MIDDLE_X = 0x80, MIDDLE_Y = 0x70 };                   /* of the cave */

/* its step, when it dies, in which it waits in the middle for the runes around it to close in */
enum { AWAITS_RUNES = 4 };
