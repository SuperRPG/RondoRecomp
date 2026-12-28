/* The cave of candles under stage 3's chapel. Two lifts hang there on chains over a wheel in the ceiling, and one
 * goes up as the other goes down: with the hero on one of them it sinks, and a rock in the ceiling trembles. The rock
 * comes loose when it is hit, falls onto the lift below it, and that one goes down for good; who stands on the other
 * one is pulled up through the ceiling, into a room with treasures. The lift can be ridden down a little there, but
 * always comes up again.
 *
 * Here are also the big candles in front, which can be put out for what is in them. */
#include "objects.h"
#include "../weapons/weapons.h"

/* ---- the lifts: each has its chain in the slot after its own ---- */

#define other_lift obj.param                                 /* its slot; none in the room above */
#define lift_is_heavy obj.timer                              /* the rock lies on it */
#define lift_is_loaded obj.v1                                /* (in the room above) the hero has made it sink */
#define lift_is_loud obj.v2                                  /* its chain rattles */
enum { ROCK = 0x2E, PLACE_OF_ROCK };                         /* slots: the second one marks where the rock hangs */
enum { CHAIN_RATTLES = 0xAB };                               /* a sample: card_22 stops it */
enum { SLOWEST = 1, FAST = 3 };                              /* pixels a frame */
enum { HEIGHT_ABOVE = 0x90, CHAIN_ABOVE = 0xF0 };            /* where the lift comes to rest in the room above */

static bool hero_stands_on_lift(u8 x)
{
    SET16(tmp[8], 0x061A);
    return hero_lands_on(x);
}

static void lift_goes(u8 x, u8 speed)
{
    obj.speed_y[x] = speed;
    obj.speed_y[x + 1] = speed;
    object_moves(x);
    object_moves(x + 1);
}

/* The hero's weight against the empty one. */
static void lift_balances(u8 x)
{
    enum { LOWEST = 0xA9 };

    if (!hero_stands_on_lift(x) || (s8)obj.speed_y[HERO] < 0 || obj.y[x] >= LOWEST) {
        if (lift_is_loud[x] == 0) return;
        card_22();
        cave_lift_is_quiet(x);
        return;
    }
    cave_lift_rattles_once(x);
    u8 other = other_lift[x];
    obj.y[x] += SLOWEST;
    add_y(x + 1, SLOWEST);
    obj.y[other] -= SLOWEST;
    add_y(other + 1, -SLOWEST);
    obj.x[ROCK] = tremble_by_one() + obj.x[PLACE_OF_ROCK];
    obj.y[ROCK] = tremble_by_one() + obj.y[PLACE_OF_ROCK];
}

/* With the rock on one of them. The heavy one moves both; the one in the room above moves by itself. */
static void lift_is_pulled_up(u8 x)
{
    enum { TOP = 0x10, ROOM_ABOVE = 5, TO_ANOTHER_ROOM = 2 };
    u8 goes_up = x;

    hero_stands_on_lift(x);
    if (other_lift[x] != 0) {
        if (lift_is_heavy[x] == 0) return;
        cave_lift_rattles_once(x);
        lift_goes(x, FAST);
        goes_up = other_lift[x];
    } else if (obj.y[x] < HEIGHT_ABOVE) {
        obj.y[x] = HEIGHT_ABOVE;
        obj.y[x + 1] = CHAIN_ABOVE;
        obj.state[x]++;
        return;
    }
    lift_goes(goes_up, -FAST);
    if (obj.y[HERO] >= TOP) return;
    game.room = ROOM_ABOVE;
    game.entrance = 0;
    game.leaving = TO_ANOTHER_ROOM;
}

/* It drops a little when the hero gets on, and comes back up. */
static void lift_hangs_above(u8 x)
{
    enum { CHAIN_IS_HIGHER = 0xA0, FARTHER_ON = 0x48 };

    cave_lift_floats_up(HEIGHT_ABOVE, x);
    set_y(x + 1, AT_Y(x) - CHAIN_IS_HIGHER);
    if (!hero_stands_on_lift(x)) {
        lift_is_loaded[x] = 0;
        return;
    }
    if (lift_is_loaded[x] != 0 || obj.x[HERO] < FARTHER_ON) return;
    cave_lift_rattles_once(x);
    set_speed_y(x, 0x01C0);
    lift_is_loaded[x]++;
}

void cave_lift_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        if (other_lift[x] != 0) return;
        mark_gone(x);                                        /* the hero is on it: it comes up just once */
        mark_gone(x + 1);
        lift_is_heavy[x]++;
        obj.state[x]++;
        cave_lift_rattles(x);
        return;
    case 1:
        lift_balances(x);
        return;
    case 2:
        lift_is_pulled_up(x);
        return;
    default:
        lift_hangs_above(x);
        return;
    }
}

void cave_lift_is_quiet(u8 x)
{
    lift_is_loud[x] = 0;
}

/* -1, 0 or 1. */
u8 tremble_by_one(void)
{
    random_next(NULL);
    return (game.random & 1) + (game.frame & 1) - 1;
}

void cave_lift_rattles_once(u8 x)
{
    if (lift_is_loud[x] == 0) cave_lift_rattles(x);
}

