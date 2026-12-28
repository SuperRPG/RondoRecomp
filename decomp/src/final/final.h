/* The last battle: Dracula in his hall. What he himself (dracula_count.c, dracula_demon.c), what he throws
 * (dracula_fire.c) and the hall (throne_hall.c) share. */
#pragma once

#include "../level/rooms.h"

/* slots: Dracula; the demon's three more places to hit, or the four shadows; the light he comes and goes in, or the
 * ball at the demon's mouth; what he throws; the glow before that; the hall; the glitter and the lightning of the
 * background */
enum {
    DRACULA = 0x10, BOXES, SHADOWS = 0x11, LIGHT_SLOT = 0x18, DEMON_FIRE_SLOT = 0x20, THROWN = 0x30, GLOW_SLOT = 0x33,
    THRONE_HALL = 0x40, GLITTER = 0x40, GLITTER_END = 0x50
};
/* kinds */
enum {
    BOX = 0x25, LIGHT_PILLAR, GLOW, CAPE_FIRE, DARK_BALL, BALL_TRAIL, DEMON_FIRE = 0x2C, LIGHTNING_BOLT, DEMON_GLITTER,
    SHADOW, LAST_ORB, FAR_LIGHTNING = 0x32, DRACULA_HIMSELF = 0xA4
};
enum { IN_HIS_CAPE, AT_ITS_MOUTH, LIGHTNING_AT_ITS_MOUTH };  /* a glow's parameter: where */
enum { TRAIL_OF_DARK_BALL, TRAIL_OF_BOLT };                  /* a trail's */
enum { LIGHT_IS_WIDEST = 7 };                                /* how far the pillar's animation is when it covers him */
enum { HALL_GOES = 2 };                                      /* the hall's state: it goes, and waves come */

enum { ENEMY = 2 };                                          /* obj.side of what can be hurt, and hurts */
enum { EVERY_OTHER_SCREEN = 0x10 };                          /* obj.palette */
enum { FLOOR = 0x78 };                                       /* the demon stands on it */

static inline void animation_restarts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static inline void face_hero(u8 x)
{
    obj.left[x] = way_to_hero(x) & 1;
}

/* where he is, and looking his way; whatever was in the slot is gone */
static inline void dracula_makes(u8 kind, u8 slot, u8 x)
{
    object_clear(slot);
    object_make(kind, x, slot);
    obj.left[slot] = obj.left[x];
}

/* dracula_count.c */
#define frames_seen obj.timer
#define waits_for obj.v1                                     /* frames */
#define next_attack obj.v2                                   /* the order is always the same */
#define keeps_tiles obj.v6                                   /* what is at his mouth loads its own just now */
/* his states */
enum { FIGHTS_AS_COUNT = 2, CHANGES, DEMON_ARRIVES, DEMON_STANDS, DEMON_LEAPS, DEMON_ATTACKS, DEMON_DIES };
