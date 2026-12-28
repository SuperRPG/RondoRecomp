/* Death, the boss of stage 5, on the masts of the ghost ship: his first form, in his cloak.
 *
 * When the hero is at the masts' top there is lightning, and he takes shape far away, flies up, and comes swooping
 * past, large. He floats about and sends small sickles; a hit throws him back, bleeding. With less than half of his
 * life left he goes behind the mast, where nothing reaches him, and throws skulls (he laughs when the hero is hurt).
 * Then he casts off his cloak, conjures up a great scythe and comes back with that: death_s5_scythe.c. */
#include "death_s5.h"

#define course obj.v3                                        /* the angle he flies at */
#define pace obj.v4                                          /* and how fast */
#define pace_part obj.v5
#define goes_to obj.v6                                       /* one of eight places */
#define goes_there_for obj.v7                                /* frames */
#define sway_angle obj.v3                                    /* while he hovers behind the mast */
#define is_dissolving obj.v8

static u16 pace_of(u8 x)
{
    return pace[x] << 8 | pace_part[x];
}

void death_s5_works(u8 x)
{
    enum { DEATH_KIND = 0xA5 };                              /* what is made by the room's list has bit 7 */
    enum { TILES = 0xB1A9 };                                 /* by picture: which tiles it needs loaded, 0 for none */
    frames_seen[x]++;
    dies_when_beaten(x);
    death_s5_does_state(x);
    if (obj.kind[x] != DEATH_KIND || is_dissolving[x] != 0 || obj.picture[x] == 0) return;
    u8 needs = rd(TILES + (u8)(obj.picture[x] - 1));
    if (needs != 0) tiles_put(0x81 + needs, 5);
}

void death_s5_does_state(u8 x)
{
    /* 0 death_s5_set_up, 1 death_s5_appears, 2 death_s5_floats, 3 death_s5_recoils, 4 death_s5_at_the_mast,
       5 death_s5_second_form, 6 death_s5_dies */
    run_nth(0xB27F, obj.state[x], x);
}

void death_s5_set_up(u8 x)
{
    object_set_up(x, NULL);
    set_y(x, -0x0040);
    colors_animate(0x82, 5);
    colors_animate(0xAF, 8);
}

/* ---- he comes ---- */

#define seen_for obj.v2                                      /* frames */

void death_s5_appears(u8 x)
{
    /* 0 death_s5_waits_for_hero, 1 death_s5_lightning, 2 death_s5_glows, 3 death_s5_stops_glowing, 4 death_s5_flies_up,
       5 death_s5_comes_near, 6 does_nothing */
    run_nth(0xB2BD, obj.step[x], x);
}

/* The room is the way up the masts until mast_top_reached (ship_masts.c) makes it one across. */
void death_s5_waits_for_hero(u8 x)
{
    enum { WAY_UP = 0x18 };                                  /* layers.background */
    enum { WALL_BELOW = 0x4E };                              /* a slot: a piece of the mast that breaks (breakable.c) */
    if (layers.background == WAY_UP) return;
    object_clear(WALL_BELOW);
    waits_for[x] = 0x40;
    obj.step[x]++;
}

void death_s5_lightning(u8 x)
{
    if (--waits_for[x] != 0) return;
    colors_flash(0, 3);
    play_sound(0xE4);
    obj.layer[x] = WITH_FAR_MASTS;
    waits_for[x] = 0x60;
    game.sprite_order = HE_IS_BEHIND;
    obj.step[x]++;
}

/* `times`: at which frame each of the `shades` comes, that are the colors from `first` on. */
static void colors_by_time(u8 x, u16 times, u8 shades, u8 first)
{
    u8 now = seen_for[x];
    if (now >= 0x80) return;
    seen_for[x]++;
    for (u8 n = 0; n < shades; n++) {
        if (rd(times + n) != now) continue;
        colors_animate(first + n, 5);
        return;
    }
}

/* He takes shape in flashes of light. */
void death_s5_glows(u8 x)
{
    death_s5_glow_grows(x);
    if (!animation_ended(x, 0xB320)) return;
    play_sound(0x46);
    seen_for[x] = 0;
    obj.step[x]++;
}

void death_s5_glow_grows(u8 x)
{
    if (obj.picture[x] != 0) colors_by_time(x, 0xB3A8, 0x16, 0x83);
}

