/* Skeletons and the bone dragon, as far as the stages share them: the skeleton that crouches and leaps, the bones of a
 * beaten one flying about, and the bone dragon's body falling apart. */
#include "objects.h"

/* ---- the leaping skeleton ---- */

enum { SKELETON_WALKS = 3 };
enum { CROUCHES = 4, GETS_UP = 6 };                          /* where its animations are in the stage's table of them */

void skeleton_leaps(u8 x, u16 steps)
{
    /* 0 skeleton_jumps_off, 1 skeleton_lands, 2 skeleton_gets_up */
    run_nth(steps, obj.step[x], x);
}

/* It crouches, and then leaps towards the middle of the screen. */
void skeleton_jumps_off(u8 x, u16 table)
{
    enum { SPEEDS = 0x14A };                                 /* in the same table */
    bool ended;

    faces_hero_and_animates(x, CROUCHES, table, &ended);
    if (!ended) return;
    game.other = obj.x[x] < 0x80;
    obj.speed_x[x] = rd(table + SPEEDS + game.other);
    obj.speed_y[x] = -3;
    obj.speed_x_part[x] = 0;
    obj.speed_y_part[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

void skeleton_lands(u8 x)
{
    if (fall_and_probe(4, x, NULL)) obj.step[x]++;
}

void skeleton_gets_up(u8 x, u16 table)
{
    bool ended;

    faces_hero_and_animates(x, GETS_UP, table, &ended);
    if (!ended) return;
    obj.state[x] = SKELETON_WALKS;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = 0;
}

/* A bone or the skull of a beaten skeleton: obj.timer says which. It tumbles away from the hero, and burns after v1
 * frames. */
void skeleton_part_works(u8 x, u16 animations)
{
    enum { FLAMES = 0x9B };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        if (way_to_hero(x) & 1) turn_speed_x(x);
        return;
    }
    if (--obj.v1[x] == 0) {
        obj.kind[x] = FLAMES;
        obj.state[x] = 0;
        return;
    }
    animate(x, nth(animations, obj.timer[x]));
    gravity(x);
    object_moves(x);
}

/* ---- the bone dragon's body: when the head is beaten, the bones fly off, fall to the floor, blink, hop, and are gone
 * ---- */

#define bone_which obj.v7
#define bone_becomes obj.v8                                  /* the kind: flames of one size or another */
#define bone_blinks obj.v9

void bone_dragon_body_falls_apart(u8 x, u16 steps)
{
    /* 0 bone_dragon_body_flies_off, 1 bone_dragon_body_drops, 2 bone_dragon_body_blinks */
    run_nth(steps, obj.step[x], x);
}

void bone_dragon_body_flies_off(u8 x, u16 speeds)
{
    u8 its = bone_which[x] << 2;
    set_speed_x(x, rd16(speeds + its));
    set_speed_y(x, rd16(speeds + 2 + its));
    obj.side[x] = 0;
    obj.class[x] &= 0x87;
    obj.step[x]++;
}

void bone_dragon_body_drops(u8 x)
{
    if (obj.y_page[x] != 0) {
        object_clear(x);
        return;
    }
    if (!fall_and_probe(0, x, NULL)) return;
    bone_blinks[x] = 0x20;
    obj.step[x]++;
}

void bone_dragon_body_blinks(u8 x, u16 pictures)
{
    if (--bone_blinks[x] != 0) {
        obj.picture[x] = rd(pictures + (bone_blinks[x] & 1));
        return;
    }
    set_speed_y(x, -0x0400 | obj.speed_y_part[x]);
    object_moves_y(x);
    set_speed_y(x, -0x0001);
    obj.kind[x] = bone_becomes[x];
    obj.state[x] = 0;
}

/* ---- its fire: it goes from bone to bone through the neck, and leaves the mouth towards the hero ---- */

#define fire_bone obj.v1
#define fire_waits obj.v2

void bone_dragon_fire_set_up(u8 x)
{
    object_set_up(x, NULL);
    fire_waits[x] = 8;
    fire_bone[x] = 9;
}

/* Not a routine of the game: bytes in the middle of the stage 4 dragon's fire, which something else would run as code
 * if its state went past the end of its table. It never does. */
void bone_dragon_fire_misread(u8 a, u8 x)
{
    u8 v = a & zp[(u8)(0xDE + x)];
    if ((s8)v < 0) return;
    u8 angle = angle_to_hero(x);
    if (angle < 0x40 || angle >= 0xC0) {
        object_clear(x);
        return;
    }
    SET16(tmp[0], 0x03C0);
    set_speed_by_angle(angle, x);
    obj.side[x] = 2;
    obj.state[x]++;
}
