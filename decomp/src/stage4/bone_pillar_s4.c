/* Stage 4's bone pillars: dragon skulls on top of each other that spit fire to both sides, two of them, or six.
 * enemies/bone_pillar.c says how they live and has most of it; here is what goes with this stage's tables: setting a
 * pillar up, its fall when a skull is gone from it, and the shots. Each skull is an object of its own. */
#include "objects.h"

enum { PILLAR_SKULL = 0x52, PILLAR_FIREBALL, PILLAR_FLAMES, PILLAR_GLOW };   /* kinds */
enum { PILLAR_WAITS = 1, PILLAR_BREAKS = 4 };                /* a skull's states */
enum { FEET = 0x0C };                                        /* where it feels the floor: objects/probing.c */
enum { FLOOR = 1 };                                          /* probe_level: asked for with others, and found */

/* a skull (more of it in enemies/bone_pillar.c) */
#define skulls_below obj.param
#define pillar_first obj.v9                                  /* the slot of the lowest */
#define pillar_last obj.weapon                               /* and of the one that was the highest */
#define pillar_turned obj.v4
#define pillar_shot obj.v5                                   /* which of the three */
#define pillar_animation obj.v6                              /* 0: it looks the way it did at first */
#define pillar_shots_left obj.v7
/* a shot */
#define shot_kind obj.timer                                  /* 0 a fireball, 1 one that falls, 2 flames */
#define shot_pillar obj.v2                                   /* the slot of the skull it comes from */
#define shot_time obj.v1                                     /* frames */

/* ---- the skulls ---- */

void bone_pillar_s4_works(u8 x)
{
    bone_pillar_stops_hero(x);
    bone_pillar_dies_when_beaten(x);
    if (bone_pillar_skips_frame(x)) return;
    bone_pillar_s4_falls(x);
    bone_pillar_s4_box(x);
    /* 0 bone_pillar_s4_set_up, 1 bone_pillar_waits, 2 bone_pillar_turns, 3 bone_pillar_s4_shoots,
       4 bone_pillar_s4_breaks */
    run_nth(0xD19E, obj.state[x], x);
}

/* It feels for the floor at the pillar's foot, so all of them fall at once, by as many as are gone below them. */
void bone_pillar_s4_falls(u8 x)
{
    if (obj.state[x] == 0 || obj.y_page[x] != 0) return;
    u8 to_the_foot = skulls_below[x] << 4;
    add_y(x, to_the_foot);
    object_moves_y(x);
    gravity_to_limit(x);
    arg[4] = FEET;
    probe_level(9, x);
    if (arg[3] & FLOOR) set_speed_y(x, 0);
    add_y(x, -to_the_foot);
}

/* The breaking one does no harm. */
void bone_pillar_s4_box(u8 x)
{
    enum { WHOLE = 0x8A, IN_PIECES = 0x90 };                 /* the first pictures of both */

    bool whole = obj.picture[x] < IN_PIECES;
    obj.side[x] = whole ? 2 : 0;
    obj.box_x[x] = whole ? rd(0xD273 + (u8)(obj.picture[x] - WHOLE)) : 0;
}

/* The room has the lowest, whose parameter is the number of the others: it makes them, in the slots behind its own.
 * They look to the right and to the left by turns. */
void bone_pillar_s4_set_up(u8 x)
{
    enum { MADE_BY_LOWEST = 0x80 };

    object_set_up(x, NULL);
    if (!(obj.param[x] & MADE_BY_LOWEST)) {
        pillar_first[x] = x;
        pillar_last[x] = x + obj.param[x];
        u8 skull = x + 1, below = 1;
        do {
            object_clear(skull);
            object_make(PILLAR_SKULL, x, skull);
            obj.param[skull] = MADE_BY_LOWEST + below;
            pillar_first[skull] = x;
            pillar_last[skull] = pillar_last[x];
            below++;
            skull++;
        } while (--obj.param[x] != 0);
    }
    skulls_below[x] = obj.param[x] & ~MADE_BY_LOWEST;
    obj.left[x] = (skulls_below[x] & 1) ^ 1;
    bone_pillar_takes_place(x, 0xD2EE);
    bone_pillar_waits_to_turn(x, 0xD304);
    bone_pillar_waits_to_shoot(x, 0xD320);
}

