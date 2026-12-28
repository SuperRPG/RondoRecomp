/* Richter's holy water, from where the bottle has broken (thrown.c), and its item crash.
 * On the ground a flame runs forward from it, down steps and slopes as well, and two more follow; on stairs or at a
 * wall it just bursts. The crash is a rain of holy water, all over the screen: drops fall for nearly three seconds,
 * and what they hit steams. */
#include "crashes.h"

enum { FURTHER_FIRE = 0x0A, RAIN_DROP = 0x0F, STEAM = 0x9C };  /* kinds */
enum { FIRE_BURNS = 0x12 };                                  /* an act */
enum { STEAM_SLOTS = 0x30, STEAM_END = 0x40 };

/* a flame: how many were before it; and the place behind it where the next one starts */
#define fire_number obj.v1
#define tail_x obj.v2
#define tail_page obj.v3
#define tail_part obj.v4

/* the rain (the crash's object); it has ten slots for its drops */
#define rain_next_slot obj.timer
#define rain_next_place obj.v1
enum { DROPS = SUBWEAPONS + 1, DROP_PLACES = 0xD56D, DROP_PICTURES = 0xD569 };

/* ---- the fire ---- */

void holy_water_bursts(void)
{
    u8 x = game.self;
    weapon_moves_striking(x);
    if (!weapon_act_goes_on(x, RICHTER_WEAPON_ACTS)) object_clear(x);
}

/* The second and third flame. */
void holy_fire_works(void)
{
    /* 0 holy_fire_runs, 1 holy_fire_falls */
    run_state(0xCE19);
}

/* Goes on like the one before it. False when it has burnt down. */
static bool fire_burns_on(u8 x)
{
    if (weapon_act_ended(x, RICHTER_WEAPON_ACTS)) {
        object_clear(x);
        return false;
    }
    holy_fire_spreads(x);
    weapon_moves_striking(x);
    holy_fire_keeps_tail(x);
    return true;
}

void holy_fire_runs(void)
{
    bool in_the_air;

    u8 x = game.self;
    if (!fire_burns_on(x)) return;
    u8 ground = weapon_ground_below(8, x, &in_the_air);
    if (in_the_air) {
        object_next_state(x);
        return;
    }
    if (ground & SOFT) speed_y_nth(8, x, RICHTER_SPEEDS_Y);
    else holy_fire_out_of_ground(x);
    SET16(tmp[4], nth(0xCE0F, obj.left[x]));
    SET16(tmp[6], 0);
    if (weapon_probes(x, NULL, NULL) & (WALL | FIRM_STAIRS)) weapon_stops_x(x);
}

void holy_fire_falls(void)
{
    u8 x = game.self;
    if (!fire_burns_on(x)) return;
    if (weapon_ground_below(8, x, NULL) == 0) {
        weapon_pulled_down(0x28, x);
        return;
    }
    holy_fire_out_of_ground(x);
    obj.y_part[x] = 0;
    weapon_stops_y(x);
    obj.state[x]--;
}

/* takes how deep it is in the ground in tmp[2] (weapon_probes) */
void holy_fire_out_of_ground(u8 x)
{
    add_y(x, -(s8)tmp[2]);
}

/* The tail goes the same way at a quarter of a pixel a frame, and with the room as the camera goes. */
void holy_fire_keeps_tail(u8 x)
{
    int by = 0;
    if ((obj.speed_x[x] | obj.speed_x_part[x]) != 0) by = (s8)obj.speed_x[x] < 0 ? -0x40 : 0x40;
    int to = (tail_page[x] << 16 | tail_x[x] << 8 | tail_part[x]) + by + (s8)-layers.moved_x[0] * 0x100;
    tail_part[x] = to;
    tail_x[x] = to >> 8;
    tail_page[x] = to >> 16;
}

