/* What the wyvern at the castle's gate (wyvern_s1.c) spits: the flames of its breath, which splash on the ground, and
 * a ball of fire that runs along the ground and throws up rocks. */
#include "objects.h"

enum { GROUND_ROCK = 0x29 };                                 /* a kind */

static void animation_restarts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static u8 chance(u8 of)
{
    random_next(NULL);
    return game.random & (of - 1);
}

/* ---- a flame of its breath ---- */

enum { ON_THE_GROUND = 0xC4 };

void wyvern_flame_works(u8 x)
{
    /* 0 wyvern_flame_set_up, 1 wyvern_flame_falls, 2 wyvern_flame_bounces, 3 wyvern_flame_goes_out */
    run_nth(0xB8FB, obj.state[x], x);
}

/* Out of the mouth: one step there, then its speed. */
void wyvern_flame_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xB92E + obj.left[x]);
    obj.speed_y[x] = 8;
    object_moves(x);
    set_speed_x(x, nth(0xB930, obj.left[x]));
    obj.speed_y[x] = 6;
}

void wyvern_flame_falls(u8 x)
{
    animate(x, 0xB97E);
    object_moves(x);
    if (obj.y[x] < ON_THE_GROUND) return;
    obj.y[x] = ON_THE_GROUND - 2;
    set_speed_x(x, nth(0xB989, chance(16)));
    set_speed_y(x, nth(0xB9A9, chance(8)));
    animation_restarts(x);
    obj.state[x]++;
}

void wyvern_flame_bounces(u8 x)
{
    animate(x, 0xB9F9);
    object_moves(x);
    if (SEEN_PAGE(x) != 0) {
        object_clear(x);
        return;
    }
    add_speed_y(x, 0x0012);
    if (obj.y[x] < ON_THE_GROUND) return;
    obj.y[x] = ON_THE_GROUND;
    obj.side[x] = 0;                                         /* it no longer hurts */
    animation_restarts(x);
    obj.state[x]++;
}

void wyvern_flame_goes_out(u8 x)
{
    if (animation_ended(x, 0xBA15)) object_clear(x);
}

/* ---- the fire that runs along the ground ---- */

#define frames_seen obj.timer

void ground_fire_works(u8 x)
{
    frames_seen[x]++;
    /* 0 ground_fire_set_up, 1 ground_fire_falls, 2 ground_fire_runs */
    run_nth(0xBB8B, obj.state[x], x);
}

void ground_fire_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xBBB6 + obj.left[x]);
    obj.speed_y[x] = 8;
    object_moves(x);
    set_speed_x(x, rd(0xBBB8 + obj.left[x]) << 8);
    obj.speed_y[x] = 4;
}

/* From the ground on it runs to where the hero is just then. */
void ground_fire_falls(u8 x)
{
    animate(x, 0xBBF1);
    object_moves(x);
    if (obj.y[x] < 0xC8) return;
    obj.left[x] = way_to_hero(x) & 1;
    u8 speed = nth(0xBBF7, obj.left[x]);                     /* the low byte of what is there, for both of its bytes */
    set_speed_x(x, speed << 8 | speed);
    obj.y[x] = 0xC7;
    obj.picture[x] = 0;
    obj.state[x]++;
}

void ground_fire_runs(u8 x)
{
    animate(x, 0xBC14);
    ground_fire_throws_rocks(x);
    object_moves_x(x);
    if (SEEN_PAGE(x) != 0) object_clear(x);
}

/* (Without a free slot the rock gets the one behind them, whatever is there.) */
void ground_fire_throws_rocks(u8 x)
{
    u8 rock;

    if ((frames_seen[x] & 3) != 0) return;
    play_sound(0x19);
    free_slot_from_30(&rock, NULL);
    object_make(GROUND_ROCK, x, rock);
}

void ground_rock_works(u8 x)
{
    if (obj.state[x] == 0) {
        u8 other;
        object_set_up(x, &other);
        obj.picture[x] = 0x23 + chance(2);
        obj.y[other] = 0xBE;                                 /* it must have meant its own height; this is slot 11's */
        u16 speeds = 0xBC69 + (chance(8) << 2);
        set_speed_x(x, rd16(speeds));
        set_speed_y(x, rd16(speeds + 2));
        return;
    }
    if (obj.y_page[x] != 0) {
        object_clear(x);
        return;
    }
    gravity(x);
    object_moves(x);
}
