/* The axe armors of stage 2: in the garden, before the drawbridge, and in the castle. One keeps some distance from the
 * hero, coming and backing off, and attacks when its time has come: it throws its axe high, low or in an arc, or
 * charges with the axe held out in front. A straight throw comes back past it. Beaten, it bounces along the floor,
 * burning, and is gone (enemies/axe_armor.c has what the armors of three stages share, and the shield). */
#include "objects.h"

enum { ARMOR = 0x25, AXE, SHIELD, SMALL_FLAMES = 0x9C };     /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, ATTACKS, DIES };         /* its states */
enum { HOLDS_AXE_OUT = 0x12, LIES = 0x1B };                  /* pictures of it */
enum { WAITS = 0xBC16 };                                     /* the times between its attacks */

#define armor_goes_right obj.v2                              /* it may walk backwards */
#define armor_ticks obj.v3                                   /* (nobody reads them) */
#define armor_bounces obj.v4                                 /* when it dies */

/* ---- the armor ---- */

/* The shield is where the hand is in this picture. */
static void hold_shield(u8 x)
{
    enum { SHIELD_DROPS = 2, HANDS = 0xBFCC };
    u8 shield = x - 1;
    if (obj.kind[shield] != SHIELD || obj.state[shield] >= SHIELD_DROPS) return;
    copy_place(x, shield);
    game.self = x;
    u8 hand = (obj.picture[x] - 1) << 1;
    obj.speed_x[shield] = rd(HANDS + hand);
    obj.speed_y[shield] = rd(HANDS + 1 + hand);
    obj.left[shield] = obj.left[x];
    if (obj.left[x] != 0) obj.speed_x[shield] = -obj.speed_x[shield];
    object_moves(shield);
}

void axe_armor_s2_works(u8 x)
{
    armor_ticks[x]++;
    face_hero_in_states(x, 0xBAF4);
    axe_armor_dies_when_beaten(x);
    axe_armor_s2_box_by_picture(x);
    axe_armor_s2_acts(x);
    hold_shield(x);
}

void axe_armor_s2_box_by_picture(u8 x)
{
    obj.box_w[x] = obj.picture[x] == HOLDS_AXE_OUT ? 0x13 : 8;
}

void axe_armor_s2_acts(u8 x)
{
    /* 0 axe_armor_s2_set_up, 1 falls_then_next_state_6, 2 axe_armor_s2_comes_closer, 3 axe_armor_s2_draws_back,
     * 4 axe_armor_s2_attacks, 5 axe_armor_s2_dies */
    run_nth(0xBB56, obj.state[x], x);
}

void axe_armor_s2_set_up(u8 x)
{
    enum { THE_THIRD_SORT = 2 };                             /* obj.param; it has colors of its own */
    object_set_up(x, NULL);
    obj.left[x] = way_to_hero(x) & 1;
    obj.timer[x] = 0x40;
    object_clear(x - 1);
    object_make(SHIELD, x, x - 1);
    if (obj.param[x] == THE_THIRD_SORT) obj.palette[x] = 0x87;
}

/* ---- to and fro ---- */

void axe_armor_s2_comes_closer(u8 x)
{
    axe_armor_s2_walks(x);
    armor_goes_right[x] = obj.left[x];
    if (axe_armor_attacks_in_time(x, WAITS)) return;
    if (distance_x(x, NULL) < 0x4E) obj.state[x] = BACKS_OFF;
}

void axe_armor_s2_draws_back(u8 x)
{
    axe_armor_s2_walks(x);
    armor_goes_right[x] = obj.left[x] ^ 1;
    if (axe_armor_attacks_in_time(x, WAITS)) return;
    if (distance_x(x, NULL) >= 0x64) obj.state[x] = COMES_CLOSER;
}

void axe_armor_s2_walks(u8 x)
{
    animate(x, 0xBBD8);
    set_speed_x(x, nth(0xBBD4, armor_goes_right[x]));
    arg[4] = 6;
    walks_until_wall(x);
}

/* ---- its attacks ---- */

