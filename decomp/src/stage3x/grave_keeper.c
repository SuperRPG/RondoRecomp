/* The fighter in green rags with a wide straw hat, in the caves of stage 3' (most likely the one the series calls
 * Grave Keeper). It sits on the ground until the hero is near, gets up, and then keeps its distance like a boxer. Three
 * times in four it attacks with a dash that ends in a punch or a kick, the fourth time it leaps at the hero feet
 * first. When the hero jumps over it, it leaps past under them.
 *
 * Beaten, it collapses headless; its rags burn, and its hat sails down like a leaf. */
#include "objects.h"

enum { FIST = 0x47, SMALL_FLAMES = 0x9C };                   /* kinds */
enum { COMES_CLOSER = 3, BACKS_OFF, ATTACKS, DIES };         /* states */
enum { CHOOSES = 0, PUNCHES = 3, KICKS, LEAPS_PAST = 8 };    /* steps of an attack */
enum { PUNCH = 0x86, LEAP = 0x89, KICK, FLYING_KICK };       /* pictures; LEAP is the dash's too */
enum { FEET = 0x0C };                                        /* its places for probe_level (objects/probing.c) */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { DASH_SPEEDS = 0xCDF7 };                               /* a table: to the left, to the right */

#define dash_time obj.timer
#define goes_right obj.v1                                    /* it may walk backward */
#define attacks_done obj.v2
#define frames_counted obj.v3                                /* nobody asks */
#define attacks_in obj.v4                                    /* frames */
#define slide_speed obj.v5
#define slide_speed_part obj.v6
#define hat_angle obj.v7                                     /* where the hat sails to */
enum { DOWN = 0x40, UP_RIGHT = 0xE0, UP_LEFT = 0xA0 };       /* angles */

static void starts(u8 x, u8 state, u8 step)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
    obj.step[x] = step;
}

void grave_keeper_works(u8 x)
{
    frames_counted[x]++;
    face_hero_in_states(x, 0xCC5C);
    grave_keeper_dies_when_beaten(x);
    /* 0 grave_keeper_set_up, 1 grave_keeper_sits, 2 grave_keeper_gets_up, 3 grave_keeper_comes_closer,
       4 grave_keeper_backs_off, 5 grave_keeper_attacks, 6 grave_keeper_dies */
    run_nth(0xCC3D, obj.state[x], x);
}

void grave_keeper_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= DIES) return;
    play_sound(0x13);
    starts(x, DIES, 0);
}

void grave_keeper_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(x + 1);
    object_make(FIST, x, x + 1);
    attacks_in[x] = 0x20;
}

/* ---- it waits, and keeps its distance ---- */

void grave_keeper_sits(u8 x)
{
    fall_and_probe(FEET, x, NULL);
    if (distance_x(x, NULL) < 0x60) obj.state[x]++;
}

void grave_keeper_gets_up(u8 x)
{
    if (!animation_ended(x, 0xCCC0)) return;
    obj.side[x] = 2;
    obj.state[x]++;
}

void grave_keeper_comes_closer(u8 x)
{
    grave_keeper_walks(x);
    goes_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x54) {
        obj.state[x] = BACKS_OFF;
        return;
    }
    grave_keeper_picks_moment(x);
}

void grave_keeper_backs_off(u8 x)
{
    grave_keeper_walks(x);
    goes_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x6C) {
        obj.state[x] = COMES_CLOSER;
        return;
    }
    grave_keeper_picks_moment(x);
}

/* A step with each new picture. */
void grave_keeper_walks(u8 x)
{
    if (animate(x, 0xCD06)) obj.speed_x[x] = rd(0xCD04 + goes_right[x]);
    fall_and_probe(FEET, x, NULL);
    set_speed_x(x, 0);
}

/* When its time has come; or at once, when the hero jumps towards it. */
void grave_keeper_picks_moment(u8 x)
{
    enum { HERO_JUMPS = 3 };                                 /* obj.state[HERO] */

    bool hero_goes_left = obj.speed_x[HERO] >> 7;
    if (obj.state[HERO] == HERO_JUMPS && hero_goes_left == obj.left[x]) {
        starts(x, ATTACKS, LEAPS_PAST);
        return;
    }
    if (--attacks_in[x] == 0) starts(x, ATTACKS, CHOOSES);
}

/* ---- it attacks ---- */

void grave_keeper_attacks(u8 x)
{
    /* 0 grave_keeper_chooses_attack,
       1 grave_keeper_starts_dash, 2 grave_keeper_dashes, 3 grave_keeper_punches, 4 grave_keeper_kicks,
       5 grave_keeper_leaps_at_hero, 6 grave_keeper_flies, 7 grave_keeper_lands,
       8 grave_keeper_leaps_past_hero, 9 grave_keeper_comes_down, 10 grave_keeper_lands */
    run_nth(0xCD74, obj.step[x], x);
}

/* A row of four, always the same. */
void grave_keeper_chooses_attack(u8 x)
{
    u8 which = attacks_done[x] & 3;
    obj.step[x] = rd(0xCDA0 + which);
    attacks_in[x] = rd(0xCDA4 + which);
    attacks_done[x]++;
}

void grave_keeper_starts_dash(u8 x)
{
    dash_time[x] = 0x28;
    obj.picture[x] = LEAP;
    obj.step[x]++;
}

