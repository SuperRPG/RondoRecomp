/* Stage 4's bone dragon, fixed to a wall by its tail. enemies/bone_dragon.c says how it moves and has most of it; here
 * is what goes with this stage's tables: the skull's states, its bones, and the fire it spits, which can be seen
 * climbing through the neck, from bone to bone, before it leaves the mouth. When it is beaten its bones turn into
 * hearts or money: its parameter is their kind. For the last of the four, three buttons in the floor choose it
 * (switches_s4.c). */
#include "objects.h"

enum { DRAGON = 0x22, DRAGON_BONE, DRAGON_FIRE = 0xA4, SMALL_FLAMES = 0x9C };          /* kinds */
enum { BONES = 9 };
enum { SWINGS = 1, FALLS = 4 };                              /* the skull's states */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { SKULL = 6 };                                          /* a picture */
/* The skull's angles in the last 128 frames, the newest first: the bones follow them. They are kept in the middle of
 * the stage's code. */
enum { ANGLES = 0xB3A3, ANGLES_KEPT = 0x80, STRAIGHT = 0x70 };
/* tables */
enum { SWING_KINDS = 0xB468, ACTS = 0xB4D6, LENGTHS = 0xB57B };

/* skull and bones, as in enemies/bone_dragon.c */
#define bone_angle obj.timer
#define bone_length obj.v2
#define bone_length_part obj.v3
#define lunge_angle obj.v4
#define lunge_wait obj.v5
#define bone_place obj.v7                                    /* 0: next to the skull */
#define swing_angle_part obj.v1
#define swing_time obj.v7
#define swing_time_part obj.v8
#define swing_kind obj.v9
#define acts_in obj.hit                                      /* frames until its next act; beaten: frames left */

/* ---- the skull ---- */

void bone_dragon_s4_works(u8 x)
{
    bone_dragon_s4_dies_when_beaten(x);
    bone_dragon_flinches(x);
    bone_dragon_s4_acts(x);
    for (u8 n = ANGLES_KEPT - 1; n != 0; n--) wr(ANGLES + n, rd(ANGLES - 1 + n));
    wr(ANGLES, bone_angle[x] + STRAIGHT);
}

void bone_dragon_s4_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= FALLS) return;
    obj.state[x] = FALLS;
    obj.step[x] = 0;
}

void bone_dragon_s4_acts(u8 x)
{
    /* 0 bone_dragon_s4_set_up, 1 bone_dragon_s4_swings, 2 bone_dragon_s4_lights_fire, 3 bone_dragon_s4_lunges,
       4 bone_dragon_s4_falls */
    run_nth(0xB368, obj.state[x], x);
}

void bone_dragon_s4_set_up(u8 x)
{
    object_set_up(x, NULL);
    acts_in[x] = 0x80;
    for (u8 n = 0; n < ANGLES_KEPT; n++) wr(ANGLES + n, STRAIGHT);
    for (u8 n = 0; n < BONES; n++) {
        u8 bone = x + 1 + n;
        object_clear(bone);
        object_make(DRAGON_BONE, x, bone);
        bone_place[bone] = n;
    }
}

/* At the end of each swing one of four others is next. */
void bone_dragon_s4_swings(u8 x)
{
    bone_dragon_chooses_act(x, ACTS);
    bone_dragon_s4_takes_place(x);
    bone_dragon_stretches_to(x, LENGTHS);
    bone_dragon_swings(x, SWING_KINDS);
    add_pair(&bone_angle[x], &swing_angle_part[x], PTR(arg[4]));
    int time = (swing_time[x] << 8 | swing_time_part[x]) + PTR(arg[6]);
    set_pair(&swing_time[x], &swing_time_part[x], time);
    if (time < 0x10000) return;
    random_next(NULL);
    swing_kind[x] = game.random & 3;
    set_pair(&bone_angle[x], &swing_angle_part[x], 0);
    set_pair(&swing_time[x], &swing_time_part[x], 0);
}

/* The whole dragon, from the wall on: each from the one after it. The skull is 8 pixels further from the wall than its
 * angle and its length put it. */
void bone_dragon_s4_takes_place(u8 x)
{
    game.self = x;
    for (u8 bone = x + BONES - 1; bone != x; bone--) {
        copy_place_from(bone, bone + 1);
        object_moves(bone);
    }
    copy_place_from(x, x + 1);
    obj.speed_x[x] = -8;
    object_moves_x(x);
    tmp[0] = bone_length_part[x];
    tmp[1] = bone_length[x];
    set_speed_by_angle(bone_angle[x] + STRAIGHT, x);
    object_moves(x);
}