/* The others are counted anew, from the lowest that is left: they fall as far as they have fewer below them now. */
void bone_pillar_s4_breaks(u8 x)
{
    if (!animation_ended(x, nth(0xD530, pillar_turned[x] & 1))) return;
    u8 end = pillar_last[x] + 1;
    u8 skull = pillar_first[x], first = skull, below = 0;
    do {
        if (obj.kind[skull] == PILLAR_SKULL && obj.state[skull] < PILLAR_BREAKS) {
            if (below == 0) first = skull;
            skulls_below[skull] = below;
            pillar_first[skull] = first;
            below++;
        }
        skull++;
    } while (skull < end);
    object_clear(x);
}

/* ---- it shoots ---- */

void bone_pillar_s4_shoots(u8 x)
{
    /* 0 bone_pillar_chooses_shot, 1 bone_pillar_s4_lets_go, 2 bone_pillar_spits, 3 bone_pillar_s4_shoots_again */
    run_nth(0xD3D0, obj.step[x], x);
}

/* The shot comes to be at the mouth; it finds its way there itself. */
void bone_pillar_s4_lets_go(u8 x)
{
    enum { SHOT_KINDS = 0xD480 };
    u8 shot;

    if (!free_slot_from_30(&shot, NULL)) {
        bone_pillar_s4_has_shot(x);
        return;
    }
    game.other = shot;
    object_make(rd(SHOT_KINDS + pillar_shot[x]), x, shot);
    shot_kind[shot] = pillar_shot[x];
    shot_pillar[shot] = x;
    obj.left[shot] = obj.left[x];
    if (pillar_animation[x] == 0) {
        obj.speed_x[shot] = -8;
    } else {
        obj.speed_x[shot] = -18;
        obj.left[shot] ^= 1;
    }
    obj.step[x]++;
}

void bone_pillar_s4_shoots_again(u8 x)
{
    if (--pillar_shots_left[x] == 0) {
        bone_pillar_s4_has_shot(x);
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = 1;
}

void bone_pillar_s4_has_shot(u8 x)
{
    obj.state[x] = PILLAR_WAITS;
    obj.picture[x] = pillar_animation[x] == 0 ? 0x8A : 0x8D;
}

/* ---- the fireballs, straight ones and those that fall ---- */

void bone_pillar_s4_fireball_works(u8 x)
{
    /* 0 bone_pillar_s4_fireball_set_up, 1 bone_pillar_fireball_waits, 2 bone_pillar_fireball_flies */
    run_nth(0xD55C, obj.state[x], x);
}

static void go_to_mouth(u8 x)
{
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
}

/* A light at the mouth goes before it. False when there is no slot for that. */
static bool make_glow(u8 x, u8 *glow)
{
    if (!free_slot_from_50(glow)) return false;
    object_make(PILLAR_GLOW, x, *glow);
    shot_pillar[*glow] = shot_pillar[x];
    return true;
}

void bone_pillar_s4_fireball_set_up(u8 x)
{
    enum { SPEEDS = 0xD5AF };                                /* across and down, for both sides of each kind */
    u8 glow;

    object_set_up(x, NULL);
    shot_time[x] = 0x28;
    go_to_mouth(x);
    u8 which = (shot_kind[x] << 3) + (obj.left[x] << 2);
    set_speed_x(x, rd16(SPEEDS + which));
    set_speed_y(x, rd16(SPEEDS + 2 + which));
    make_glow(x, &glow);
}

/* ---- the flames ---- */

void bone_pillar_s4_flames_work(u8 x)
{
    bone_pillar_s4_flames_act(x);
    bone_pillar_shot_follows(x);
}

void bone_pillar_s4_flames_act(u8 x)
{
    /* 0 bone_pillar_s4_flames_set_up, 1 bone_pillar_flame_waits, 2 bone_pillar_s4_flames_burn */
    run_nth(0xD642, obj.state[x], x);
}

void bone_pillar_s4_flames_set_up(u8 x)
{
    u8 glow;

    object_set_up(x, NULL);
    shot_time[x] = 0x40;
    go_to_mouth(x);
    if (make_glow(x, &glow)) obj.timer[glow] = 1;
    obj.speed_x[x] = rd(0xD67D + obj.left[x]);
    object_moves_x(x);
}

void bone_pillar_s4_flames_burn(u8 x)
{
    animate(x, 0xD6AE);
    bone_pillar_s4_flames_box(x);
    if (--shot_time[x] == 0) object_clear(x);
}

/* They reach further with each picture. */
void bone_pillar_s4_flames_box(u8 x)
{
    enum { FIRST_FLAMES = 0x9C, BOXES = 0xD6F3 };

    u16 box = BOXES + (u8)((obj.picture[x] - FIRST_FLAMES) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}
