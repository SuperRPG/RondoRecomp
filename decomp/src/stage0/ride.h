/* The prologue: Richter's carriage races through the forest, and Death comes for him. What the ride (ride.c), Death
 * (death_s0.c) and what he throws (scythe_s0.c) share. */
#pragma once

#include "../level/rooms.h"

/* slots: the ride itself, which knows how far things are; Death and his figure; the castle far away; his scythe, and
 * later his skull; Richter as the coachman */
enum { RIDE = 0x10, FIGURE = 0x18, DEATH = 0x19, CASTLE = 0x30, THROWN = 0x50, COACHMAN = 0x53 };

/* kinds */
enum {
    TREE = 0x21, DEATHS_FIGURE = 0x28, SCYTHE, SCYTHE_PIECE, ANNOUNCEMENT, GREEN_SKULL = 0x2D, FAR_CASTLE, RIDE_FLAME,
    GREEN_TRAIL, HERO_ON_RIDE
};

/* the ride's states */
enum {
    CARRIAGE_OVERTAKES = 3, CARRIAGE_FALLS_BACK, WAITS_FOR_DEATH, FIGHT_STARTS, FIGHT_GOES_ON, CARRIAGE_LEAVES
};
#define jolt obj.v1                                          /* the ride's: how far down the carriage has just gone */

/* Death's fields that others look at */
#define death_pose obj.v5                                    /* what his figure shows */
#define death_holds_for obj.v6                               /* frames until he throws the scythe again */
#define scythe_is_broken obj.v9
enum { HOLDS_SCYTHE = 7 };                                   /* a state of his */
enum { WITH_SCYTHE = 2 };                                    /* a pose */

/* the scythe's: what Death has decided about it */
#define scythe_fate obj.v2
enum { IT_BREAKS = 1, IT_BLOWS_AWAY };

static inline void animation_restarts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static inline void goes_with_layer(u8 x, u8 layer)
{
    obj.layer[x] = (obj.layer[x] & 0xF0) | layer;
}
