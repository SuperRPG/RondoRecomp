/* The boss of stage 2': bones out of the pit under the last hall, in three forms. What its files share.
 *
 * bone_centaur.c is how the bones come together into the skeleton of a centaur, and how that fights; bone_flier.c is
 * what comes when it has lost a part of its life, a skeleton with wings and a long tail; skull_heap.c the last, a heap
 * of skulls out of the floor. It stays one object, with other states. (Whether it has a name of its own isn't
 * certain.) */
#pragma once

#include "../level/rooms.h"

/* kinds, in the order of their numbers */
enum { BONE_BOSS = 0x21, HIND_PART, BONE_SWARM, FLAME, ARM = 0x27, CENTAUR_PIECE, TAIL, DROPPED_SKULL, FLIER_PIECE,
       WING_BONE, HEAP_LEGS = 0x2E, HEAP_BONE, HEAP_PUFF, ORB, EXPLOSION = 0x9E };
/* slots, which the forms have one after another */
enum { BOSS_SLOT = 0x10, HIND_SLOT, ARM_SLOT, TAIL_SLOT = 0x12, TAIL_SLOT_END = 0x1A, HEAP_LEGS_SLOT = 0x11,
       ORB_SLOT = 0x11 };

/* its states */
enum { ADVANCES = 1, BACKS_OFF, FLINCHES = 5, FALLS_APART, FLIER_FALLS_APART = 10, HEAP_SLIDES = 13 };

#define attacks_in obj.v1                                    /* frames */
#define walks_right obj.v2                                   /* it may walk backward */
#define frames_lived obj.v3
#define its_form obj.v4                                      /* 0 to 2, and 3 when beaten */
#define its_angle obj.v5                                     /* of a wave, or of its way across */
#define cannot_be_hit obj.v11                                /* for so many frames */

static inline void animates_anew(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* The next form comes in the middle of the room. */
static inline void goes_to_middle(u8 x)
{
    obj.x_page[x] = 0;
    obj.x[x] = 0xC0 - layers.x[0];
}

static inline void hit_is_over(u8 x)
{
    if (cannot_be_hit[x] < 3) cannot_be_hit[x] = 3;
}

static inline void room_stands_still(void)
{
    layers.shake_y_high = 0;
    layers.shake_y = 0;
}

/* What is below the floor isn't seen (split_hides_sprites): it comes out of it, or sinks into it. */
static inline void floor_hides_heap(void)
{
    game.raster = 0x0B;
    game.raster_line = 0xC0;
}

static inline void floor_hides_nothing(void)
{
    game.raster = 0;
    game.raster_line = 0;
}

/* Bones fly up, always faster. True when they are out of the picture. */
static inline bool flies_off_upward(u8 x)
{
    object_moves(x);
    add_speed_y(x, -0x0040);
    return (s8)obj.y_page[x] < 0 && (s8)obj.y[x] >= 0;
}

/* And down, out of the picture. */
static inline void falls_off(u8 x)
{
    add_speed_y(x, 0x0018);
    object_moves(x);
    if (obj.y_page[x] != 0) object_clear(x);
}
