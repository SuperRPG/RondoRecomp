/* The skeletons of stage 4. Like those of stage 2's garden (stage2/skeleton_s2.c) one walks to and fro at some
 * distance from the hero, throws a bone from time to time, and leaps where the floor ends; and it leaps back where
 * there is a wall. One sort throws only when the hero is near. Beaten, it falls into its bones, which fly about and
 * burn (enemies/bones.c). */
#include "objects.h"

enum { BONE = 0x41, SKELETON_PART };                         /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, LEAPS };         /* its states */
enum { THROWS_WHEN_NEAR = 0 };                               /* obj.param */
enum { STEPS = 0xC9A2, ANIMATIONS = 0xC9B9 };
enum { THROWING = 2, CROUCHING = 4 };                        /* where its animations are in the table of them */
enum { FEET = 0x0A };                                        /* where it feels the level: objects/probing.c */
enum { FLOOR = 1, WALL_THERE = 2 };                          /* probes.kind, arg[3] */

#define goes_right obj.v1                                    /* it may walk backwards */
#define has_thrown obj.v2                                    /* bones: the wait for the next is one of four */

void skeleton_s4_works(u8 x)
{
    skeleton_dies(x);
    /* 0 skeleton_s4_set_up, 1 object_next_state, 2 skeleton_s4_comes_closer, 3 skeleton_s4_backs_off,
       4 skeleton_s4_throws, 5 skeleton_s4_leaps, 6 skeleton_s4_falls_apart */
    run_nth(0xC941, obj.state[x], x);
}

void skeleton_s4_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.timer[x] = rd(0xC96F + obj.param[x]);
    goes_right[x] = 0;
    has_thrown[x] = 0;
}

static void next_animation(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* ---- to and fro ---- */

void skeleton_s4_comes_closer(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = way_to_hero(x) & 1;
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    skeleton_s4_minds_edge(x);
}

void skeleton_s4_backs_off(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = (way_to_hero(x) & 1) ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    skeleton_s4_minds_edge(x);
}

/* Without floor at one of three places below it, it leaps on; at a wall, away from it. Otherwise it throws when it is
 * time to. */
void skeleton_s4_minds_edge(u8 x)
{
    arg[4] = FEET;
    probe_level(9, x);
    if (probes.kind[0] & probes.kind[1] & probes.kind[2] & FLOOR) {
        arg[4] = FEET;
        probe_level(0x22, x);
        if (!(arg[3] & WALL_THERE)) {
            if (--obj.timer[x] != 0) return;
            next_animation(x);
            obj.state[x] = THROWS;
            return;
        }
        goes_right[x] ^= 1;
    }
    next_animation(x);
    obj.step[x] = 0;
    obj.state[x] = LEAPS;
}

/* ---- the bone ---- */

void skeleton_s4_throws(u8 x)
{
    enum { ARM_IS_FORWARD = 0x6B, WAITS = 0xCAC7 };          /* a picture, a table */
    bool ended = true;
    u8 bone;

    if (obj.param[x] != THROWS_WHEN_NEAR || distance_x(x, NULL) < 0x70) {
        bool changes = faces_hero_and_animates(x, THROWING, ANIMATIONS, &ended);
        if (!ended) {
            if (!changes || obj.picture[x] != ARM_IS_FORWARD) return;
            if (free_slot_from_30(&bone, NULL)) object_make(BONE, x, bone);
            return;
        }
    }
    next_animation(x);
    obj.state[x] = BACKS_OFF;
    has_thrown[x]++;
    obj.timer[x] = rd(WAITS + (has_thrown[x] & 3));
}

/* It flies in an arc, as far as the hero is away. */
void skeleton_s4_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xC9EF);
        add_speed_y(x, 0x0024);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -16;                                    /* from the feet up to the hand */
    object_moves_y(x);
    set_speed_x(x, nth(0xCBED, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0480);
    if (way_to_hero(x) & 1) turn_speed_x(x);
}

/* ---- the leap ---- */

void skeleton_s4_leaps(u8 x)
{
    /* 0 skeleton_s4_jumps_off, 1 skeleton_s4_lands, 2 skeleton_gets_up */
    run_nth(0xCADD, obj.step[x], x);
}

void skeleton_s4_jumps_off(u8 x)
{
    bool ended;

    faces_hero_and_animates(x, CROUCHING, ANIMATIONS, &ended);
    if (!ended) return;
    set_speed_x(x, nth(0xCB12, goes_right[x]));
    set_speed_y(x, -0x0300);
    next_animation(x);
    obj.timer[x] = 1;
    obj.step[x]++;
}

void skeleton_s4_lands(u8 x)
{
    if (fall_and_probe(FEET, x, NULL)) obj.step[x]++;
}

/* ---- its end ---- */

void skeleton_s4_falls_apart(u8 x)
{
    enum { PARTS = 6, HOW_THEY_FLY = 0xCB82 };               /* for each: how long, which bone, and its speeds */
    u8 part;

    for (u8 n = 0; n < PARTS; n++) {
        game.other = n;
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(SKELETON_PART, x, part);
        obj.left[part] = obj.left[x];
        game.self = x;
        u16 its = HOW_THEY_FLY + (n << 3);
        obj.timer[part] = rd(its);
        obj.v1[part] = rd(its + 1);
        set_speed_x(part, rd16_high_first(its + 2));
        set_speed_y(part, rd16_high_first(its + 4));
    }
    object_clear(x);
}
