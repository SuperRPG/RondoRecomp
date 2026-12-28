/* The bone pillar of stage 3, with fire: enemies/bone_pillar.c has what the stages share. The skull at the bottom
 * makes the ones above it, and keeps the slots of them all; when one breaks, those above drop. */
#include "objects.h"

enum { BONE_PILLAR = 0x30, FIREBALL, FLAMES, GLOW };         /* kinds */
enum { FLOOR = 1, STAND_ON_IT = 8, ON_FLOOR = 1 };           /* objects/probing.c */

/* a skull */
#define skull_place obj.param                                /* how many are under it; bit 7: another one made it */
#define pillar_first obj.v9                                  /* the slots of the pillar's skulls: from here */
#define pillar_last obj.weapon                               /* to here */
#define pillar_turned obj.v4                                 /* how often: when odd it looks the other way */
#define pillar_shot obj.v5                                   /* which of the three */
#define pillar_looks_back obj.v6                             /* it looks to the other side at the moment */
#define pillar_shots_left obj.v7
enum { PILLAR_WAITS = 1, PILLAR_DIES = 4 };                  /* its states */
enum { LETS_GO = 1 };                                        /* a step of shooting */
enum { MADE = 0x80 };

/* a shot */
#define shot_pillar obj.v2                                   /* the slot of the skull it comes from */
#define shot_kind obj.timer                                  /* pillar_shot */
#define shot_waits obj.v1                                    /* frames; the flames burn for so long, too */

/* ---- a skull ---- */

void bone_pillar_s3_works(u8 x)
{
    bone_pillar_stops_hero(x);
    bone_pillar_dies_when_beaten(x);
    if (bone_pillar_skips_frame(x)) return;
    bone_pillar_s3_falls(x);
    bone_pillar_s3_box_by_picture(x);
    /* 0 bone_pillar_s3_set_up, 1 bone_pillar_waits, 2 bone_pillar_turns, 3 bone_pillar_s3_shoots,
       4 bone_pillar_s3_breaks */
    run_nth(0xCC64, obj.state[x], x);
}

/* The floor is felt for the whole pillar, at its foot. */
void bone_pillar_s3_falls(u8 x)
{
    if (obj.state[x] == 0 || obj.y_page[x] != 0) return;
    add_y(x, (u8)(skull_place[x] << 4));
    object_moves_y(x);
    gravity_to_limit(x);
    arg[4] = 0x0A;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (arg[3] & ON_FLOOR) set_speed_y(x, 0);
    add_y(x, -(u8)(skull_place[x] << 4));
}

/* Broken it has none. */
void bone_pillar_s3_box_by_picture(u8 x)
{
    enum { FIRST = 0x80, BROKEN = 0x86 };                    /* pictures */

    if (obj.picture[x] < BROKEN) {
        obj.side[x] = 2;
        obj.box_x[x] = rd(0xCD39 + (u8)(obj.picture[x] - FIRST));
    } else {
        obj.side[x] = 0;
        obj.box_x[x] = 0;
    }
}

/* The room's list says how many more there are to be. */
void bone_pillar_s3_set_up(u8 x)
{
    object_set_up(x, NULL);
    if (!(skull_place[x] & MADE)) {
        u8 more = skull_place[x];
        pillar_first[x] = x;
        pillar_last[x] = x + more;
        for (u8 n = 1; n <= more; n++) {
            u8 skull = x + n;
            object_clear(skull);
            object_make(BONE_PILLAR, x, skull);
            skull_place[skull] = MADE | n;
            pillar_first[skull] = x;
            pillar_last[skull] = pillar_last[x];
        }
        skull_place[x] = 0;
    }
    skull_place[x] &= ~MADE;
    obj.left[x] = (skull_place[x] & 1) ^ 1;
    bone_pillar_takes_place(x, 0xCDB4);
    bone_pillar_waits_to_turn(x, 0xCDCA);
    bone_pillar_waits_to_shoot(x, 0xCDE6);
}

/* ---- it shoots ---- */