void axe_armor_s2_attacks(u8 x)
{
    /* 0 axe_armor_chooses_attack, 1 axe_armor_s2_throws_high, 2 axe_armor_s2_throws_low, 3 axe_armor_s2_throws_in_arc,
     * 4 axe_armor_s2_charges */
    run_nth(0xBC5D, obj.step[x], x);
}

static void throw_axe(u8 x, u16 pictures)
{
    bool ended;
    SET16(arg[0], pictures);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        axe_armor_backs_off(x);
    } else if (changes) {
        axe_armor_s2_lets_go(x);
    }
}

void axe_armor_s2_throws_high(u8 x)
{
    throw_axe(x, 0xBCF7);
}

void axe_armor_s2_throws_low(u8 x)
{
    throw_axe(x, 0xBD3B);
}

void axe_armor_s2_throws_in_arc(u8 x)
{
    throw_axe(x, 0xBD59);
}

void axe_armor_s2_lets_go(u8 x)
{
    enum { ARM_IS_FORWARD = 5 };                             /* in each of the three animations */
    u8 axe;

    if (obj.anim_at[x] != ARM_IS_FORWARD) return;
    play_sound(6);
    if (!free_slot_from_30(&axe, NULL)) return;
    object_make(AXE, x, axe);
    obj.left[axe] = obj.left[x];
    obj.v1[axe] = obj.step[x] - 1;                           /* which way it flies */
}

/* Fast at the hero, once the axe is out. */
void axe_armor_s2_charges(u8 x)
{
    if (animation_ended(x, 0xBD98)) {
        axe_armor_backs_off(x);
        return;
    }
    set_speed_x(x, nth(0xBDB1, obj.left[x]));
    if (obj.anim_at[x] < 2) return;
    arg[4] = 6;
    walks_until_wall(x);
}

/* ---- its end ---- */

void axe_armor_s2_dies(u8 x)
{
    animate(x, 0xBE03);
    obj.timer[x]--;
    axe_armor_s2_collapses(x, obj.timer[x] == 0);
}

void axe_armor_s2_collapses(u8 x, bool over)
{
    if (over) {
        object_clear(x);
        return;
    }
    axe_armor_s2_burns(x);
    if (!fall_and_probe(6, x, NULL) || obj.picture[x] != LIES) return;
    set_speed_y(x, nth(0xBDF5, armor_bounces[x]));
    if (armor_bounces[x] != 6) armor_bounces[x]++;
}

/* A flame at each of eight moments. */
void axe_armor_s2_burns(u8 x)
{
    enum { FLAMES = 8, WHERE = 0xBE4E };
    u8 flame, n = 0;

    while (obj.timer[x] != rd(0xBE46 + n)) {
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

void axe_armor_s2_axe_works(u8 x)
{
    /* 0 axe_armor_axe_set_up, 1 axe_armor_s2_axe_flies, 2 axe_armor_s2_axe_turns, 3 axe_armor_s2_axe_comes_back */
    run_nth(0xBE70, obj.state[x], x);
}

static void axe_spins_on(u8 x)
{
    animate(x, 0xBF2F);
    object_moves(x);
}

void axe_armor_s2_axe_flies(u8 x)
{
    axe_spins_on(x);
    if (axe_way[x] == IN_AN_ARC) {
        add_speed_y(x, 0x1C);
        return;
    }
    if (--axe_flies[x] == 0) obj.state[x]++;
}

/* Slower, and then faster and faster the other way. */
void axe_armor_s2_axe_turns(u8 x)
{
    enum { PULLS = 0xBF78 };                                 /* for each side: by how much, and up to which speed */
    axe_spins_on(x);
    u16 its = PULLS + (u8)(obj.timer[x] << 2);
    add_speed_x(x, rd16(its));
    if ((obj.speed_x[x] << 8 | obj.speed_x_part[x]) == rd16(its + 2)) obj.state[x]++;
}

void axe_armor_s2_axe_comes_back(u8 x)
{
    axe_spins_on(x);
}
