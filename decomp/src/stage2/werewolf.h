/* The werewolf, the boss of stage 2: what its files share. werewolf.c is how it fights, werewolf_dies.c its end,
 * werewolf_trail.c the shadows behind it and what else belongs to it. */
#pragma once

#include "objects.h"

enum { WEREWOLF = 0x20, FIREBALL = 0x23, FIRE = 0x2B, EMBER, STAGE_ORB, SHADOW_FLAMES = 0x9C };      /* kinds */
enum { WOLF_SLOT = 0x10, FIST_SLOT, SHADOWS_SLOT, SHADOWS_SLOT_END = 0x16, ORB_SLOT = 0x16 };

/* its states */
enum { COMES_DOWN = 1, FALLS, CROUCHES, ADVANCES, BACKS_OFF, WAITS, PUNCHES, THROWS, LEAPS, CLINGS, DIVES, BOUNCES,
       JUMPS_HIGH, SLIDES, CHARGES, CRASHES, THROWN_BACK, DIES };

#define acts_in obj.timer                                    /* frames until it does something else than walk */
#define clings_for obj.v1                                    /* frames */
#define crouches_for obj.v2
#define bounces_for obj.v3                                   /* every other frame */
#define walks_right obj.v4                                   /* it may walk backward */
#define acts_done obj.v5
#define frames_lived obj.v6
#define row_dissolving obj.v7
#define keeps_picture obj.v8                                 /* the one in video RAM: it is dissolving */

/* its animations: where their addresses are in the table */
enum { ANIMATIONS = 0xAF72 };
enum { WALK = 0, BREATHE = 2, SPIN = 4, SPIN_IN_FIRE = 6, PUNCH = 8, THROW = 0x0A, SLIDE = 0x0C, CATCH_FIRE = 0x0E,
       CHARGE = 0x10, STAND_UP = 0x12, KNEEL = 0x14 };
/* some of its pictures */
enum { FLIES_BACK = 7, FLIES_UP = 8, DROPS = 0x0A, LANDS_IN_FIRE = 0x0B, CROUCHING = 0x0C, ON_WALL = 0x1F,
       ON_CEILING = 0x20, JUMPS_TO_THROW = 0x21, LETS_GO = 0x24 };

/* where the screen ends for it */
enum { LEFT_SIDE = 0x10, RIGHT_SIDE = 0xF0, TOP = 0x10, BOTTOM = 0xC0, FLOOR = 0xB5 };

/* where it was in the last 64 frames, for its shadows. (The game keeps that among its code.) */
enum { TRAIL_X = 0xBB66, TRAIL_Y = 0xBBA6, TRAIL = 0x40 };

static inline void animates_anew(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static inline void stands_still(u8 x)
{
    set_speed_x(x, 0);
    set_speed_y(x, 0);
}

static inline bool animation_is_over(u8 x, u8 animation)
{
    bool over;
    werewolf_animates(x, animation, &over);
    return over;
}