void bone_pillar_s3_shoots(u8 x)
{
    /* 0 bone_pillar_chooses_shot, 1 bone_pillar_s3_lets_go, 2 bone_pillar_spits, 3 bone_pillar_s3_shoots_again */
    run_nth(0xCE96, obj.step[x], x);
}

/* The glow at the mouth; the shot itself waits in it. */
void bone_pillar_s3_lets_go(u8 x)
{
    enum { KINDS = 0xCF46 };                                 /* two are fireballs, the third the flames */
    u8 shot;

    if (!free_slot_from_30(&shot, NULL)) {
        bone_pillar_s3_has_shot(x);
        return;
    }
    game.other = shot;
    object_make(rd(KINDS + pillar_shot[x]), x, shot);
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

void bone_pillar_s3_shoots_again(u8 x)
{
    if (--pillar_shots_left[x] == 0) {
        bone_pillar_s3_has_shot(x);
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = LETS_GO;
}

void bone_pillar_s3_has_shot(u8 x)
{
    enum { LOOKS_AHEAD = 0x80, LOOKS_BACK = 0x83 };          /* pictures */

    obj.state[x] = PILLAR_WAITS;
    obj.picture[x] = pillar_looks_back[x] ? LOOKS_BACK : LOOKS_AHEAD;
}

/* ---- it breaks: the ones that are left count anew who is under whom ---- */

void bone_pillar_s3_breaks(u8 x)
{
    u8 left = 0, first = 0;

    if (!animation_ended(x, nth(0xCFF6, pillar_turned[x] & 1))) return;
    for (int skull = pillar_first[x]; skull <= pillar_last[x]; skull++) {
        if (obj.kind[skull] != BONE_PILLAR || obj.state[skull] >= PILLAR_DIES) continue;
        if (left == 0) first = skull;
        skull_place[skull] = left;
        pillar_first[skull] = first;
        left++;
    }
    object_clear(x);
}

/* ---- a fireball ---- */

void bone_pillar_s3_fireball_works(u8 x)
{
    /* 0 bone_pillar_s3_fireball_set_up, 1 bone_pillar_fireball_waits, 2 bone_pillar_fireball_flies */
    run_nth(0xD022, obj.state[x], x);
}

void bone_pillar_s3_fireball_set_up(u8 x)
{
    enum { SPEEDS = 0xD075 };                                /* for each kind to the left and to the right */
    u8 glow;

    object_set_up(x, NULL);
    shot_waits[x] = 0x28;
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
    u16 speeds = SPEEDS + (u8)((shot_kind[x] << 3) + (obj.left[x] << 2));
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    if (!free_slot_from_50(&glow)) return;
    object_make(GLOW, x, glow);
    shot_pillar[glow] = shot_pillar[x];
}

/* ---- a row of flames from the mouth ---- */

void bone_pillar_s3_flames_work(u8 x)
{
    bone_pillar_s3_flames_act(x);
    bone_pillar_shot_follows(x);
}

void bone_pillar_s3_flames_act(u8 x)
{
    /* 0 bone_pillar_s3_flames_set_up, 1 bone_pillar_flame_waits, 2 bone_pillar_s3_flames_burn */
    run_nth(0xD108, obj.state[x], x);
}

void bone_pillar_s3_flames_set_up(u8 x)
{
    u8 glow;

    object_set_up(x, NULL);
    shot_waits[x] = 0x40;
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);
    if (free_slot_from_50(&glow)) {
        object_make(GLOW, x, glow);
        shot_kind[glow] = 1;
        shot_pillar[glow] = shot_pillar[x];
    }
    obj.speed_x[x] = rd(0xD143 + obj.left[x]);
    object_moves_x(x);
}

void bone_pillar_s3_flames_burn(u8 x)
{
    animate(x, 0xD174);
    bone_pillar_s3_flames_box(x);
    if (--shot_waits[x] == 0) object_clear(x);
}

void bone_pillar_s3_flames_box(u8 x)
{
    enum { FIRST_PICTURE = 0x92, BOXES = 0xD1B9 };

    u16 box = BOXES + (u8)(obj.picture[x] - FIRST_PICTURE << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}
