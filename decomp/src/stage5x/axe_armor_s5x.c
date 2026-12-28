/* The axe armors of stage 5': one on the bridge, more in the brick halls and in the last hall, most of them blue, two
 * brown. One keeps some distance from the hero, coming and backing off, and attacks when its time has come: it throws
 * its axe high, low or in an arc, or charges with the axe held out in front. A straight throw comes back past it.
 * Beaten, it bounces along the floor, burning, and is gone (enemies/axe_armor.c has what the armors of three stages
 * share, and the shield). */
#include "objects.h"

enum { AXE = 0x32, SHIELD, SMALL_FLAMES = 0x9C };            /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, ATTACKS, DIES };         /* its states */
enum { THROWS_IN_AN_ARC = 3 };                               /* a step of ATTACKS */
enum { FIRST_PICTURE = 0x42, HOLDS_AXE_OUT = 0x53, LIES = 0x5C };
enum { BROWN = 2 };                                          /* obj.param */

#define armor_goes_right obj.v2                              /* it may walk backwards */
#define armor_ticks obj.v3                                   /* (nobody reads them) */
#define armor_bounces obj.v4                                 /* when it dies */
#define armor_attacks obj.v5                                 /* counts them: it goes through a list of 16 */

/* ---- the armor ---- */

/* The shield is where the hand is in this picture. */
static void hold_shield(u8 x)
{
    enum { SHIELD_DROPS = 2, HANDS = 0xC95B };
    u8 shield = x - 1;

    if (obj.kind[shield] != SHIELD || obj.state[shield] >= SHIELD_DROPS) return;
    copy_place(x, shield);
    game.self = x;
    u8 hand = (obj.picture[x] - FIRST_PICTURE) << 1;
    obj.speed_x[shield] = rd(HANDS + hand);
    obj.speed_y[shield] = rd(HANDS + 1 + hand);
    obj.left[shield] = obj.left[x];
    if (obj.left[x] != 0) obj.speed_x[shield] = -obj.speed_x[shield];
    object_moves(shield);
}

void axe_armor_s5x_works(u8 x)
{
    armor_ticks[x]++;
    face_hero_in_states(x, 0xC4A7);
    axe_armor_dies_when_beaten(x);
    axe_armor_s5x_box_by_picture(x);
    axe_armor_s5x_acts(x);
    hold_shield(x);
}

void axe_armor_s5x_box_by_picture(u8 x)
{
    obj.box_w[x] = obj.picture[x] == HOLDS_AXE_OUT ? 0x13 : 8;
}

void axe_armor_s5x_acts(u8 x)
{
    /* 0 axe_armor_s5x_set_up, 1 falls_then_next_state_6, 2 axe_armor_s5x_comes_closer, 3 axe_armor_s5x_draws_back,
     * 4 axe_armor_s5x_attacks, 5 axe_armor_s5x_collapses */
    run_nth(0xC509, obj.state[x], x);
}

void axe_armor_s5x_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = way_to_hero(x) & 1;
    obj.timer[x] = 0x40;
    object_clear(x - 1);
    object_make(SHIELD, x, x - 1);
    if (obj.param[x] == BROWN) obj.palette[x] = 0x87;
}

/* ---- to and fro ---- */

void axe_armor_s5x_comes_closer(u8 x)
{
    axe_armor_s5x_walks(x);
    armor_goes_right[x] = obj.left[x];
    if (axe_armor_s5x_attacks_in_time(x)) return;
    if (distance_x(x, NULL) < 0x4E) obj.state[x] = BACKS_OFF;
}

void axe_armor_s5x_draws_back(u8 x)
{
    axe_armor_s5x_walks(x);
    armor_goes_right[x] = obj.left[x] ^ 1;
    if (axe_armor_s5x_attacks_in_time(x)) return;
    if (distance_x(x, NULL) >= 0x60) obj.state[x] = COMES_CLOSER;
}

void axe_armor_s5x_walks(u8 x)
{
    animate(x, 0xC58B);
    set_speed_x(x, nth(0xC587, armor_goes_right[x]));
    arg[4] = 6;
    walks_until_wall(x);
}

/* True: now. The waits are the same for all of them here. */
bool axe_armor_s5x_attacks_in_time(u8 x)
{
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return false;
    }
    obj.timer[x] = rd(0xC5BE + (armor_attacks[x] & 7));
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
    return true;
}

/* ---- its attacks ---- */

void axe_armor_s5x_attacks(u8 x)
{
    /* 0 axe_armor_s5x_chooses_attack, 1 axe_armor_s5x_throws_high, 2 axe_armor_s5x_throws_low,
     * 3 axe_armor_s5x_throws_in_arc, 4 axe_armor_s5x_charges */
    run_nth(0xC5F5, obj.step[x], x);
}

