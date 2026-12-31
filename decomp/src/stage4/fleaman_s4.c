/* Stage 4's fleamen. One sits for a moment when it has come into sight, and then hops at the hero, one way or another,
 * without a stop. One never gets up: it sits on a hidden button (switches_s4.c). And over the long pit of spikes they
 * come down from above, one after another, from when the hero steps on the first floor switch there until they reach
 * the second. */
#include "objects.h"

enum { FLEAMAN = 0x21, SMALL_FLAMES = 0x9C };                /* kinds */
enum { GETS_READY = 3, DROPS_IN = 6 };                       /* its states */
enum { HOPS_ABOUT = 0, COMES_FROM_ABOVE = 1, SITS_FOR_EVER = 0xFF };         /* its parameter */
enum { STAGE_NAME = 0x54, NAME_PICTURE = 4 };                /* a slot, and what is in it while that is shown */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it is the hero */
enum { SPIKES_AT = 0xBC };
enum { FEET = 4 };                                           /* where it feels the floor: objects/probing.c */

#define sits_for obj.v1                                      /* frames */

void fleaman_s4_works(u8 x)
{
    if (obj.param[x] != HOPS_ABOUT && obj.y[x] >= SPIKES_AT) {
        obj.kind[x] = SMALL_FLAMES;
        obj.state[x] = 0;
        return;
    }
    /* 0 fleaman_s4_set_up, 1 fleaman_s4_sits, 2 and 3 fleaman_s4_gets_ready, 4 fleaman_jumps, 5 fleaman_s4_leaps,
       6 fleaman_s4_drops_in */
    run_nth(0xB11D, obj.state[x], x);
}

/* One from above that would come down on the hero, or nearly, doesn't come at all. */
void fleaman_s4_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = way_to_hero(x) & 1;
    sits_for[x] = 0x18;
    if (obj.param[x] != COMES_FROM_ABOVE) return;
    if (distance_x(x, NULL) >= 0x20) obj.state[x] = DROPS_IN;
    else object_clear(x);
}

void fleaman_s4_sits(u8 x)
{
    if (obj.picture[STAGE_NAME] == NAME_PICTURE) return;
    animate(x, 0xB17B);
    if (obj.param[x] == SITS_FOR_EVER || SEEN_PAGE(x) != 0) return;
    fleaman_s4_waits_enough(x);
}

void fleaman_s4_waits_enough(u8 x)
{
    if (--sits_for[x] == 0) obj.state[x] = GETS_READY;
}

/* ---- the next jump ---- */

void fleaman_s4_gets_ready(u8 x)
{
    obj.left[x] = way_to_hero(x) & 1;
    obj.timer[x] = 0;
    fleaman_s4_chooses_jump(x);
    obj.state[x]++;
}

/* One that has just touched the hero always does the same. */
void fleaman_s4_chooses_jump(u8 x)
{
    if (obj.hit_by[x] != 0 && obj.hit_by[x] < HIT_BY_WEAPON) {
        fleaman_chooses_jump_2(x);
        return;
    }
    /* 0 fleaman_s4_chooses_from_afar, 1 fleaman_s4_chooses_nearby, 2 fleaman_chooses_jump_4 */
    run_nth(0xB1C8, rd(0xB1B8 + (distance_x(x, NULL) >> 4)), x);
}

void fleaman_s4_chooses_from_afar(u8 x)
{
    random_next(NULL);
    switch (game.random & 7) {
    case 0:
    case 1: fleaman_chooses_jump_3(x); return;
    case 2: fleaman_chooses_jump_2(x); return;
    case 3: fleaman_chooses_jump_1(x); return;
    default: fleaman_chooses_jump_0(x);
    }
}

void fleaman_s4_chooses_nearby(u8 x)
{
    random_next(NULL);
    switch (game.random & 7) {
    case 0: fleaman_chooses_jump_3(x); return;
    case 1: fleaman_chooses_jump_2(x); return;
    case 2: fleaman_chooses_jump_0(x); return;
    default:
        if (obj.left[x] != obj.left[HERO]) fleaman_chooses_jump_0(x);
        else fleaman_chooses_jump_1(x);
    }
}

/* One picture on the way up and another on the way down. */
void fleaman_s4_leaps(u8 x)
{
    obj.picture[x] = rd(0xB284 + (obj.speed_y[x] >> 7));
    if (fall_and_probe(FEET, x, NULL)) fleaman_s4_has_landed(x);
}

void fleaman_s4_has_landed(u8 x)
{
    obj.state[x] = GETS_READY;
}

/* It falls more slowly than other things. */
void fleaman_s4_drops_in(u8 x)
{
    obj.picture[x] = 5;
    if (fall_and_probe(FEET, x, NULL)) fleaman_s4_has_landed(x);
    else add_speed_y(x, -0x0014);
}

/* ---- where they come from over the spikes: an object above the room ---- */

enum { FIRST_SWITCH = 1 << 2, SECOND_SWITCH = 1 << 4 };      /* room_list.gone[0], once the switches are down */
enum { EVERY = 0x28 };                                       /* frames */

void fleamen_s4_rain(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (!(room_list.gone[0] & FIRST_SWITCH)) return;
    if (room_list.gone[0] & SECOND_SWITCH) {
        object_clear(x);
        return;
    }
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return;
    }
    obj.timer[x] = EVERY;
    fleaman_s4_is_made(x, 0x38);
}

/* In a slot from y to 3F, up to 128 pixels to the left or the right of where it is made. */
void fleaman_s4_is_made(u8 x, u8 y)
{
    while (obj.kind[y] != 0) {
        if (++y >= 0x40) return;
    }
    object_clear(y);
    object_make(FLEAMAN, x, y);
    obj.param[y] = COMES_FROM_ABOVE;
    random_next(NULL);
    obj.speed_x[y] = game.random;
    object_moves_x(y);
    obj.speed_x[y] = 0;
}