/* Near the end of its act it lights the next one, in the slot behind it. */
void holy_fire_spreads(u8 x)
{
    u8 next = x + 1;
    if (obj.layer[x] != 0x0B || fire_number[x] == 2) return;
    fire_number[next] = fire_number[x] + 1;
    obj.behind[next] = obj.behind[x];
    obj.left[next] = obj.left[x];
    obj.x[next] = tail_x[next] = tail_x[x];
    obj.x_page[next] = tail_page[next] = tail_page[x];
    obj.x_part[next] = tail_part[next] = obj.x_part[x];
    set_y(next, AT_Y(x));
    obj.speed_x[next] = obj.speed_x[x];
    obj.speed_x_part[next] = obj.speed_x_part[x];
    obj.speed_y[next] = obj.speed_y[x];
    obj.speed_y_part[next] = obj.speed_y_part[x];
    obj.sheet[next] = obj.sheet[x];
    obj.weapon[next] = obj.weapon[x];
    weapon_act_start(FIRE_BURNS, next, RICHTER_WEAPON_ACTS);
    obj.kind[next] = FURTHER_FIRE;
    obj.state[next] = 0;
}

/* ---- the item crash: the rain ---- */

/* The screen flashes until Richter's hand is up; then a drop starts every other frame, as long as there is a slot. */
void holy_rain_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        if (act_step[HERO] != 2) {
            colors_flash(2, 3);
            return;
        }
        obj.wait[x] = 0xA0;
        play_sound(0x33);
        hero.kept_sprite_order = game.sprite_order;
        game.sprite_order = 2;
        object_next_state(x);
        return;
    }
    if (--obj.wait[x] == 0) {
        game.sprite_order = hero.kept_sprite_order;
        object_clear(x);
        return;
    }
    u8 drop = DROPS + rain_next_slot[x];
    if (game.frame & 1 || obj.kind[drop] != 0) return;
    obj.kind[drop] = RAIN_DROP;
    u16 place = DROP_PLACES + (u8)(rain_next_place[x] << 2);
    SET16(tmp[0], rd16(place));
    SET16(tmp[2], rd16(place + 2));
    set_y(drop, PTR(tmp[0]));
    set_x(drop, PTR(tmp[2]) + (game.frame & 7));
    obj.sheet[drop] = 1;
    obj.picture[drop] = 0x61;
    speed_x_nth(4, drop, RICHTER_SPEEDS_X);
    weapon_speed_by_side(drop);
    speed_y_nth(5, drop, RICHTER_SPEEDS_Y);
    obj.weapon[drop] = AS_RAIN;
    weapon_strikes(drop);
    rain_next_place[x] = (rain_next_place[x] + 1) & 0x0F;
    rain_next_slot[x] = bcd_add(rain_next_slot[x], 1, 0) & 0x0F;  /* 0 to 9 */
}

/* A drop can hit again every eighth frame. */
void holy_rain_drop_works(void)
{
    u8 x = game.self;
    obj.picture[x] = rd(DROP_PICTURES + (((x & 1) ^ game.frame) & 3));
    weapon_flickers(x);
    weapon_moves(x);
    if (obj.hit[x] != 0) holy_rain_steams(obj.hit[x]);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    obj.hit[x] = 0;
    obj.side[x] = (game.frame & 7) == 0;
}

/* Steam over the enemy that was hit, now further to the left, now to the right. */
void holy_rain_steams(u8 struck)
{
    if (obj.side[struck] < AN_ENEMY) return;
    s8 aside = (game.frame >> 3) - 0x10;
    tmp[4] = aside < 0 ? 0xFF : 0;
    SET16(tmp[0], AT_X(struck) + aside);
    SET16(tmp[2], AT_Y(struck) - 0x10);
    u8 steam = STEAM_SLOTS;
    while (obj.kind[steam] != 0) {
        if (++steam == STEAM_END) return;
    }
    object_clear(steam);
    obj.kind[steam] = STEAM;
    weapon_at_place(steam);
}