/* The next of its list, with the hero at about its height; above or below them, every fourth time the axe in an arc.
 * */
void axe_armor_s5x_chooses_attack(u8 x)
{
    if (distance_y(x) < 0x18) {
        obj.step[x] = rd(0xC638 + (u8)((obj.param[x] << 4) + (armor_attacks[x] & 0x0F)));
        armor_attacks[x]++;
        return;
    }
    armor_attacks[x]++;
    if ((armor_attacks[x] & 3) == 0) obj.step[x] = THROWS_IN_AN_ARC;
    else obj.state[x] = BACKS_OFF;
}

static void throw_axe(u8 x, u16 pictures)
{
    bool ended;

    SET16(arg[0], pictures);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) axe_armor_s5x_backs_off(x);
    else if (changes) axe_armor_s5x_lets_go(x);
}

void axe_armor_s5x_throws_high(u8 x)
{
    throw_axe(x, 0xC684);
}

void axe_armor_s5x_throws_low(u8 x)
{
    throw_axe(x, 0xC6C8);
}

void axe_armor_s5x_throws_in_arc(u8 x)
{
    throw_axe(x, 0xC6E6);
}

void axe_armor_s5x_lets_go(u8 x)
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
void axe_armor_s5x_charges(u8 x)
{
    if (animation_ended(x, 0xC725)) {
        axe_armor_s5x_backs_off(x);
        return;
    }
    set_speed_x(x, nth(0xC73E, obj.left[x]));
    if (obj.anim_at[x] < 2) return;
    arg[4] = 6;
    walks_until_wall(x);
}

/* ---- its end ---- */

void axe_armor_s5x_collapses(u8 x)
{
    animate(x, 0xC790);
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    axe_armor_s5x_burns(x);
    if (!fall_and_probe(6, x, NULL) || obj.picture[x] != LIES) return;
    set_speed_y(x, nth(0xC782, armor_bounces[x]));
    if (armor_bounces[x] != 6) armor_bounces[x]++;
}

/* A flame at each of eight moments. */
void axe_armor_s5x_burns(u8 x)
{
    enum { FLAMES = 8, WHEN = 0xC7D3, WHERE = 0xC7DB };
    u8 flame, n = 0;

    while (obj.timer[x] != rd(WHEN + n)) {
        if (++n >= FLAMES) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&flame, NULL)) return;
    object_make(SMALL_FLAMES, x, flame);
    play_sound(0x15);
    obj.speed_x[flame] = rd(WHERE + (n << 1));
    obj.speed_y[flame] = rd(WHERE + 1 + (n << 1));
    object_moves(flame);
}

/* ---- the axe ---- */

#define axe_way obj.v1
#define axe_flies obj.v2                                     /* frames until it slows down to come back */
enum { IN_AN_ARC = 2 };                                      /* axe_way; 0 and 1: high and low */

void axe_armor_s5x_axe_works(u8 x)
{
    /* 0 axe_armor_s5x_axe_set_up, 1 axe_armor_s5x_axe_flies, 2 axe_armor_s5x_axe_turns,
     * 3 axe_armor_s5x_axe_comes_back */
    run_nth(0xC7FD, obj.state[x], x);
}

/* An arc is made to come down on the hero, for every 32 pixels they are away. */
void axe_armor_s5x_axe_set_up(u8 x)
{
    object_set_up(x, NULL);
    axe_armor_axe_leaves_hand(x, 0xC888);
    axe_flies[x] = 0x38;
    if (axe_way[x] == IN_AN_ARC) {
        set_speed_x(x, nth(0xC85C, distance_x(x, NULL) >> 5));
        obj.speed_y[x] = -5;
    } else {
        set_speed_x(x, nth(0xC856, axe_way[x]));
        set_speed_y(x, 0);
    }
    if (obj.left[x] == 0) return;
    turn_speed_x(x);
    obj.timer[x] = 1;
}

static void axe_spins_on(u8 x)
{
    animate(x, 0xC8BE);
    object_moves(x);
}

void axe_armor_s5x_axe_flies(u8 x)
{
    axe_spins_on(x);
    if (axe_way[x] == IN_AN_ARC) {
        add_speed_y(x, 0x20);
        return;
    }
    if (--axe_flies[x] == 0) obj.state[x]++;
}

/* Slower, and then faster and faster the other way. */
void axe_armor_s5x_axe_turns(u8 x)
{
    enum { PULLS = 0xC907 };                                 /* for each side: by how much, and up to which speed */

    axe_spins_on(x);
    u16 its = PULLS + (u8)(obj.timer[x] << 2);
    add_speed_x(x, rd16(its));
    if ((obj.speed_x[x] << 8 | obj.speed_x_part[x]) == rd16(its + 2)) obj.state[x]++;
}

void axe_armor_s5x_axe_comes_back(u8 x)
{
    axe_spins_on(x);
}
