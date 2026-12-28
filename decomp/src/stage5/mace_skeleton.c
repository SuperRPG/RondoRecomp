/* The skeleton in red armor on the landing stages of the harbor. It holds a mace as long as itself, a spiked ball on a
 * pole, paces up and down once the hero is near, and swings the mace over its head and round every so often. Beaten, it
 * falls into eight pieces. The ball is an object of its own, only for its box: it is drawn with the skeleton. */
#include "objects.h"

enum { MACE = 0x24, BONE, FLAMES = 0x9B };                   /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { PACES = 2, SWINGS, FALLS_APART };                     /* its states */
enum { NEAR = 0x60 };

/* obj.param: how many steps it goes each way */
#define pace_way obj.v1
#define skeleton_frames obj.v3                               /* counts them */
#define swings_in obj.v4                                     /* frames */
#define steps_left obj.v8

/* ---- the skeleton ---- */

void mace_skeleton_works(u8 x)
{
    skeleton_frames[x]++;
    mace_skeleton_dies_when_beaten(x);
    /* 0 mace_skeleton_set_up, 1 mace_skeleton_waits, 2 mace_skeleton_paces, 3 mace_skeleton_swings,
     * 4 mace_skeleton_falls_apart */
    run_nth(0xB07E, obj.state[x], x);
}

void mace_skeleton_dies_when_beaten(u8 x)
{
    if ((obj.traits[x] & DEAD) && obj.state[x] < FALLS_APART) obj.state[x] = FALLS_APART;
}

/* It stands in the middle of its way, and always faces right, where the hero comes from. */
void mace_skeleton_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = 1;
    steps_left[x] = obj.param[x] >> 1;
    object_clear(x + 1);
    object_make(MACE, x, x + 1);
    swings_in[x] = 0x30;
}

void mace_skeleton_waits(u8 x)
{
    if (distance_x(x, NULL) >= NEAR) return;
    obj.side[x] = 2;                                         /* from now on it can be hit, and hurts */
    obj.state[x]++;
}

/* A step with each new picture. */
void mace_skeleton_paces(u8 x)
{
    if (animate(x, 0xB0FE)) {
        obj.speed_x[x] = rd(0xB0FC + pace_way[x]);
        object_moves_x(x);
        if (--steps_left[x] == 0) {
            steps_left[x] = obj.param[x];
            pace_way[x] ^= 1;
        }
    }
    mace_skeleton_swings_in_time(x);
}

void mace_skeleton_swings_in_time(u8 x)
{
    if (swings_in[x] != 0) {
        swings_in[x]--;
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    swings_in[x] = 0x68;
    obj.state[x] = SWINGS;
    obj.step[x] = 0;
}

void mace_skeleton_swings(u8 x)
{
    if (!animation_ended(x, 0xB13A)) return;
    obj.state[x] = PACES;
    obj.step[x] = 0;
}

void mace_skeleton_falls_apart(u8 x)
{
    enum { BONES = 8, FIRST_PICTURE = 0x17 };
    u8 bone;

    for (u8 n = 0; n < BONES && free_slot_from_30(&bone, NULL); n++) {
        object_make(BONE, x, bone);
        obj.left[bone] = obj.left[x];
        obj.v1[bone] = FIRST_PICTURE;
        obj.param[bone] = n;
    }
    object_clear(x);
    object_clear(x + 1);
}

/* ---- the mace, in the slot behind the skeleton's: it hits only while it is swung ---- */

void mace_works(u8 x)
{
    enum { SWUNG = 6, SWUNG_END = 0x16, PLACES = 0xB1E8 };   /* the skeleton's pictures; where the ball is in each */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    u8 skeleton = x - 1;
    copy_place_from(x, skeleton);
    obj.left[x] = obj.left[skeleton];
    u8 picture = obj.picture[skeleton];
    if (picture < SWUNG || picture >= SWUNG_END) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u16 place = PLACES + (u8)((picture - SWUNG) << 1);
    obj.box_x[x] = rd(place);
    obj.box_y[x] = rd(place + 1);
    obj.box_w[x] = 0x0C;
    obj.box_h[x] = 0x0C;
}

/* ---- a piece of it, or of a skeleton archer (skeleton_archers.c): it flies off and leaves flames behind ---- */

/* obj.param: which of the eight; obj.v1: the picture of the first */
void bone_s5_works(u8 x)
{
    enum { FLICKERS = 0x10, SPEEDS = 0xB249 };               /* obj.palette; a table: across and down for each */

    if (obj.state[x] != 0) {
        bone_s5_leaves_flames(x);
        add_speed_y(x, 0x26);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.palette[x] |= FLICKERS;
    obj.picture[x] = obj.param[x] + obj.v1[x];
    u16 its = SPEEDS + (u8)(obj.param[x] << 2);
    set_speed_x(x, rd16(its));
    set_speed_y(x, rd16(its + 2));
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* Each in its turn, two frames in sixteen. */
void bone_s5_leaves_flames(u8 x)
{
    u8 flames;
    if ((game.frame >> 1 & 7) == obj.param[x] && free_slot_from_30(&flames, NULL)) object_make(FLAMES, x, flames);
}
