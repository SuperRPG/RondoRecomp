/* The bone pillars of stage 3': dragon skulls on top of each other that spit fire to both sides. enemies/bone_pillar.c
 * says how they live and has most of it; here is what goes with this stage's tables: setting a pillar up, its fall when
 * a skull is gone from it, and the shots. Each skull is an object of its own. */
#include "objects.h"

enum { PILLAR_SKULL = 0x3C, PILLAR_GLOW = 0x3F };            /* kinds; the shots' are in a table */
enum { PILLAR_WAITS = 1, PILLAR_BREAKS = 4 };                /* a skull's states */
enum { LETS_GO = 1 };                                        /* a step of shooting */
enum { FEET = 0x0A };                                        /* where it feels the floor: objects/probing.c */
enum { FLOOR = 1, STAND_ON_IT = 8, ON_FLOOR = 1 };           /* probe_level: asked for, and found */

/* a skull (more of it in enemies/bone_pillar.c) */
#define skulls_below obj.param
#define pillar_first obj.v9                                  /* the slot of the lowest */
#define pillar_last obj.weapon                               /* and of the one that was the highest */
#define pillar_turned obj.v4                                 /* how often: when odd it looks the other way */
#define pillar_shot obj.v5                                   /* which of the three */
#define pillar_looks_back obj.v6                             /* it looks to the other side at the moment */
#define pillar_shots_left obj.v7
/* a shot */
#define shot_kind obj.timer                                  /* 0 a fireball, 1 one that falls, 2 flames */
#define shot_pillar obj.v2                                   /* the slot of the skull it comes from */
#define shot_time obj.v1                                     /* frames */

/* ---- the skulls ---- */

void bone_pillar_s3x_works(u8 x)
{
    bone_pillar_stops_hero(x);
    bone_pillar_dies_when_beaten(x);
    if (bone_pillar_skips_frame(x)) return;
    bone_pillar_s3x_falls(x);
    bone_pillar_s3x_box_by_picture(x);
    /* 0 bone_pillar_s3x_set_up, 1 bone_pillar_waits, 2 bone_pillar_turns, 3 bone_pillar_s3x_shoots,
       4 bone_pillar_s3x_breaks */
    run_nth(0xBF84, obj.state[x], x);
}

static u8 way_to_foot(u8 x)
{
    return skulls_below[x] << 4;
}

/* It feels for the floor at the pillar's foot, so all of them fall at once, by as many as are gone below them. */
void bone_pillar_s3x_falls(u8 x)
{
    if (obj.state[x] == 0 || obj.y_page[x] != 0) return;
    int foot = obj.y[x] + way_to_foot(x);
    obj.y[x] = foot;
    bone_pillar_s3x_drops(x, foot > 0xFF);
}

/* The rest of it, from the high byte of that sum on. (Here the original's code goes on in the next bank.) */
void bone_pillar_s3x_drops(u8 x, bool on_next_page)
{
    obj.y_page[x] += on_next_page;
    object_moves_y(x);
    gravity_to_limit(x);
    arg[4] = FEET;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (arg[3] & ON_FLOOR) set_speed_y(x, 0);
    add_y(x, -way_to_foot(x));
}

/* The breaking one does no harm. */
void bone_pillar_s3x_box_by_picture(u8 x)
{
    enum { WHOLE = 0x5C, IN_PIECES = 0x62 };                 /* the first pictures of both */

    bool whole = obj.picture[x] < IN_PIECES;
    obj.side[x] = whole ? 2 : 0;
    obj.box_x[x] = whole ? rd(0xC059 + (u8)(obj.picture[x] - WHOLE)) : 0;
}

/* The room has the lowest, whose parameter is the number of the others: it makes them, in the slots behind its own.
 * They look to the right and to the left by turns. */
void bone_pillar_s3x_set_up(u8 x)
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
    bone_pillar_takes_place(x, 0xC0D4);
    bone_pillar_waits_to_turn(x, 0xC0EA);
    bone_pillar_waits_to_shoot(x, 0xC106);
}