void death_s5_stops_glowing(u8 x)
{
    death_s5_glow_fades(x);
    if (animation_ended(x, 0xB3D2)) obj.step[x]++;
}

void death_s5_glow_fades(u8 x)
{
    colors_by_time(x, 0xB40D, 8, 0x98);
}

/* Until he is more than a screen above; then he is at the left, large and in front of the masts. */
void death_s5_flies_up(u8 x)
{
    enum { SWOOPING = 0x1D };                                /* a picture */
    object_moves_y(x);
    add_speed_y(x, -0x0010);
    if (obj.y_page[x] != 0xFE) return;
    play_sound(0xE7);
    obj.layer[x] = WITH_LEVEL;
    obj.picture[x] = SWOOPING;
    set_x(x, 0);
    set_y(x, -0x0020);
    obj.speed_y[x] = 6;
    obj.speed_x[x] = 4;
    obj.step[x]++;
}

/* Down in a bow and up again. The fight begins with that. */
void death_s5_comes_near(u8 x)
{
    object_moves(x);
    add_speed_y(x, -0x0030);
    if ((s8)obj.speed_y[x] >= 0 || !animation_ended(x, 0xB4AA)) return;
    game.flags |= MUSIC_IS_OVER;
    play_sound(ALL_SOUNDS_OFF);
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    game.flags |= BOSS_BAR_SHOWN;
    game.sprite_order = HE_IS_IN_FRONT;
    obj.side[x] = 2;
    animation_restarts(x);
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- he floats about ---- */

void death_s5_floats(u8 x)
{
    animate(x, 0xB580);
    if (obj.hit_by[x] >= FIRST_WEAPON) {
        obj.state[x]++;
        obj.step[x] = 0;
        return;
    }
    death_s5_sends_sickle(x);
    if (goes_there_for[x] == 0) {
        goes_there_for[x] = chance_of(64) + 0x30;
        goes_to[x] = chance_of(8);
    }
    goes_there_for[x]--;
    speed_by_angle(x, course[x], pace_of(x));
    death_s5_steers(x);
}

/* Toward one of the eight places. */
void death_s5_steers(u8 x)
{
    u8 off;

    object_moves(x);
    u16 place = 0xB58B + (u8)(goes_to[x] << 2);
    SET16(tmp[8], rd16(place));
    SET16(tmp[0xA], rd16(place + 2));
    course[x] = angle_turns(course[x], angle_to_point(x), &off);
    bool aimed = (u8)(off + 4) < 8;
    set_pair(&pace[x], &pace_part[x], speed_by_aim(pace_of(x), aimed, 0xE0, 0x0240));
}

void death_s5_sends_sickle(u8 x)
{
    if (next_sickle[x] != 0) {
        next_sickle[x]--;
        return;
    }
    next_sickle[x] = 0x1E;
    u8 slot = free_among(SICKLES, EFFECTS_END);
    if (slot == EFFECTS_END) return;
    object_clear(slot);
    object_make(SICKLE, x, slot);
}

/* A hit throws him back, away from the hero, and he bleeds. */
void death_s5_recoils(u8 x)
{
    enum { HAD_ENOUGH = 0x28 };                              /* obj.life */
    u8 blood;

    if (obj.step[x] == 0) {
        if (obj.life[x] < HAD_ENOUGH) {
            obj.side[x] = 0;
            obj.state[x]++;
            obj.step[x] = 0;
            return;
        }
        play_sound(0xE9);
        course[x] = angle_to_hero(x) + 0x80;
        pace[x] = 4;
        pace_part[x] = 0;
        animation_restarts(x);
        obj.step[x]++;
        return;
    }
    if (animation_ended(x, 0xB64F)) {
        obj.state[x]--;
        obj.step[x] = 0;
        return;
    }
    if ((frames_seen[x] & 3) == 0 && free_slot_from_30(&blood, NULL)) object_make(BLOOD, x, blood);
    speed_by_angle(x, course[x], pace_of(x));
    object_moves(x);
    add_pair(&pace[x], &pace_part[x], -0x0010);
}

/* ---- behind the mast ---- */

enum { THROWS_SKULLS = 3, LAUGHS = 5, TAKES_SCYTHE };        /* steps */

void death_s5_at_the_mast(u8 x)
{
    /* 0 death_s5_draws_cloak_in, 1 death_s5_leaves, 2 death_s5_goes_behind_mast, 3 death_s5_throws_skulls,
       4 death_s5_drops_cloak, 5 death_s5_laughs, 6 death_s5_takes_scythe, 7 death_s5_flies_away */
    run_nth(0xB670, obj.step[x], x);
}

void death_s5_draws_cloak_in(u8 x)
{
    if (!animation_ended(x, 0xB697)) return;
    set_speed_y(x, 0);
    obj.step[x]++;
}

void death_s5_leaves(u8 x)
{
    object_moves_y(x);
    add_speed_y(x, -0x0018);
    if (obj.y_page[x] != 0xFE) return;
    obj.layer[x] = WITH_FAR_MASTS;
    game.sprite_order = HE_IS_BEHIND;
    set_x(x, 0x0070);
    set_y(x, -0x0040);
    set_speed_x(x, 0x0030);
    set_speed_y(x, 0x0400);
    obj.step[x]++;
}

void death_s5_goes_behind_mast(u8 x)
{
    if (animation_ended(x, 0xB728)) {
        obj.step[x]++;
        return;
    }
    object_moves(x);
    add_speed_y(x, -0x0010);
}

/* Four of them can be there at a time. */
void death_s5_throws_skulls(u8 x)
{
    enum { THROWING = 0x4F };                                /* a picture */
    bool ended;

    if (obj.state[HERO] == HURT) {
        animation_restarts(x);
        obj.step[x] = LAUGHS;
        return;
    }
    SET16(arg[0], 0xB777);
    bool next = animate_step(x, NULL, &ended);
    if (ended) {
        obj.step[x]++;
        return;
    }
    if (!next || obj.picture[x] != THROWING) return;
    u8 skull = free_among(SKULLS, SKULLS_END);
    if (skull == SKULLS_END) return;
    object_clear(skull);
    object_make(SKULL, x, skull);
    play_sound(0x1E);
}

void death_s5_laughs(u8 x)
{
    if (animation_ended(x, 0xB814)) obj.step[x] = THROWS_SKULLS;
}

void death_s5_drops_cloak(u8 x)
{
    enum { OPENS_CLOAK = 0x58, CLOAK_IS_OFF = 0x5C };        /* pictures */
    enum { SPECK_SLOT = 0x30, FIGURE_SLOT = 0x11 };
    bool ended;

    SET16(arg[0], 0xB7E6);
    bool next = animate_step(x, NULL, &ended);
    if (ended) {
        set_speed_y(x, 0);
        sway_angle[x] = 0;
        obj.step[x] = TAKES_SCYTHE;
        return;
    }
    if (!next) return;
    if (obj.picture[x] == OPENS_CLOAK) {
        object_clear(SPECK_SLOT);
        object_make(SPECK, x, SPECK_SLOT);
    } else if (obj.picture[x] == CLOAK_IS_OFF) {
        play_sound(0xE5);
        object_clear(FIGURE_SLOT);
        object_make(UNDER_CLOAK, x, FIGURE_SLOT);
    }
}

/* A skeleton in rags now, he hovers there until the great scythe has come to his hands. */
void death_s5_takes_scythe(u8 x)
{
    SET16(tmp[0], 0x0030);
    cosine_times(sway_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    sway_angle[x] += 2;
    if (!animation_ended(x, 0xB868)) return;
    set_speed_y(x, -0x0400);
    obj.step[x]++;
}

/* He comes down again in front of the masts; where across depends on how far to the right the camera is. */
void death_s5_flies_away(u8 x)
{
    enum { SECOND_FORM = 5 };                                /* a state */
    enum { COMING_DOWN = 0x98 };                             /* a picture */
    object_moves_y(x);
    if (obj.y_page[x] != 0xFE) return;
    obj.layer[x] = WITH_LEVEL;
    game.sprite_order = HE_IS_IN_FRONT;
    set_x(x, rd(0xB90B + (layers.x_page[0] >> 2 & 1)));
    set_y(x, -0x0040);
    obj.picture[x] = COMING_DOWN;
    obj.state[x] = SECOND_FORM;
    set_speed_y(x, 0);
    obj.step[x] = 0;
}
