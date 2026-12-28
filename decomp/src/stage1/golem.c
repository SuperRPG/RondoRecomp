/* The golem of rocks in the burning town's main street; it stands in the way twice. It walks to and fro on its place,
 * and now and then strikes far out with a fist, when the hero is near, or spits three balls of fire at the ground.
 * Beaten, it sinks into the street among explosions. Its legs are an object of their own, two slots on. Also the bats
 * that come from both sides where no golem stands. */
#include "objects.h"

enum { GOLEM = 0x24, GOLEM_LEGS = 0x25, GOLEM_FIRE = 0x43, BAT = 0x46, EXPLOSION = 0x9E };    /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */

/* ---- the golem ---- */

enum { WALKS = 1, ATTACKS, DIES };                           /* its states */
enum { GROWLS = 3 };                                         /* a step of ATTACKS */

#define golem_turns obj.v2                                   /* counts what it has chosen */
#define golem_steps obj.v3
#define golem_way obj.v4                                     /* 0 left, 1 right */
#define golem_frames obj.v6                                  /* counts them all */

static void animation_starts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

void golem_works(u8 x)
{
    golem_frames[x]++;
    golem_box_by_picture(x);
    golem_dies_when_beaten(x);
    /* 0 golem_set_up, 1 golem_walks, 2 golem_attacks, 3 golem_dies */
    run_nth(0xB88C, obj.state[x], x);
}

static void set_box(u8 x, int to_x, int to_y, u8 w, u8 h)
{
    obj.box_x[x] = to_x;
    obj.box_y[x] = to_y;
    obj.box_w[x] = w;
    obj.box_h[x] = h;
}

void golem_box_by_picture(u8 x)
{
    enum { NOT_DRAWN = 0, FIST_COMES = 5, FIST_IS_OUT };

    switch (obj.picture[x]) {
    case NOT_DRAWN:
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    case FIST_COMES:
        set_box(x, -44, -8, 0x3C, 0x10);
        return;
    case FIST_IS_OUT:
        set_box(x, -56, -8, 0x48, 0x10);
        return;
    }
    set_box(x, -12, -16, 0x1C, 0x28);
}

void golem_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

void golem_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(x + 2);
    object_make(GOLEM_LEGS, x, x + 2);
}

/* 32 steps of a pixel to each side. */
void golem_walks(u8 x)
{
    if ((golem_frames[x] & 0x3F) == 0) {
        obj.state[x] = ATTACKS;
        obj.step[x] = 0;
        return;
    }
    if (!animate(x, 0xB950)) return;
    obj.speed_x[x] = rd(0xB961 + golem_way[x]);
    obj.speed_x_part[x] = 0;
    object_moves_x(x);
    if (++golem_steps[x] < 0x20) return;
    golem_way[x] ^= 1;
    golem_steps[x] = 0;
}

/* ---- it attacks ---- */

void golem_attacks(u8 x)
{
    /* 0 golem_chooses, 1 golem_chooses_attack, 2 golem_spits, 3 golem_growls, 4 golem_punches */
    run_nth(0xB975, obj.step[x], x);
}

/* It attacks five times of eight, in a fixed order. */
void golem_chooses(u8 x)
{
    obj.step[x] = rd(0xB99D + (golem_turns[x] & 7));
    golem_turns[x]++;
    if (obj.step[x] == 0) golem_walks_on(x);
    else animation_starts(x);
}

void golem_walks_on(u8 x)
{
    obj.state[x] = WALKS;
}

/* A punch only when the hero is near, and then every other time. */
void golem_chooses_attack(u8 x)
{
    random_next(NULL);
    if ((game.random & 1) && distance_x(x, NULL) < 0x70) obj.step[x] = GROWLS;
    else obj.step[x]++;                                      /* it spits */
}

static void attack_is_over(u8 x)
{
    obj.v1[x] = 0;
    obj.state[x] = WALKS;
    obj.step[x] = 0;
}

void golem_spits(u8 x)
{
    enum { MOUTH_IS_OPEN = 0x0F };                           /* obj.anim_at */
    enum { FIRST = 0x51, END = 0x57, FIRES = 3 };            /* slots */

    if (animation_ended(x, 0xBA06)) {
        attack_is_over(x);
        return;
    }
    if (obj.anim_at[x] != MOUTH_IS_OPEN) return;
    play_sound(0x25);
    u8 n = 0;
    for (u8 fire = FIRST; fire < END && n < FIRES; fire++) {
        if (obj.kind[fire] != 0) continue;
        object_clear(fire);
        object_make(GOLEM_FIRE, x, fire);
        obj.param[fire] = n++;
    }
}

void golem_growls(u8 x)
{
    play_sound_if_seen(0x1F, x);
    obj.step[x]++;
}

void golem_punches(u8 x)
{
    enum { FIST_COMES_OUT = 9 };                             /* obj.anim_at */
    bool ended;

    SET16(arg[0], 0xBA59);
    bool next_picture = animate_step(x, NULL, &ended);
    if (ended) attack_is_over(x);
    else if (next_picture && obj.anim_at[x] == FIST_COMES_OUT) play_sound(0x1A);
}

/* ---- it dies ---- */

void golem_dies(u8 x)
{
    /* 0 golem_is_beaten, 1 golem_sinks */
    run_nth(0xBA8C, obj.step[x], x);
}

