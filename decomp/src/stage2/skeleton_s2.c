/* The skeletons of stage 2's garden. One walks to and fro at some distance from the hero, throws a bone from time to
 * time, and leaps where the floor ends. Beaten, it falls into its bones, which fly about and burn (enemies/bones.c). */
#include "objects.h"

enum { BONE = 0x23, SKELETON_PART };                         /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, LEAPS };         /* its states */
enum { STAGE_NAME = 0x54, NAME_PICTURE = 4 };                /* a slot; and as long as the name is shown */
enum { STEPS = 0xB804, THROW_TIMES = 0xB806, ANIMATIONS = 0xB82C };
enum { THROWING = 2, CROUCHING = 4 };                        /* where its animations are in the table of them */
enum { FLOOR = 1 };                                          /* probes.kind */

#define goes_right obj.v1                                    /* it may walk backwards */
#define has_thrown obj.v2                                    /* bones: the wait for the next is one of four */

void skeleton_s2_works(u8 x)
{
    skeleton_dies(x);
    /* 0 skeleton_set_up, 1 skeleton_s2_waits_for_title, 2 skeleton_s2_comes_closer, 3 skeleton_s2_backs_off,
     * 4 skeleton_s2_throws, 5 skeleton_s2_leaps, 6 skeleton_s2_falls_apart */
    run_nth(0xB7A3, obj.state[x], x);
}

void skeleton_s2_waits_for_title(u8 x)
{
    if (obj.picture[STAGE_NAME] == NAME_PICTURE) return;
    if (fall_and_probe(4, x, NULL)) obj.state[x]++;
}

void skeleton_s2_comes_closer(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    skeleton_s2_minds_edge(x);
}

void skeleton_s2_backs_off(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    skeleton_s2_minds_edge(x);
}

/* Without floor at one of three places below it, it leaps. Otherwise it throws when it is time to. */
void skeleton_s2_minds_edge(u8 x)
{
    arg[4] = 4;
    probe_level(9, x);
    if (!(probes.kind[0] & probes.kind[1] & probes.kind[2] & FLOOR)) {
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.step[x] = 0;
        obj.state[x] = LEAPS;
        return;
    }
    if (--obj.timer[x] != 0) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = THROWS;
}

void skeleton_s2_throws(u8 x)
{
    enum { ARM_IS_FORWARD = 0x32 };                          /* a picture */
    bool ended;
    u8 bone;

    bool changes = faces_hero_and_animates(x, THROWING, ANIMATIONS, &ended);
    if (ended) {
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.state[x] = BACKS_OFF;
        has_thrown[x]++;
        obj.timer[x] = rd(THROW_TIMES + (has_thrown[x] & 3));
        return;
    }
    if (!changes || obj.picture[x] != ARM_IS_FORWARD) return;
    if (free_slot_from_30(&bone, NULL)) object_make(BONE, x, bone);
}

void skeleton_s2_leaps(u8 x)
{
    /* 0 skeleton_s2_jumps_off, 1 skeleton_lands, 2 skeleton_gets_up */
    run_nth(0xB91D, obj.step[x], x);
}

void skeleton_s2_jumps_off(u8 x)
{
    bool ended;
    faces_hero_and_animates(x, CROUCHING, ANIMATIONS, &ended);
    if (!ended) return;
    set_speed_x(x, rd(0xB948 + goes_right[x]) << 8);
    set_speed_y(x, -0x0300);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

void skeleton_s2_falls_apart(u8 x)
{
    enum { PARTS = 6 };
    u8 part;

    for (u8 n = 0; n < PARTS; n++) {
        game.other = n;
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(SKELETON_PART, x, part);
        obj.left[part] = obj.left[x];
        game.self = x;
        u16 its = 0xB9B6 + (n << 3);
        obj.timer[part] = rd(its);
        obj.v1[part] = rd(its + 1);
        set_speed_x(part, rd16_high_first(its + 2));
        set_speed_y(part, rd16_high_first(its + 4));
    }
    object_clear(x);
}

/* It flies in an arc, as far as the hero is away. */
void skeleton_s2_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xB848);
        add_speed_y(x, 0x24);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -16;                                    /* from the feet up to the hand */
    object_moves_y(x);
    set_speed_x(x, nth(0xBA21, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0480);
    if (way_to_hero(x) & 1) turn_speed_x(x);
}
