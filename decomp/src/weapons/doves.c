/* Maria's doves and the red birds. A dove flies out, sweeping up a little, slows down, turns, and flies home to her
 * wherever she is; she has two in the air at most, and they are to enemies what the whip is. Of the red birds, a
 * subweapon, two leave her at a time: one ahead and one behind her. */
#include "crashes.h"

enum { FLIES_OUT, TURNS_BACK, FLIES_HOME };                  /* acts */
enum { RED_BIRD = 5, RED = 0x85 };                           /* a kind; a palette */

u8 dove_works(void)
{
    /* 0 dove_starts, 1 dove_flies_out, 2 dove_turns, 3 dove_flies_home */
    return run_state(0xC773);
}

void dove_starts(void)
{
    u8 x = game.self;
    maria_weapon_faces(x);
    put_at_hero(x, 10, obj.state[HERO] == CROUCHES ? 3 : -13);
    set_box(x, 8, 8);
    obj.box_x[x] = -4;
    speed_x_nth(0, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    speed_y_nth(1, x, MARIA_SPEEDS_Y);
    set_pull(x, -0x10);
    strikes_as(x, AS_WHIP);
    maria_weapon_starts(FLIES_OUT, x);
}

void dove_flies_out(void)
{
    u8 x = game.self;
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    maria_weapon_moves(x);
    weapon_falls(x);
    if (dove_slows_down(x)) return;
    speed_y_nth(2, x, MARIA_SPEEDS_Y);
    set_pull(x, 6);
    maria_weapon_starts(TURNS_BACK, x);
}

/* False when that has turned it around. */
bool dove_slows_down(u8 x)
{
    u8 before = obj.speed_x[x];
    tmp[0] = before;
    add_speed_x(x, nth(0xC8A2, obj.left[x]));
    return !((obj.speed_x[x] ^ before) & 0x80);
}

void dove_turns(void)
{
    u8 x = game.self;
    if (back_at_maria(x)) {
        object_clear(x);
        return;
    }
    object_moves_yx(x);
    weapon_falls(x);
    if (!weapon_act_ended(x, MARIA_WEAPON_ACTS)) return;
    course[x] = rd(0xC823 + obj.left[x]);
    maria_weapon_starts(FLIES_HOME, x);
}

/* It aims at her head: for that she is moved there and back. */
void dove_flies_home(void)
{
    u8 x = game.self;
    if (back_at_maria(x)) {
        object_clear(x);
        return;
    }
    object_moves_yx(x);
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    u8 y = obj.y[HERO], y_page = obj.y_page[HERO];
    add_y(HERO, (s8)obj.box_y[HERO]);
    if (obj.state[HERO] != CROUCHES) add_y(HERO, -13);
    set_speed_at(x, angle_to_hero(x), 0x0300);
    obj.y_page[HERO] = y_page;
    obj.y[HERO] = y;
}

/* Or below the screen. */
bool back_at_maria(u8 x)
{
    return obj.y_page[x] == 1 || within_reach_of_hero(x, 4, 18);
}

/* ---- the red birds ---- */

u8 red_bird_works(void)
{
    /* 0 red_bird_starts, 1 red_bird_flies_out, 2 red_bird_turns, 3 red_bird_flies_home */
    return run_state(0xC8E5);
}

/* The first of a pair brings the other along, and looks the other way itself: for that Maria is turned around and
 * back. */
void red_bird_starts(void)
{
    u8 x = game.self;
    u8 left = obj.left[HERO];
    if (x == SUBWEAPONS || x == SUBWEAPONS + 3) {
        obj.kind[x + 1] = RED_BIRD;
        obj.left[HERO] = !(left & 1);
    }
    dove_starts();
    speed_x_nth(4, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    speed_y_nth(5, x, MARIA_SPEEDS_Y);
    set_pull(x, 0x44);
    obj.palette[x] = RED;
    obj.left[HERO] = left;
}

void red_bird_flies_out(void)
{
    dove_flies_out();
}

void red_bird_turns(void)
{
    dove_turns();
}

void red_bird_flies_home(void)
{
    dove_flies_home();
}
