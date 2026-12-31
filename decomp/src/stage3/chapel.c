/* What is in the chapel of stage 3 besides its enemies, in the order the hero comes to it: the item that comes up for
 * who ducks at the right spot; the cross on the altar, which can be knocked off; the railing of the great stairs; the
 * rollers over the gaps, which turn over under the hero; the vase with food in it; the three skulls that turn around
 * when they are hit; the big bell. And the shaft for who falls out of the chapel or out of the cave below it, down to
 * the halls with the lanterns. */
#include "objects.h"
#include "../weapons/weapons.h"

enum { FOOD = 0x8B, GLITTERING_MONEY = 0x88 };               /* items */
#define cannot_be_hit obj.v11                                /* for so many frames; items can't be taken either */

/* ---- the hidden item (stages 2 and 4 have some too; objects/states.c has what they share) ---- */

#define secret obj.param                                     /* there is only number 0 */
#define ducks_for obj.timer                                  /* so many frames */
#define frames_left obj.v1

void buried_item_s3_works(u8 x)
{
    /* 0 buried_item_set_up, 1 buried_item_s3_waits, 2 buried_item_s3_goes_on */
    run_nth(0xB572, obj.state[x], x);
}

void buried_item_s3_waits(u8 x)
{
    if (!buried_item_s3_hero_right(x)) {
        frames_left[x] = ducks_for[x];
    } else if (frames_left[x] == 0) {
        obj.state[x]++;
    } else {
        frames_left[x]--;
    }
}

/* The hero is in the place, and does what this one is for. */
bool buried_item_s3_hero_right(u8 x)
{
    cannot_be_hit[x] = 0;
    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= AS_WHIP) return false;
    /* 0 hero_is_crouching */
    return call_regs(go(nth(0xB55E, secret[x])), (Regs){0}).c;
}

void buried_item_s3_goes_on(u8 x)
{
    /* 0 buried_item_steps */
    run_nth(0xB55C, secret[x], x);
}

/* (Stage 4's too, and what follows. `works`: what it does in each step.) */
void buried_item_steps(u8 x, u16 works)
{
    /* 0 buried_item_comes_out, 1 buried_item_rises */
    run_nth(works, obj.step[x], x);
}

/* A pixel a frame, and from then on it is an item like any other: `items` has which. */
void buried_item_rises(u8 x, u16 items)
{
    obj.y[x]--;
    if (--obj.v1[x] != 0) return;
    mark_gone(x);
    obj.kind[x] = rd(items + secret[x]);
    obj.state[x] = 0;
    obj.step[x] = 0;
    obj.box_x[x] = 0;
    obj.box_y[x] = 0;
    set_speed_y(x, 0);
}

/* ---- the cross on the altar: a candle, but for its looks ---- */

void altar_cross_works(u8 x)
{
    enum { ALTAR_CROSS = 0xCE };

    candle_works(x);
    if (obj.kind[x] == ALTAR_CROSS) return;
    set_speed_x(x, 0x0180);                                  /* it was hit: what is in it hops off the altar */
    set_speed_y(x, -0x0380);
    play_sound(0x19);
    hero_splash_drops(1, x);
}

/* ---- the railing: at each end of the stairs one of these puts the hero behind it, or in front again ---- */

void railing_sorts_hero(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    obj.behind[HERO] = rd(0xB9A8 + ((way_to_hero(x) ^ obj.param[x]) & 1));
}

/* ---- five rollers in a row ---- */

#define roller_turns_right obj.v1

static bool hero_stands_on_rollers(u8 x)
{
    SET16(tmp[8], 0x1A1C);
    return hero_lands_on(x);
}

void roller_works(u8 x)
{
    /* 0 object_set_up, 1 roller_waits, 2 roller_gives_way, 3 roller_turns_over */
    run_nth(0xB42B, obj.state[x], x);
}

void roller_waits(u8 x)
{
    obj.palette[x] = 0x87;
    if (!hero_stands_on_rollers(x) || obj.speed_y[HERO] == 0) return;
    roller_turns_right[x] = way_to_hero(x) & 1;
    obj.timer[x] = 5;
    obj.state[x]++;
}

/* The hero has these few frames to jump off. */
void roller_gives_way(u8 x)
{
    hero_stands_on_rollers(x);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

/* ---- the vase ---- */

void vase_s3_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_h[x] = 0x10;
        obj.sheet[x] = 6;
        obj.picture[x] = 0x14;
        return;
    }
    if (obj.hit_by[x] < AS_WHIP) return;
    mark_gone(x);
    obj.kind[x] = FOOD;
    obj.state[x] = 0;
    play_sound(0x19);
    hero_splash_drops(1, x);
}

