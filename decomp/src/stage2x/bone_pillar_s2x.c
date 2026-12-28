/* The bone pillars of stage 2', on the bridge: enemies/bone_pillar.c with this stage's tables. Their shots are
 * fireballs and a row of flames. */
#include "objects.h"

enum { SKULL = 0x26, GLOW = 0x29 };                          /* kinds; the shots' are in a table */
enum { PILLAR_WAITS = 1, PILLAR_DIES = 4 };                  /* states of a skull */
enum { FLOOR = 1, STAND_ON_IT = 8, ON_FLOOR = 1 };           /* probe_level */
enum { ITS_SIZE = 4 };                                       /* which places it feels at */
enum { SKULL_HIGH = 16 };

/* a skull */
#define skull_number obj.param                               /* from the bottom, 0 to n; the lowest begins with how many
                                                                there are above it, and makes them, with this bit: */
enum { IS_ABOVE = 0x80 };
#define skull_bottom obj.v9                                  /* the slot of the lowest, and of the last after it */
#define skull_top obj.weapon
#define pillar_turned obj.v4                                 /* as in bone_pillar.c */
#define pillar_shot obj.v5
#define pillar_animation obj.v6
#define pillar_shots_left obj.v7
/* a shot */
#define shot_sort obj.timer                                  /* pillar_shot */
#define shot_pillar obj.v2
#define shot_waits_for obj.v1
#define flames_burn_for obj.v1

void bone_pillar_s2x_works(u8 x)
{
    bone_pillar_stops_hero(x);
    bone_pillar_dies_when_beaten(x);
    if (bone_pillar_skips_frame(x)) return;
    bone_pillar_s2x_falls(x);
    bone_pillar_s2x_box_by_picture(x);
    /* 0 bone_pillar_s2x_set_up, 1 bone_pillar_waits, 2 bone_pillar_turns, 3 bone_pillar_s2x_shoots,
       4 bone_pillar_s2x_breaks */
    run_nth(0xB853, obj.state[x], x);
}

/* Onto the floor; it feels for that at the foot of the pillar. */
void bone_pillar_s2x_falls(u8 x)
{
    if (obj.state[x] == 0 || obj.y_page[x] != 0) return;
    add_y(x, (u8)(skull_number[x] * SKULL_HIGH));
    object_moves_y(x);
    gravity_to_limit(x);
    arg[4] = ITS_SIZE;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (arg[3] & ON_FLOOR) set_speed_y(x, 0);
    add_y(x, -(u8)(skull_number[x] * SKULL_HIGH));
}

void bone_pillar_s2x_box_by_picture(u8 x)
{
    enum { BREAKING = 7 };                                   /* its pictures from here on */

    if (obj.picture[x] >= BREAKING) {
        obj.side[x] = 0;
        obj.box_x[x] = 0;
        return;
    }
    obj.side[x] = 2;
    obj.box_x[x] = rd(0xB928 + (u8)(obj.picture[x] - 1));
}

/* The lowest makes the others. (There are always some: without any it would make 256.) */
void bone_pillar_s2x_set_up(u8 x)
{
    object_set_up(x, NULL);
    if (!(skull_number[x] & IS_ABOVE)) {
        skull_bottom[x] = x;
        skull_top[x] = x + skull_number[x];
        u8 n = 0;
        do {
            n++;
            u8 above = x + n;
            object_clear(above);
            object_make(SKULL, x, above);
            skull_number[above] = IS_ABOVE | n;
            skull_bottom[above] = x;
            skull_top[above] = skull_top[x];
        } while (--skull_number[x] != 0);
    }
    skull_number[x] &= ~IS_ABOVE;
    obj.left[x] = (skull_number[x] & 1) ^ 1;                 /* one to each side in turn */
    bone_pillar_takes_place(x, 0xB9A3);
    bone_pillar_waits_to_turn(x, 0xB9B9);
    bone_pillar_waits_to_shoot(x, 0xB9D5);
}

/* ---- it shoots ---- */

void bone_pillar_s2x_shoots(u8 x)
{
    /* 0 bone_pillar_chooses_shot, 1 bone_pillar_s2x_lets_go, 2 bone_pillar_spits, 3 bone_pillar_s2x_shoots_again */
    run_nth(0xBA85, obj.step[x], x);
}