/* Until it is near enough to strike, or its time is over. Whether it punches or kicks depends on how high it stands. */
void grave_keeper_dashes(u8 x)
{
    obj.picture[x] = LEAP;
    grave_keeper_dash_step(x);
    set_speed_x(x, 0);
    if (--dash_time[x] == 0) {
        obj.state[x] = COMES_CLOSER;
        obj.step[x] = 0;
        return;
    }
    if (distance_x(x, NULL) >= 0x30) return;
    set_pair(&slide_speed[x], &slide_speed_part[x], nth(DASH_SPEEDS, obj.left[x]));
    obj.step[x] = obj.y[x] & 2 ? KICKS : PUNCHES;
}

void grave_keeper_dash_step(u8 x)
{
    set_speed_x(x, nth(DASH_SPEEDS, obj.left[x]));
    fall_and_probe(FEET, x, NULL);
}

static void strikes(u8 x, u16 pictures)
{
    grave_keeper_slides_on(x);
    if (!animation_ended(x, pictures)) return;
    obj.state[x] = BACKS_OFF;
    obj.step[x] = 0;
}

void grave_keeper_punches(u8 x)
{
    strikes(x, 0xCE2B);
}

void grave_keeper_kicks(u8 x)
{
    strikes(x, 0xCE83);
}

/* With what is left of the dash, slower and slower. */
void grave_keeper_slides_on(u8 x)
{
    obj.speed_x[x] = slide_speed[x];
    obj.speed_x_part[x] = slide_speed_part[x];
    fall_and_probe(FEET, x, NULL);
    if ((slide_speed[x] | slide_speed_part[x]) == 0) return;
    add_pair(&slide_speed[x], &slide_speed_part[x], nth(0xCE66, obj.left[x]));
}

/* The farther the hero, the lower and wider the leap. */
void grave_keeper_leaps_at_hero(u8 x)
{
    u16 speeds = 0xCEC4 + (u8)(distance_x(x, NULL) >> 5 << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    obj.picture[x] = LEAP;
    obj.step[x]++;
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* It kicks on the way down. */
void grave_keeper_flies(u8 x)
{
    obj.picture[x] = rd(0xCEFD + (obj.speed_y[x] >> 7));
    if (fall_and_probe_middle(FEET, x)) obj.step[x]++;
}

void grave_keeper_lands(u8 x)
{
    if (animation_ended(x, 0xCF1B)) starts(x, COMES_CLOSER, 0);
}

void grave_keeper_leaps_past_hero(u8 x)
{
    set_speed_x(x, nth(0xCF50, distance_x(x, NULL) >> 5));
    obj.speed_y[x] = -5;
    obj.picture[x] = LEAP;
    obj.step[x]++;
    if (obj.left[x] != 0) turn_speed_x(x);
}

void grave_keeper_comes_down(u8 x)
{
    if (fall_and_probe_middle(FEET, x)) obj.step[x]++;
}

/* ---- it dies ---- */

void grave_keeper_dies(u8 x)
{
    /* 0 grave_keeper_is_beaten, 1 grave_keeper_collapses, 2 grave_keeper_hat_sails_right,
       3 grave_keeper_hat_sails_left */
    run_nth(0xCF7D, obj.step[x], x);
}

void grave_keeper_is_beaten(u8 x)
{
    obj.side[x] = 0;
    hat_angle[x] = DOWN;
    obj.step[x]++;
}

/* The animation ends with the hat alone; what was the fist burns. */
void grave_keeper_collapses(u8 x)
{
    enum { EVERY_OTHER_SCREEN = 0x10 };                      /* obj.palette */

    fall_and_probe(FEET, x, NULL);
    if (!animation_ended(x, 0xCFBC)) return;
    obj.kind[x + 1] = SMALL_FLAMES;
    obj.state[x + 1] = 0;
    obj.palette[x] |= EVERY_OTHER_SCREEN;
    obj.timer[x] = 0x70;
    obj.step[x]++;
}

/* A step of the hat along a curve, which goes down first and then up a little on one side. True at its end. */
static bool hat_sails(u8 x, s8 turns, u8 until)
{
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return false;
    }
    SET16(tmp[0], 0x0120);
    set_speed_by_angle(hat_angle[x], x);
    object_moves(x);
    hat_angle[x] += turns;
    if (hat_angle[x] != until) return false;
    hat_angle[x] = DOWN;
    return true;
}

void grave_keeper_hat_sails_right(u8 x)
{
    if (hat_sails(x, -2, UP_RIGHT)) obj.step[x]++;
}

void grave_keeper_hat_sails_left(u8 x)
{
    if (hat_sails(x, 2, UP_LEFT)) obj.step[x]--;
}

/* ---- its fist, or its foot: only a box to be hit by, in the slot after it ---- */

void grave_keeper_fist_works(u8 x)
{
    u8 keeper = x - 1;
    u16 box = 0xD077;                                        /* across, down, width, height */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place_from(x, keeper);
    obj.left[x] = obj.left[keeper];
    switch (obj.picture[keeper]) {
    case PUNCH: break;
    case KICK: box += 4; break;
    case FLYING_KICK: box += 8; break;
    default:
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}
