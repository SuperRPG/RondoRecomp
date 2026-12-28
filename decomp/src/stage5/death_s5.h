/* Death on the masts of the ghost ship (the end of stage 5): what his two forms (death_s5.c, death_s5_scythe.c) and
 * what he throws and sheds (death_s5_throws.c) share. */
#pragma once

#include "../hero/hero.h"
#include "../level/rooms.h"

/* slots: he, the two parts of what he reaches with the great scythe, and where others may go */
enum { DEATH = 0x10, BLADE_SLOT, SHIELD_SLOT, STARS = 0x13, STARS_END = 0x19, SICKLES = 0x18, EFFECTS_END = 0x20 };
enum { SKULLS = 0x30, SKULLS_END = 0x34 };

/* kinds */
enum { SICKLE = 0x26, SKULL, BLOOD, ORB, SPECK = 0x2B, UNDER_CLOAK, SCYTHE_REACH, STAR, HEAD, GREAT_SCYTHE };

enum { FIRST_WEAPON = 5 };                                   /* obj.hit_by, from there on */
enum { DYING = 6 };                                          /* a state of his */
enum { UNCLOAKED = 0x71 };                                   /* a picture: without his cloak */

/* obj.layer: what is on the mast goes with the level, what is behind it with the masts further away; and
 * game.sprite_order with that */
enum { WITH_LEVEL = 0x80, WITH_FAR_MASTS = 0x81 };
enum { HE_IS_IN_FRONT = 0, HE_GOES_FIRST = 3, HE_IS_BEHIND = 4 };

#define frames_seen obj.timer
#define waits_for obj.v1                                     /* frames */
#define next_sickle obj.v9                                   /* frames */

static inline void animation_restarts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static inline u8 chance_of(u8 numbers)                       /* a power of 2 */
{
    random_next(NULL);
    return game.random & (numbers - 1);
}

/* The first slot from there on that is free; `end` if none is. */
static inline u8 free_among(u8 from, u8 end)
{
    u8 slot = from;
    while (slot < end && obj.kind[slot] != 0) slot++;
    return slot;
}

/* ---- what flies toward something: an angle and a speed ---- */

static inline void speed_by_angle(u8 x, u8 angle, u16 speed)
{
    SET16(tmp[0], speed);
    set_speed_by_angle(angle, x);
}

/* The angle, turned by up to 4 toward another; *off is how far off it still is. */
static inline u8 angle_turns(u8 angle, u8 wanted, u8 *off)
{
    tmp[2] = wanted;
    tmp[0] = 4;
    tmp[1] = angle;
    u8 turned = turn_angle_towards() & 0xFC;
    *off = turned - tmp[2];
    return turned;
}

/* It gets faster when it is aimed right and slower when not. (Both bytes of the speed have to be at the fastest's for
 * it to be the fastest.) */
static inline u16 speed_by_aim(u16 speed, bool aimed, u8 slowest, u16 fastest)
{
    if (!aimed) return speed < slowest ? speed : speed - 0x10;
    if (speed >> 8 >= fastest >> 8 && (u8)speed >= (u8)fastest) return fastest;
    return speed + 0x10;
}
