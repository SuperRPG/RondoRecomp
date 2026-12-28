/* The hero's weapons: what their files share. They have slots 1 to $0F: 1 and 2 are for what surrounds the hero
 * (flames, dust, the question mark), 3 and 4 for the whip or the doves, 5 on for the subweapon or the item crash.
 * Only the code of the hero at play is loaded, at the same addresses: a kind (obj.kind) is one weapon for Richter and
 * another one for Maria. */
#pragma once

#include "../hero/hero.h"

enum { EFFECTS = 1, WHIP_SLOT = 3, SUBWEAPONS = 5, WEAPONS_END = 0x10 };

/* what they do, step by step: pictures and times (weapon_act_start and so on) */
enum { RICHTER_WEAPON_ACTS = 0xDA99, MARIA_WEAPON_ACTS = 0xDDDD };
/* the speeds they start with (speed_x_nth, speed_y_nth) */
enum { RICHTER_SPEEDS_X = 0xBFEC, RICHTER_SPEEDS_Y = 0xBFCB, MARIA_SPEEDS_X = 0xC2ED, MARIA_SPEEDS_Y = 0xC29A };

/* what it is to what it hits (obj.weapon of the weapon, obj.hit_by of what was hit); a dove is a whip */
enum { AS_WHIP = 5, AS_DAGGER, AS_HOLY_WATER, AS_AXE, AS_CROSS, AS_ANIMAL = 0x0C, AS_KEY };

/* what came of a hit (objects/hits.c): some things stop the dagger, the axe or the cross. obj.hit is the slot of what
 * was hit */
#define weapon_hit obj.v10
enum { WENT_IN = 1, BOUNCED_OFF };
enum { AN_ENEMY = 2 };                                       /* obj.side of what can be hurt */

/* what pulls it down more each frame (weapon_falls), or up */
#define weapon_pull obj.v5
#define weapon_pull_part obj.v4

enum { TELL_GROUND = 0x8006 };                               /* the shape of the level at a place (level/ground.c) */
enum { SOFT = 0x10 };                                        /* one more shape: all but the hero sinks into it */
enum { WATERFALL = 0x17 };                                   /* layers.background of the river to the falls, stage 4' */

/* The weapon has come back to the hero: it is this near to their middle. */
static inline bool within_reach_of_hero(u8 x, u8 across, u8 down)
{
    tmp[0] = obj.y[HERO] + obj.box_y[HERO];
    return obj.x_page[x] == 0 && (u8)(obj.x[x] - obj.x[HERO] + across) < 2 * across
        && obj.y_page[x] == 0 && (u8)(obj.y[x] - tmp[0] + down) < 2 * down;
}