void golem_is_beaten(u8 x)
{
    obj.side[x] = 0;
    animation_starts(x);
    obj.timer[x] = 0x40;
    obj.state[x + 2]++;                                      /* the legs too */
    obj.step[x]++;
}

void golem_sinks(u8 x)
{
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    obj.palette[x] |= 0x10;                                  /* half there */
    object_moves_y(x);
    add_speed_y(x, 2);
    object_moves_y(x);
    golem_explodes(x);
}

/* At eight moments of 64 frames, each time somewhere else. */
void golem_explodes(u8 x)
{
    enum { MOMENTS = 0xBB11, PLACES = 0xBB19 };
    u8 explosion;

    u8 n = 0;
    while ((game.frame & 0x3F) != rd(MOMENTS + n)) {
        if (++n >= 8) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&explosion, NULL)) return;
    play_sound_if_seen(0x15, x);
    object_make(EXPLOSION, x, explosion);
    u8 place = game.other << 1;
    obj.speed_x[explosion] = rd(PLACES + place);
    obj.speed_y[explosion] = rd(PLACES + 1 + place);
    object_moves(explosion);
}

/* ---- its legs ---- */

void golem_legs_work(u8 x)
{
    /* 0 golem_legs_set_up, 1 golem_legs_follow, 2 golem_legs_die */
    run_nth(0xBB3B, obj.state[x], x);
}

void golem_legs_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.timer[x] = 0x40;
    obj.box_x[x] = -4;
    obj.box_y[x] = 0x20;
}

void golem_legs_follow(u8 x)
{
    copy_place_from(x, x - 2);
    animate(x, 0xBB67);
}

void golem_legs_die(u8 x)
{
    obj.side[x] = 0;
    golem_shakes_ground(x);
    obj.palette[x] |= 0x10;
    if (--obj.timer[x] == 0) object_clear(x);
}

/* The nearer the hero, the harder: a row of eight heights for each 64 pixels. But the counter is one that the golem has
 * and its legs don't, so it is always the first height of a row: nothing shakes, the street only lies up to five pixels
 * lower. */
void golem_shakes_ground(u8 x)
{
    u8 moment = (golem_frames[x] & 7) << 1;
    u8 row = distance_x(x, NULL) >> 2 & 0xF0;
    set_pair(&layers.shake_y_high, &layers.shake_y, rd16(0xBBB1 + row + moment));
}

/* ---- the fire it spits ---- */

void golem_fire_works(u8 x)
{
    /* 0 golem_fire_set_up, 1 golem_fire_flies, 2 golem_fire_goes_out */
    run_nth(0xBC03, obj.state[x], x);
}

/* From its mouth, each of the three at an angle of its own. */
void golem_fire_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = -12;
    obj.speed_y[x] = -38;
    object_moves(x);
    SET16(tmp[0], 0x0200);
    set_speed_by_angle(rd(0xBC2B + obj.param[x]), x);
}

void golem_fire_flies(u8 x)
{
    animate(x, 0xBC6C);
    object_moves(x);
    arg[4] = 8;
    probe_level(0x2B, x);
    if ((arg[3] & 3) == 0) return;                           /* neither floor nor wall */
    obj.side[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, -0x0100);                                 /* (it stays where it is, though) */
    obj.sheet[x] = 3;
    obj.picture[x] = 0;
    animation_starts(x);
    obj.state[x]++;
}

void golem_fire_goes_out(u8 x)
{
    if (animation_ended(x, 0xBC86)) object_clear(x);
}

/* ---- the bats of the street ---- */

/* (in slot $10, but in a wide picture there can be two) */
static bool golem_is_there(void)
{
    for (int x = OBJECTS_START; x < SLOTS; x++) if (obj.kind[x] == GOLEM) return true;
    return false;
}

/* One every 192 frames, but none while a golem is there. */
void town_bats_come(u8 x)
{
    u8 bat;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (golem_is_there()) return;
    if ((obj.timer[x] | obj.v1[x]) != 0) {
        add_pair(&obj.timer[x], &obj.v1[x], -1);
        return;
    }
    if (!free_slot_from_30(&bat, NULL)) return;
    object_make(BAT, x, bat);
    set_pair(&obj.timer[x], &obj.v1[x], 0xC0);
}

void town_bat_works(u8 x)
{
    town_bat_flaps(x);
    /* 0 town_bat_set_up, 1 bat_flutters */
    run_nth(0xBCEE, obj.state[x], x);
}

void town_bat_flaps(u8 x)
{
    animate(x, 0xBCFE);
}

/* In from one side, at the height of the hero's head: from the right if they are at the left of the screen, or in the
 * middle and on their way to the right, and the room goes on there. */
void town_bat_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 heros = obj.x[HERO];
    if (heros < 0x40 || (heros < 0xC0 && room_goes_on_right() && obj.left[HERO] == 0)) {
        set_x(x, 0x0120);
        from_the_edge(x);
        set_speed_x(x, -0x0140);
    } else {
        obj.left[x] = 1;
        set_x(x, -0x0020);
        from_the_edge(x);
        set_speed_x(x, 0x0140);
    }
    set_y(x, AT_Y(HERO) - 16);
}