/* ---- three skulls that hang from the ceiling ---- */

/* They are in slots one after another. The whip turns them around; with all three turned there is money, once. */

#define skull_is_middle obj.param
#define skull_is_turned obj.left
enum { SKULL_WAITS = 1, SKULL_TURNS, SKULL_DONE };

void turning_skull_works(u8 x)
{
    u8 money;

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        return;
    case SKULL_WAITS:
        break;
    case SKULL_TURNS:
        if (--obj.timer[x] == 0) obj.state[x] = SKULL_WAITS;
        return;
    default:
        return;
    }
    if (skull_is_middle[x] && (skull_is_turned[x] & skull_is_turned[x + 1] & skull_is_turned[x - 1]) != 0
        && free_slot_from_30(&money, NULL)) {
        object_make(GLITTERING_MONEY, x, money);
        cannot_be_hit[money] = 0x10;
        obj.state[x] = SKULL_DONE;
        obj.state[x + 1] = SKULL_DONE;
        obj.state[x - 1] = SKULL_DONE;
        return;
    }
    if (obj.hit_by[x] != AS_WHIP) return;
    skull_is_turned[x] ^= 1;
    obj.timer[x] = 0x20;
    obj.state[x] = SKULL_TURNS;
    play_sound(0x3A);
}

/* ---- the bell ---- */

#define bell_hit_by obj.v1
enum { BELL_HANGS = 1, BELL_SWINGS };

/* It rings at each hit, and something falls out of it: small hearts, money, a subweapon, or a fleaman. The giant
 * skeleton rings it as it dies, and there is always food in it then. Once the bell is there the camera doesn't go
 * back to the right, to the stairs. */
void big_bell_works(u8 x)
{
    enum { ITEMS = 0xBA54, RUNG_BY_SKELETON = 0xFF, FALLS_IN = 2 };      /* (the last is for the fleaman) */
    u8 thing;

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        layers.last_page = layers.first_page[0] + 1;
        return;
    case BELL_HANGS:
        if (obj.hit_by[x] < AS_WHIP) return;
        bell_hit_by[x] = obj.hit_by[x];
        if (free_slot_from_30(NULL, NULL)) obj.state[x] = BELL_SWINGS;
        return;
    }
    if (!animation_ended(x, 0xBA5C)) {
        bool at_side = obj.anim_at[x] == 2 || obj.anim_at[x] == 6;
        if (obj.anim_wait[x] == 0 && at_side) play_sound(0xA7);
        return;
    }
    if (!free_slot_from_30(&thing, NULL)) return;
    u8 kind = FOOD;
    if (bell_hit_by[x] != RUNG_BY_SKELETON) {
        random_next(NULL);
        kind = rd(ITEMS + (game.random & 7));
    }
    object_make(kind, x, thing);
    cannot_be_hit[thing] = 0x10;
    obj.param[thing] = FALLS_IN;
    obj.state[x] = BELL_HANGS;
}

/* ---- the shaft ---- */

#define from_the_cave obj.param

/* The hero falls out of one part of the stage into the last one, and needs the shapes of its tiles on the way
 * already. After a death from here on it goes on in the room at the bottom. For who has fallen out of the cave this
 * one turns into the exit to the other hall. */
void shaft_s3_works(u8 x)
{
    enum { SHAPE_LISTS = 0x9CB0, ROOM_AT_BOTTOM = 7, BOTTOM_PAGE = 6 };
    enum { THE_PART_BEFORE = 2, LAST_PART };
    enum { EXIT = 0xC2, TO_OTHER_HALL = 0x0D };

    if (obj.state[x] != 0) {
        if (layers.y_page[0] != BOTTOM_PAGE) return;
        layers.background = 0;
        game.part = THE_PART_BEFORE;
        object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    game.part = LAST_PART;
    shapes_set_up(SHAPE_LISTS);
    game.part = THE_PART_BEFORE;
    game.room_before = ROOM_AT_BOTTOM;
    if (from_the_cave[x] == 0) return;
    game.part = LAST_PART;
    obj.kind[x] = EXIT;
    obj.state[x] = 0;
    set_x(x, 0x0080);
    set_y(x, 0x00FE);
    obj.param[x] = TO_OTHER_HALL;
    tiles_put(0x87, 4);
}
