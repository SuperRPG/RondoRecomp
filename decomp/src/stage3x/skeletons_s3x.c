/* The skeletons of stage 3' that throw bones: the same as in stage 3 (skeletons_s3.c), only that none of these comes on
 * a chain. One keeps its distance from the hero, throws a bone in a high arc from time to time, and leaps over gaps
 * and walls. */
#include "objects.h"

enum { SKELETON_BONE = 0x39, SKELETON_PART };                /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, LEAPS };         /* the skeleton's states */
enum { STEPS = 0xBCBB, THROWS_AGAIN_IN = 0xBCBD, ANIMATIONS = 0xBCE3 };      /* tables */
enum { WALKING = 0, THROWING = 2, CROUCHING = 4 };           /* where the animations are in the last of them */
enum { FEET = 6 };                                           /* its places for probe_level */
enum { FLOOR = 1, WALLS = 2, STAND_ON_IT = 8, KEEP_OUT = 0x20, AT_WALL = 2 };      /* objects/probing.c */

#define leaps_backward obj.param                             /* 1: from the way it faces, not the way it walks */
#define throws_in obj.timer                                  /* frames */
#define goes_right obj.v1                                    /* it may walk backward */
#define has_thrown obj.v2                                    /* how often */

static void starts(u8 x, u8 state)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
}

void skeleton_s3x_works(u8 x)
{
    skeleton_dies(x);
    /* 0 skeleton_set_up, 1 falls_then_next_state_6, 2 skeleton_s3x_comes_closer, 3 skeleton_s3x_backs_off,
       4 skeleton_s3x_throws, 5 skeleton_s3x_leaps, 6 skeleton_s3x_falls_apart */
    run_nth(0xBC59, obj.state[x], x);
}

void skeleton_s3x_comes_closer(u8 x)
{
    skeleton_s3x_walks(x);
    goes_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    skeleton_s3x_minds_edge(x);
}

void skeleton_s3x_backs_off(u8 x)
{
    skeleton_s3x_walks(x);
    goes_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    skeleton_s3x_minds_edge(x);
}

/* A step with each new picture, always facing the hero; a pixel down too, for the slopes. */
void skeleton_s3x_walks(u8 x)
{
    if (!faces_hero_and_animates(x, WALKING, ANIMATIONS, NULL)) return;
    obj.speed_x[x] = rd(STEPS + goes_right[x]);
    object_moves_x(x);
    add_y(x, 1);
}

/* It leaps where there is no floor below its middle, or a wall in the way; else it throws when it is time. */
void skeleton_s3x_minds_edge(u8 x)
{
    arg[4] = FEET;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (probes.kind[0] & 1) {
        arg[4] = FEET;
        probe_level(WALLS | KEEP_OUT, x);
        if (!(arg[3] & AT_WALL)) {
            if (--throws_in[x] == 0) starts(x, THROWS);
            return;
        }
    }
    obj.step[x] = 0;
    starts(x, LEAPS);
}

void skeleton_s3x_throws(u8 x)
{
    enum { ARM_IS_BACK = 0x47 };                             /* a picture */
    bool ended;
    u8 bone;

    bool changes = faces_hero_and_animates(x, THROWING, ANIMATIONS, &ended);
    if (ended) {
        starts(x, BACKS_OFF);
        has_thrown[x]++;
        throws_in[x] = rd(THROWS_AGAIN_IN + (has_thrown[x] & 3));
        return;
    }
    if (changes && obj.picture[x] == ARM_IS_BACK && free_slot_from_30(&bone, NULL)) object_make(SKELETON_BONE, x, bone);
}

/* ---- it leaps ---- */

void skeleton_s3x_leaps(u8 x)
{
    /* 0 skeleton_s3x_jumps_off, 1 skeleton_s3x_lands, 2 skeleton_gets_up */
    run_nth(0xBDDB, obj.step[x], x);
}

void skeleton_s3x_jumps_off(u8 x)
{
    enum { SPEEDS = 0xBE17 };                                /* to the left, to the right */
    bool ended;

    faces_hero_and_animates(x, CROUCHING, ANIMATIONS, &ended);
    if (!ended) return;
    obj.speed_x[x] = rd(SPEEDS + (leaps_backward[x] ? obj.left[x] ^ 1 : goes_right[x]));
    obj.speed_y[x] = -3;
    obj.speed_x_part[x] = 0;
    obj.speed_y_part[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

void skeleton_s3x_lands(u8 x)
{
    if (fall_and_probe(FEET, x, NULL)) obj.step[x]++;
}

/* ---- it dies: its skull and bones fly off ---- */

void skeleton_s3x_falls_apart(u8 x)
{
    enum { PARTS = 6, RECORDS = 0xBE85 };                    /* which picture, how long it lasts, and its speeds */
    u8 part;

    for (u8 n = 0; n < PARTS; n++) {
        game.other = n;
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(SKELETON_PART, x, part);
        obj.left[part] = obj.left[x];
        game.self = x;
        u16 record = RECORDS + (n << 3);
        obj.timer[part] = rd(record);
        obj.v1[part] = rd(record + 1);
        set_speed_x(part, rd16_high_first(record + 2));
        set_speed_y(part, rd16_high_first(record + 4));
    }
    object_clear(x);
}

/* ---- the bone it throws: the farther the hero, the faster ---- */

void skeleton_s3x_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xBCFF);
        add_speed_y(x, 0x0024);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -16;                                    /* from over its head */
    object_moves_y(x);
    set_speed_x(x, nth(0xBEF0, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0480);
    if (way_to_hero(x) & 1) turn_speed_x(x);
}