void cave_lift_rattles(u8 x)
{
    lift_is_loud[x]++;
    play_sound(CHAIN_RATTLES);
}

/* As if on water: slower and slower down, then up to `height` again, where it stays. */
void cave_lift_floats_up(u8 height, u8 x)
{
    object_moves_y(x);
    if (obj.y[x] > height) {
        add_speed_y(x, -0x0040);
        return;
    }
    obj.y[x] = height;
    set_speed_y(x, 0);
    if (lift_is_loud[x] == 0) return;
    card_22();
    lift_is_loud[x] = 0;
}

/* ---- the rock in the ceiling ---- */

#define lift_below obj.param                                 /* its slot */
#define rock_has_landed obj.v1

static void ceiling_rock_trembles(u8 x)
{
    if (--obj.timer[x] == 0) {
        obj.state[x]++;
        obj.x[x] = obj.x[x + 1];
        obj.y[x] = obj.y[x + 1];
        return;
    }
    obj.x[x] = tremble_by_two() + obj.x[x + 1];
    obj.y[x] = tremble_by_two() + obj.y[x + 1];
}

/* Onto the lift, and down with it. From then on neither rock nor lifts are there when the hero comes back. */
static void ceiling_rock_falls(u8 x)
{
    if (rock_has_landed[x] != 0) {
        object_moves(x);
        if (obj.y_page[x] != 0 && obj.y[x] >= 0x80) object_clear(x);
        return;
    }
    add_speed_y(x, 0x0028);
    object_moves(x);
    u8 lift = lift_below[x];
    if (obj.y[lift] >= obj.y[x] + 8) return;
    rock_has_landed[x]++;
    mark_gone(x);
    obj.state[lift]++;
    lift_is_heavy[lift]++;
    mark_gone(lift);
    mark_gone(lift + 1);
    u8 other = other_lift[lift];
    obj.state[other]++;
    mark_gone(other);
    mark_gone(other + 1);
    obj.speed_y[x] = FAST;
}

void lift_rock_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        return;
    case 1:
        if (obj.hit_by[x] < AS_WHIP) return;
        obj.timer[x] = 0x18;
        obj.state[x]++;
        return;
    case 2:
        ceiling_rock_trembles(x);
        return;
    default:
        ceiling_rock_falls(x);
        return;
    }
}

/* -2 to 2. */
u8 tremble_by_two(void)
{
    random_next(NULL);
    return (game.random & 3) + (game.frame & 1) - 2;
}

/* ---- a lift's chain ---- */

/* The lift moves it. When that is out of sight and gone the chain goes on by itself, and is silent. */
void lift_chain_works(u8 x)
{
#define chain_is_silent obj.timer

    if (obj.state[x] == 0) {
        lift_chain_set_up(x);
        return;
    }
    if (obj.speed_y[x] == 0 || obj.kind[x - 1] != 0) return;
    if (chain_is_silent[x] == 0) {
        chain_is_silent[x]++;
        card_22();
    }
    object_moves(x);
}

void lift_chain_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = 0x11;
    obj.sheet[x] = 6;
}

/* ---- the big candles in front ---- */

/* Hit, one goes out and something flies out of it. */
void great_candle_works(u8 x)
{
    enum { BURNS = 1, IS_OUT = 0x0D };                       /* a state, a picture */
#define item_in_candle obj.param
    u8 item;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_y[x] = 0xD0;                                 /* up at the flame */
        return;
    }
    if (obj.state[x] != BURNS) return;
    animate(x, 0xBAB4);
    if (obj.hit_by[x] < AS_WHIP) return;
    if (!free_slot_from_30(&item, NULL)) return;
    object_make(item_in_candle[x], x, item);
    obj.v11[item] = 0x10;                                    /* it can't be taken at once */
    obj.picture[x] = IS_OUT;
    obj.state[x]++;
    hero_splash_drops(1, x);
    play_sound(0x19);
}

/* ---- the room above ---- */

/* Seven of its tiles have another shape in the cave below: here they are firm ground. */
void cave_ledge_gets_firm(u8 x)
{
    enum { ITS_TILES = 0x7E1A, TILES = 7 };                  /* their shapes (level/shapes.c) */

    for (int n = 0; n < TILES; n++) wr(ITS_TILES + n, SOLID | WALL);
    object_clear(x);
}

/* ---- the picture shakes when something has come down (nobody makes one of these) ---- */

void cave_quake_works(u8 x)
{
    /* 0 set_up_and_gone, 1 cave_quake_waits, 2 cave_quake_shakes */
    run_nth(0xB38B, obj.state[x], x);
}

void cave_quake_waits(u8 x)
{
    enum { WHAT_COMES_DOWN = 0x29, DOWN = 0xB0 };            /* a slot, a height */

    if (obj.y_page[WHAT_COMES_DOWN] != 0 || obj.y[WHAT_COMES_DOWN] < DOWN) return;
    play_sound(0x4E);
    obj.state[x]++;
}

void cave_quake_shakes(u8 x)
{
    enum { FRAMES = 4 };

    if (obj.timer[x] == FRAMES) {
        object_clear(x);
        return;
    }
    set_pair(&layers.shake_y_high, &layers.shake_y, nth(0xB3C8, obj.timer[x]));
    obj.timer[x]++;
}
