/* The axe armors of stage 4. They fight as those of stage 2 do (stage2/axe_armor_s2.c): one keeps some distance from
 * the hero, coming and backing off, and when its time has come throws its axe high, low or in an arc, or goes at them
 * and chops. A straight throw comes back past it. Beaten, it bounces along the floor, burning, and is gone. What the
 * armors of three stages share, and the shield, is in enemies/axe_armor.c. */
#include "objects.h"

enum { ARMOR_AXE = 0x37, ARMOR_SHIELD, SMALL_FLAMES = 0x9C };                /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, ATTACKS, FALLS };        /* its states */
enum { HANDS_FROM = 0x1E, AXE_HELD_OUT = 0x2F, LIES = 0x38 };                /* pictures of it */
enum { FEET = 6 };                                           /* where it feels the floor: objects/probing.c */
enum { WAITS = 0xC52E };                                     /* the times between its attacks */

#define armor_goes_right obj.v2                              /* it may walk backwards */
#define armor_ticks obj.v3                                   /* (nobody reads them) */
#define armor_bounces obj.v4                                 /* when it falls */

/* ---- the armor ---- */

/* The shield is where the hand is in this picture. */
static void hold_shield(u8 x)
{
    enum { SHIELD_DROPS = 2, HANDS = 0xC8E4 };

    u8 shield = x - 1;
    if (obj.kind[shield] != ARMOR_SHIELD || obj.state[shield] >= SHIELD_DROPS) return;
    copy_place(x, shield);
    game.self = x;
    u16 hand = HANDS + (u8)((obj.picture[x] - HANDS_FROM) << 1);
    obj.speed_x[shield] = rd(hand);
    obj.speed_y[shield] = rd(hand + 1);
    obj.left[shield] = obj.left[x];
    if (obj.left[x] != 0) obj.speed_x[shield] = -obj.speed_x[shield];
    object_moves(shield);
}

void axe_armor_s4_works(u8 x)
{
    armor_ticks[x]++;
    face_hero_in_states(x, 0xC40C);
    axe_armor_dies_when_beaten(x);
    axe_armor_s4_reach(x);
    axe_armor_s4_acts(x);
    hold_shield(x);
}

void axe_armor_s4_reach(u8 x)
{
    obj.box_w[x] = obj.picture[x] == AXE_HELD_OUT ? 0x13 : 8;
}

void axe_armor_s4_acts(u8 x)
{
    /* 0 axe_armor_s4_set_up, 1 falls_then_next_state_6, 2 axe_armor_s4_comes_closer, 3 axe_armor_s4_backs_off,
       4 axe_armor_s4_attacks, 5 axe_armor_s4_falls */
    run_nth(0xC46E, obj.state[x], x);
}

void axe_armor_s4_set_up(u8 x)
{
    enum { THE_THIRD_SORT = 2 };                             /* obj.param; it has colors of its own */

    object_set_up(x, NULL);
    obj.left[x] = way_to_hero(x) & 1;
    obj.timer[x] = 0x40;
    object_clear(x - 1);
    object_make(ARMOR_SHIELD, x, x - 1);
    if (obj.param[x] == THE_THIRD_SORT) obj.palette[x] = 0x87;
}

/* ---- to and fro ---- */

void axe_armor_s4_comes_closer(u8 x)
{
    axe_armor_s4_walks(x);
    armor_goes_right[x] = obj.left[x];
    if (axe_armor_attacks_in_time(x, WAITS)) return;
    if (distance_x(x, NULL) < 0x4E) obj.state[x] = BACKS_OFF;
}

void axe_armor_s4_walks(u8 x)
{
    animate(x, 0xC4F0);
    set_speed_x(x, nth(0xC4EC, armor_goes_right[x]));
    arg[4] = FEET;
    walks_until_wall(x);
}

void axe_armor_s4_backs_off(u8 x)
{
    axe_armor_s4_walks(x);
    armor_goes_right[x] = obj.left[x] ^ 1;
    if (axe_armor_attacks_in_time(x, WAITS)) return;
    if (distance_x(x, NULL) >= 0x64) obj.state[x] = COMES_CLOSER;
}

/* ---- its attacks ---- */