/* The others are counted anew, from the lowest that is left: they fall as far as they have fewer below them now. */
void bone_pillar_s3x_breaks(u8 x)
{
    if (!animation_ended(x, nth(0xC316, pillar_turned[x] & 1))) return;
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

void bone_pillar_s3x_shoots(u8 x)
{
    /* 0 bone_pillar_chooses_shot, 1 bone_pillar_s3x_lets_go, 2 bone_pillar_spits, 3 bone_pillar_s3x_shoots_again */
    run_nth(0xC1B6, obj.step[x], x);
}

/* The shot is at the mouth from the start, but waits in its glow. */
void bone_pillar_s3x_lets_go(u8 x)
{
    enum { SHOT_KINDS = 0xC266 };
    u8 shot;

    if (!free_slot_from_30(&shot, NULL)) {
        bone_pillar_s3x_has_shot(x);
        return;
    }
    game.other = shot;
    object_make(rd(SHOT_KINDS + pillar_shot[x]), x, shot);
    shot_kind[shot] = pillar_shot[x];
    shot_pillar[shot] = x;
    obj.left[shot] = obj.left[x];
    obj.speed_x[shot] = -8;
    if (pillar_looks_back[x] != 0) {
        obj.speed_x[shot] = -18;
        obj.left[shot] ^= 1;
    }
    obj.step[x]++;
}

void bone_pillar_s3x_shoots_again(u8 x)
{
    if (--pillar_shots_left[x] == 0) {
        bone_pillar_s3x_has_shot(x);
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = LETS_GO;
}

void bone_pillar_s3x_has_shot(u8 x)
{
    enum { LOOKS_AHEAD = 0x5C, LOOKS_BACK = 0x5F };          /* pictures */

    obj.state[x] = PILLAR_WAITS;
    obj.picture[x] = pillar_looks_back[x] ? LOOKS_BACK : LOOKS_AHEAD;
}

/* ---- a fireball ---- */

void bone_pillar_s3x_fireball_works(u8 x)
{
    /* 0 bone_pillar_s3x_fireball_set_up, 1 bone_pillar_fireball_waits, 2 bone_pillar_fireball_flies */
    run_nth(0xC342, obj.state[x], x);
}

void bone_pillar_s3x_fireball_set_up(u8 x)
{
    enum { SPEEDS = 0xC395 };                                /* for each kind to the left and to the right */
    u8 glow;

    object_set_up(x, NULL);
    shot_time[x] = 0x28;
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
    u16 speeds = SPEEDS + (u8)((shot_kind[x] << 3) + (obj.left[x] << 2));
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    if (!free_slot_from_50(&glow)) return;
    object_make(PILLAR_GLOW, x, glow);
    shot_pillar[glow] = shot_pillar[x];
}

/* ---- a row of flames from the mouth ---- */

void bone_pillar_s3x_flames_work(u8 x)
{
    bone_pillar_s3x_flames_act(x);
    bone_pillar_shot_follows(x);
}

void bone_pillar_s3x_flames_act(u8 x)
{
    /* 0 bone_pillar_s3x_flames_set_up, 1 bone_pillar_flame_waits, 2 bone_pillar_s3x_flames_burn */
    run_nth(0xC428, obj.state[x], x);
}

void bone_pillar_s3x_flames_set_up(u8 x)
{
    u8 glow;

    object_set_up(x, NULL);
    shot_time[x] = 0x40;
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
    if (free_slot_from_50(&glow)) {
        object_make(PILLAR_GLOW, x, glow);
        shot_kind[glow] = 1;
        shot_pillar[glow] = shot_pillar[x];
    }
    obj.speed_x[x] = rd(0xC463 + obj.left[x]);
    object_moves_x(x);
}

void bone_pillar_s3x_flames_burn(u8 x)
{
    animate(x, 0xC494);
    bone_pillar_s3x_flames_box(x);
    if (--shot_time[x] == 0) object_clear(x);
}

void bone_pillar_s3x_flames_box(u8 x)
{
    enum { FIRST_PICTURE = 0x6E, BOXES = 0xC4D9 };

    u16 box = BOXES + (u8)((obj.picture[x] - FIRST_PICTURE) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}