void bone_dragon_s4_lights_fire(u8 x)
{
    u8 fire;

    if (free_slot_from_30(&fire, NULL)) {
        object_make(DRAGON_FIRE, x, fire);
        obj.timer[fire] = x;
    }
    obj.state[x] = SWINGS;
}

/* ---- it shoots out at the hero ---- */

void bone_dragon_s4_lunges(u8 x)
{
    bone_dragon_s4_takes_place(x);
    bone_dragon_stretches_to(x, LENGTHS);
    /* 0 bone_dragon_takes_aim, 1 bone_dragon_draws_back, 2 bone_dragon_s4_springs, 3 bone_dragon_s4_shoots_out,
       4 bone_dragon_swings_back */
    run_nth(0xB5B2, obj.step[x], x);
}

void bone_dragon_s4_springs(u8 x)
{
    if (--lunge_wait[x] != 0) return;
    bone_dragon_picks_angle(x);
    play_sound(0xC3);
    lunge_wait[x] = 0x30;
    obj.step[x]++;
}

void bone_dragon_s4_shoots_out(u8 x)
{
    tmp[0] = 8;
    tmp[1] = bone_angle[x];
    tmp[2] = lunge_angle[x] - STRAIGHT;
    bone_angle[x] = turn_angle_towards();
    if (--lunge_wait[x] == 0) obj.step[x]++;
}

/* ---- it is beaten: the skull flies up, falls and burns ---- */

void bone_dragon_s4_falls(u8 x)
{
    if (obj.step[x] == 0) {
        bone_dragon_body_dies(x);
        obj.picture[x] = SKULL;
        acts_in[x] = 0x60;
        obj.side[x] = 0;
        set_speed_x(x, 0);
        set_speed_y(x, -0x0400);
        obj.step[x]++;
        return;
    }
    if (--acts_in[x] == 0) {
        object_clear(x);
        return;
    }
    bone_dragon_burns(x, 0xB70D);
    gravity(x);
    object_moves(x);
}

/* ---- the bones ---- */

void bone_dragon_s4_bone_works(u8 x)
{
    /* 0 bone_dragon_s4_bone_set_up, 1 bone_dragon_body_follows, 2 bone_dragon_body_lunge,
       3 bone_dragon_body_falls_apart */
    run_nth(0xB727, obj.state[x], x);
}

void bone_dragon_s4_bone_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.side[x] = 0x82;
}

/* ---- its fire ---- */

#define fire_dragon obj.timer                                /* the skull's slot */
#define fire_bone obj.v1                                     /* the bone it is at; 0: the skull */
#define fire_waits obj.v2

static bool two_screens_away(u8 page)
{
    return page == 2 || page == 0xFE;
}

void bone_dragon_s4_fire_works(u8 x)
{
    if (bone_dragon_s4_fire_goes_out(x)) return;
    /* 0 bone_dragon_fire_set_up, 1 bone_dragon_s4_fire_climbs, 2 bone_dragon_s4_fire_leaves,
       3 bone_dragon_s4_fire_flies */
    run_nth(0xB8E0, obj.state[x], x);
}

/* With the dragon, wherever it is. */
bool bone_dragon_s4_fire_goes_out(u8 x)
{
    u8 dragon = fire_dragon[x];
    if (obj.kind[dragon] == DRAGON && obj.state[dragon] != FALLS) return false;
    obj.kind[x] = SMALL_FLAMES;
    obj.state[x] = 0;
    return true;
}

void bone_dragon_s4_fire_climbs(u8 x)
{
    copy_place_from(x, fire_dragon[x] + fire_bone[x]);
    if (--fire_waits[x] != 0) return;
    fire_waits[x] = 8;
    if (--fire_bone[x] == 0) obj.state[x]++;
}

/* The skull opens its mouth. No fire comes out when the hero is behind it. */
void bone_dragon_s4_fire_leaves(u8 x)
{
    enum { DOWN = 0x40, UP = 0xC0 };

    animate(x, 0xB987);
    u8 dragon = fire_dragon[x];
    if (obj.state[dragon] == FALLS) {
        object_clear(x);
        return;
    }
    copy_place(dragon, x);
    game.self = x;
    if (!animation_ended(dragon, 0xB98E)) return;
    u8 angle = angle_to_hero(x);
    if (angle < DOWN || angle >= UP) {
        object_clear(x);
        return;
    }
    SET16(tmp[0], 0x03C0);
    set_speed_by_angle(angle, x);
    obj.side[x] = 2;
    obj.state[x]++;
}

void bone_dragon_s4_fire_flies(u8 x)
{
    if (two_screens_away(SEEN_PAGE(x)) || two_screens_away(obj.y_page[x])) {
        object_clear(x);
        return;
    }
    animate(x, 0xB987);
    object_moves(x);
}