void bone_pillar_s2x_lets_go(u8 x)
{
    u8 shot;

    if (!free_slot_from_30(&shot, NULL)) {
        bone_pillar_s2x_has_shot(x);
        return;
    }
    game.other = shot;
    object_make(rd(0xBB35 + pillar_shot[x]), x, shot);
    shot_sort[shot] = pillar_shot[x];
    obj.left[shot] = obj.left[x];
    shot_pillar[shot] = x;
    if (pillar_animation[x] != 0) {                          /* it looks the other way */
        obj.speed_x[shot] = -18;
        obj.left[shot] ^= 1;
    } else {
        obj.speed_x[shot] = -8;
    }
    obj.step[x]++;
}

void bone_pillar_s2x_shoots_again(u8 x)
{
    enum { LETS_GO = 1 };                                    /* a step */

    if (--pillar_shots_left[x] == 0) {
        bone_pillar_s2x_has_shot(x);
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = LETS_GO;
}

void bone_pillar_s2x_has_shot(u8 x)
{
    obj.state[x] = PILLAR_WAITS;
    obj.picture[x] = pillar_animation[x] == 0 ? 1 : 4;
}

/* ---- it breaks ---- */

/* The others are counted anew, and those above come down. */
void bone_pillar_s2x_breaks(u8 x)
{
    if (!animation_ended(x, nth(0xBBE5, pillar_turned[x] & 1))) return;
    u8 slot = skull_bottom[x], end = skull_top[x] + 1;
    u8 bottom = slot, n = 0;
    do {
        if (obj.kind[slot] == SKULL && obj.state[slot] < PILLAR_DIES) {
            if (n == 0) bottom = slot;
            skull_number[slot] = n;
            skull_bottom[slot] = bottom;
            n++;
        }
        slot++;
    } while (slot < end);
    object_clear(x);
}

/* ---- the shots ---- */

void bone_pillar_s2x_fireball_works(u8 x)
{
    /* 0 bone_pillar_s2x_fireball_set_up, 1 bone_pillar_fireball_waits, 2 bone_pillar_fireball_flies */
    run_nth(0xBC11, obj.state[x], x);
}

/* It waits inside the mouth, which glows. */
void bone_pillar_s2x_fireball_set_up(u8 x)
{
    u8 glow;

    object_set_up(x, NULL);
    shot_waits_for[x] = 0x28;
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
    u16 speeds = 0xBC64 + (u8)((shot_sort[x] << 3) + (obj.left[x] << 2));
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    if (!free_slot_from_50(&glow)) return;
    object_make(GLOW, x, glow);
    shot_pillar[glow] = shot_pillar[x];
}

void bone_pillar_s2x_flames_work(u8 x)
{
    bone_pillar_s2x_flames_act(x);
    bone_pillar_shot_follows(x);
}

void bone_pillar_s2x_flames_act(u8 x)
{
    /* 0 bone_pillar_s2x_flames_set_up, 1 bone_pillar_flame_waits, 2 bone_pillar_s2x_flames_burn */
    run_nth(0xBCF7, obj.state[x], x);
}

/* In front of the mouth, which glows for one frame only here. */
void bone_pillar_s2x_flames_set_up(u8 x)
{
    enum { AHEAD = 0xBD32 };                                 /* by how much, for left and right */
    u8 glow;

    object_set_up(x, NULL);
    flames_burn_for[x] = 0x40;
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
    if (free_slot_from_50(&glow)) {
        object_make(GLOW, x, glow);
        obj.timer[glow] = 1;
        shot_pillar[glow] = shot_pillar[x];
    }
    obj.speed_x[x] = rd(AHEAD + obj.left[x]);
    object_moves_x(x);
}

void bone_pillar_s2x_flames_burn(u8 x)
{
    animate(x, 0xBD63);
    bone_pillar_s2x_flames_box(x);
    if (--flames_burn_for[x] == 0) object_clear(x);
}

void bone_pillar_s2x_flames_box(u8 x)
{
    enum { FIRST_PICTURE = 0x13 };
    u16 box = 0xBDA8 + (u8)((obj.picture[x] - FIRST_PICTURE) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}
