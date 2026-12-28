/* Maria in the shell of her turtle, one of the animals she sends with up and II. Most hits do nothing to her there;
 * those that throw break the shell, which takes the harm. She walks slowly and hops, and when she falls fast she hurts
 * what she comes down on. Stairs that begin in front of her can stop her; she doesn't climb them. Up and II again
 * breaks the shell.
 *
 * The state is IN_SHELL. The shell itself is an object in slot 5 (src/weapons/turtle.c). */
#include "hero.h"

enum { SHELL = 5 };                                          /* its slot */
enum { SHELL_PIECES = 9 };                                   /* obj.kind of it, broken */
enum { GETS_IN, ON_GROUND, IN_AIR };                         /* obj.step[HERO] */
enum { ANY_STAIRS = STAIRS | FIRM_STAIRS };

static bool stairs_at(u8 foot) { return hero.ground[foot] & ANY_STAIRS; }
static bool stairs_at_feet(void) { return stairs_at(0) || stairs_at(1) || stairs_at(2); }

/* Exits down on stairs let her through or not (as hero_on_no_flight). */
static void on_way_down(bool on)
{
    hero.on_flight[2] = on;
    hero.on_flight[3] = on;
}

void maria_in_shell(void)
{
    obj.side[SHELL] = 0;
    /* 0 maria_gets_into_shell, 1 maria_walks_in_shell, 2 maria_falls_in_shell */
    call_at(nth(0xB6B7, obj.step[HERO]));
}

/* ---- in ---- */

void maria_gets_into_shell(void)
{
    u8 foot;
    hero_feels_ground(MARIA_FEET);
    maria_comes_up_to_ground();
    if (hero_act_goes_on(MARIA_ACTS) || !maria_shell_appears()) return;
    hero_feels_ground(MARIA_FEET);
    if ((hero_finds_ground(&foot) && hero_lands_there(foot, MARIA_FEET)) || stairs_at_feet()) {
        maria_shell_on_ground();
        return;
    }
    maria_shell_rests();
    maria_shell_in_air();
}

/* It appears line by line over 32 frames: its two pictures, 16 lines each, are copied within video memory, a line's
 * four words in a frame. Is it whole? */
bool maria_shell_appears(void)
{
    u8 line = obj.timer[HERO];
    tmp[0] = line < 0x10 ? line : (line - 0x10) | 0x40;
    tmp[1] = 0x6F;                                           /* from there */
    tmp[3] = 0x6C;                                           /* to there */
    for (int plane = 0; plane < 4; plane++) {
        maria_shell_word_copied();
        tmp[0] += 0x10;
    }
    return ++obj.timer[HERO] == 0x20;
}

void maria_shell_word_copied(void)
{
    vdc_select_read();
    io_wr(0x0002, tmp[0]);
    io_wr(0x0003, tmp[1]);
    vdc_select_write();
    io_wr(0x0002, tmp[0]);
    io_wr(0x0003, tmp[3]);
    vdc_select_data();
    io_wr(0x0002, io_rd(0x0002));
    io_wr(0x0003, io_rd(0x0003));
}

/* ---- in it ---- */

void maria_walks_in_shell(void)
{
    hero_stops_x();
    if (maria_wants_out_of_shell()) {
        maria_leaves_shell();
        return;
    }
    hero_feels_ground(MARIA_FEET);
    if (hero_has_no_ground(MARIA_FEET)) {
        if (stairs_at_feet()) {
            on_way_down(obj.y[HERO] >= 0xB0);
        } else {
            obj.y[HERO]++;
            hero_feels_ground(MARIA_FEET);
            if (hero_has_no_ground(MARIA_FEET)) {
                maria_shell_in_air();
                return;
            }
        }
    }
    if (hero_presses_jump()) {
        hero_off_the_ground();
        set_speed_y(HERO, -0x0180);
        maria_shell_in_air();
        return;
    }
    maria_comes_up_to_ground();
    if (!(game.pad & SIDES)) {
        maria_shell_rests();
        return;
    }
    obj.left[HERO] = !(game.pad & RIGHT);
    u8 x = obj.x[HERO];
    obj.x[HERO] += obj.left[HERO] ? -1 : 1;
    bool has_way = maria_shell_has_way();
    obj.x[HERO] = x;
    if (!has_way) {
        hero_stops_x();
        maria_shell_rests();
        return;
    }
    hero_act_step(MARIA_ACTS);
    set_speed_x(HERO, nth(0xB809, obj.left[HERO]));
    maria_shell_goes_out();
}

/* Firm stairs that begin in front of her stop her, and others, too, when there are stairs at her feet. */
bool maria_shell_has_way(void)
{
    enum { IN_FRONT = 1 };
    u8 foot, stops = stairs_at_feet() ? ANY_STAIRS : FIRM_STAIRS;
    return !(maria_stairs_ahead(&foot, NULL) & stops) || foot != IN_FRONT;
}

void maria_shell_rests(void)
{
    obj.picture[HERO] = 0x42;
    maria_shell_goes_out();
}

/* Of the two ways down only the one she faces counts. */
void maria_shell_goes_out(void)
{
    hero.on_flight[2 + (obj.left[HERO] ^ 1)] = 0;
}

void maria_shell_on_ground(void)
{
    hero_act_start(0x28, MARIA_ACTS);
    maria_shell_rests();
    obj.step[HERO] = ON_GROUND;
}

void maria_shell_in_air(void)
{
    on_way_down(false);
    obj.step[HERO] = IN_AIR;
}

/* With which foot does she come down? 3: with none. */
static u8 foot_that_lands(void)
{
    u8 foot;
    hero_feels_ground(MARIA_FEET);
    if (hero_finds_ground(&foot) && hero_lands_there(foot, MARIA_FEET)) return foot;
    for (foot = 0; foot < 3; foot++)
        if (stairs_at(foot)) break;
    return foot;
}

void maria_falls_in_shell(void)
{
    enum { FAST = 6, FASTEST = 7 };
    if (maria_wants_out_of_shell()) {
        maria_leaves_shell();
        return;
    }
    if ((s8)obj.speed_y[HERO] >= 0) {
        u8 foot = foot_that_lands();
        if (foot < 3) {
            obj.y[HERO] -= hero.sunk[foot];
            maria_raises_landing_dust();
            play_sound(obj.speed_y[HERO] < FAST ? 0x4A : 0x30);
            hero_stops();
            maria_shell_on_ground();
            return;
        }
        maria_feels_water();
    }
    add_speed_y(HERO, 0x48);
    if ((s8)obj.speed_y[HERO] >= FASTEST) obj.speed_y_part[HERO] = 0;
    if ((s8)obj.speed_y[HERO] >= FAST) obj.side[SHELL] = 1;  /* it hurts what it hits */
}

/* ---- out ---- */

bool maria_wants_out_of_shell(void)
{
    return game.pressed & II && game.pad & UP;
}

void maria_leaves_shell(void)
{
    maria_shell_bursts();
    safe_for[HERO] = 0x30;
    if (obj.step[HERO] == IN_AIR) maria_falls();
    else maria_jumps();
}

void maria_shell_bursts(void)
{
    object_clear(SHELL);
    hero.subweapon_unloaded = 1;
    obj.kind[SHELL] = SHELL_PIECES;
    play_sound(0x19);
}