void axe_armor_s4_attacks(u8 x)
{
    /* 0 axe_armor_chooses_attack, 1 axe_armor_s4_throws_high, 2 axe_armor_s4_throws_low, 3 axe_armor_s4_throws_up,
       4 axe_armor_s4_chops */
    run_nth(0xC575, obj.step[x], x);
}

static void throw_axe(u8 x, u16 pictures)
{
    bool ended;

    SET16(arg[0], pictures);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) axe_armor_backs_off(x);
    else if (changes) axe_armor_s4_lets_go(x);
}

void axe_armor_s4_throws_high(u8 x)
{
    throw_axe(x, 0xC60F);
}

void axe_armor_s4_throws_low(u8 x)
{
    throw_axe(x, 0xC653);
}

void axe_armor_s4_throws_up(u8 x)
{
    throw_axe(x, 0xC671);
}

void axe_armor_s4_lets_go(u8 x)
{
    enum { ARM_IS_FORWARD = 5 };                             /* in each of the three animations */
    u8 axe;

    if (obj.anim_at[x] != ARM_IS_FORWARD) return;
    play_sound(6);
    if (!free_slot_from_30(&axe, NULL)) return;
    object_make(ARMOR_AXE, x, axe);
    obj.left[axe] = obj.left[x];
    obj.v1[axe] = obj.step[x] - 1;                           /* which way it flies */
}

/* Fast at the hero, once the axe is up. */
void axe_armor_s4_chops(u8 x)
{
    if (animation_ended(x, 0xC6B0)) {
        axe_armor_backs_off(x);
        return;
    }
    set_speed_x(x, nth(0xC6C9, obj.left[x]));
    if (obj.anim_at[x] < 2) return;
    arg[4] = FEET;
    walks_until_wall(x);
}

/* ---- its end ---- */

void axe_armor_s4_falls(u8 x)
{
    enum { LAST_BOUNCE = 6 };

    animate(x, 0xC71B);
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    axe_armor_s4_burns(x);
    if (!fall_and_probe(FEET, x, NULL) || obj.picture[x] != LIES) return;
    set_speed_y(x, nth(0xC70D, armor_bounces[x]));
    if (armor_bounces[x] != LAST_BOUNCE) armor_bounces[x]++;
}

/* A flame at each of eight moments. */
void axe_armor_s4_burns(u8 x)
{
    enum { FLAMES = 8, WHEN = 0xC75E, WHERE = 0xC766 };
    u8 flame, n = 0;

    while (obj.timer[x] != rd(WHEN + n)) {
        if (++n >= FLAMES) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&flame, NULL)) return;
    object_make(SMALL_FLAMES, x, flame);
    play_sound_if_seen(0x15, x);
    obj.speed_x[flame] = rd(WHERE + (n << 1));
    obj.speed_y[flame] = rd(WHERE + 1 + (n << 1));
    object_moves(flame);
}

/* ---- the axe ---- */

#define axe_way obj.v1
#define axe_flies obj.v2                                     /* frames until it slows down to come back */
enum { IN_AN_ARC = 2 };                                      /* axe_way; 0 and 1: high and low */

void axe_armor_s4_axe_works(u8 x)
{
    /* 0 axe_armor_axe_set_up, 1 axe_armor_s4_axe_flies, 2 axe_armor_s4_axe_turns, 3 axe_armor_s4_axe_returns */
    run_nth(0xC788, obj.state[x], x);
}

static void axe_spins_on(u8 x)
{
    animate(x, 0xC847);
    object_moves(x);
}

void axe_armor_s4_axe_flies(u8 x)
{
    axe_spins_on(x);
    if (axe_way[x] == IN_AN_ARC) {
        add_speed_y(x, 0x001C);
        return;
    }
    if (--axe_flies[x] == 0) obj.state[x]++;
}

/* Slower, and then faster and faster the other way. */
void axe_armor_s4_axe_turns(u8 x)
{
    enum { PULLS = 0xC890 };                                 /* for each side: by how much, and up to which speed */

    axe_spins_on(x);
    u16 its = PULLS + (u8)(obj.timer[x] << 2);
    add_speed_x(x, rd16(its));
    if ((obj.speed_x[x] << 8 | obj.speed_x_part[x]) == rd16(its + 2)) obj.state[x]++;
}

void axe_armor_s4_axe_returns(u8 x)
{
    axe_spins_on(x);
}
