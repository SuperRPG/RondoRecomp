/* Maria's cat, a subweapon. It leaps from her arms and runs along the ground, jumping where the ground ends or a wall
 * stands in its way, hopping up stairs, swimming in water. What it runs into is hurt and throws it back, and so does
 * a wall it jumps against; the third time it falls out of the picture. */
#include "crashes.h"

enum { LEAPS = 1, RUNS, THROWN_BACK, GIVES_UP, SWIMS, HOPS_UP };       /* states */
enum { LEAP_ACT = 0, RUN_ACT = 4, JUMP_ACT = 5, SWIM_ACT = 0x0A };
enum { LEAP_PICTURE = 0x0B, THROWN_PICTURE };
enum { RIVER_ENDS = 0x0E };                                  /* the camera's page there, on the river to the falls */

#define cat_lives obj.timer

u8 cat_works(void)
{
    /* 0 cat_starts, 1 cat_leaps, 2 cat_runs, 3 and 4 cat_bounces, 5 cat_swims, 6 cat_leaps */
    return run_state(0xC951);
}

static void cat_speed(u8 x, u8 which)
{
    speed_x_nth(which, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
}

void cat_starts(void)
{
    u8 x = game.self;
    maria_weapon_faces(x);
    put_at_hero(x, 2, -2);
    set_box(x, 12, 5);
    cat_speed(x, 1);
    set_pull(x, 0x24);
    strikes_as(x, AS_ANIMAL);
    cat_lives[x] = 3;
    maria_weapon_starts(LEAP_ACT, x);
    obj.picture[x] = LEAP_PICTURE;
}

/* ---- in the air ---- */

void cat_leaps(void)
{
    u8 x = game.self;
    if (cat_has_hit(x)) {
        cat_bounces_off(x);
        return;
    }
    maria_weapon_moves(x);
    weapon_falls(x);
    if (obj.act[x] != LEAP_ACT) weapon_act_step(x, MARIA_WEAPON_ACTS);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    if (obj.y_page[x] == 0 && (s8)obj.speed_y[x] >= 0) {
        u8 ground = weapon_ground_below(8, x, NULL);
        if (ground & FIRM_STAIRS) {
            cat_hops_up_stairs(x);
            return;
        }
        if (ground != 0 && weapon_in_free_cell(0, x)) {
            cat_lands(x);
            return;
        }
    }
    if (weapon_ground_below(0, x, NULL) & FIRM_STAIRS) {
        cat_hops_up_stairs(x);
    } else if (weapon_feels_at(0, x, 8) & WATER) {
        cat_falls_in_water(x);
    } else if (weapon_no_wall(rd(0xCA6D + obj.left[x]), x, 0)) {
        cat_looks_for_stairs(x);
    } else {
        cat_lives[x]--;
        cat_bounces_off(x);
    }
}

void cat_lands(u8 x)
{
    weapon_ground_below(8, x, NULL);
    obj.y[x] -= tmp[2];
    weapon_stops_y(x);
    obj.y_part[x] = 0;
    maria_weapon_starts(RUN_ACT, x);
    obj.state[x] = RUNS;
}

/* Only around the top of its leap. */
void cat_looks_for_stairs(u8 x)
{
    if (obj.speed_y[x] != 0xFF) return;
    if ((weapon_ground_below(8, x, NULL) & FIRM_STAIRS) || (weapon_ground_below(0, x, NULL) & FIRM_STAIRS))
        cat_hops_up_stairs(x);
}

/* From step to step. */
void cat_hops_up_stairs(u8 x)
{
    speed_y_nth(3, x, MARIA_SPEEDS_Y);
    cat_speed(x, 0x0A);
    if (obj.state[x] != HOPS_UP) maria_weapon_starts(RUN_ACT, x);
    obj.state[x] = HOPS_UP;
}

void cat_jumps(u8 x)
{
    speed_y_nth(3, x, MARIA_SPEEDS_Y);
    maria_weapon_starts(JUMP_ACT, x);
    obj.state[x] = LEAPS;
}

/* ---- on the ground ---- */

void cat_runs(void)
{
    u8 x = game.self;
    if (outside_by(x, 0x10)) {
        object_clear(x);
        return;
    }
    if (cat_has_hit(x)) {
        cat_bounces_off(x);
        return;
    }
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    maria_weapon_moves(x);
    SET16(tmp[6], 8);
    SET16(tmp[4], 0);
    if (weapon_probes(x, NULL, NULL) & SLOPE) {
        obj.y[x] -= tmp[2];
        return;
    }
    bool ground_ends = weapon_ground_at(rd(0xCAD6 + obj.left[x]), x, 8, NULL) == 0;
    if (ground_ends || !weapon_no_wall(rd(0xCAD4 + obj.left[x]), x, 2)) cat_jumps(x);
    else if (weapon_ground_at(0, x, 8, NULL) & SOFT) speed_y_nth(0x0E, x, MARIA_SPEEDS_Y);
}

/* ---- thrown back ---- */

/* It has run into an enemy that is still alive. */
bool cat_has_hit(u8 x)
{
    u8 what = obj.hit[x];
    bool enemy = what >= WEAPONS_END && obj.side[what] == AN_ENEMY && (s8)obj.life[what] >= 0;
    obj.hit[x] = 0;
    if (enemy) {
        obj.side[x] = 0;
        cat_lives[x]--;
    } else {
        weapon_hit[x] = 0;
    }
    return enemy;
}

void cat_bounces_off(u8 x)
{
    if (cat_lives[x] == 0) cat_gives_up(x);
    else cat_thrown_back(THROWN_BACK, x);
}

void cat_gives_up(u8 x)
{
    cat_thrown_back(GIVES_UP, x);
}

void cat_thrown_back(u8 state, u8 x)
{
    obj.state[x] = state;
    speed_y_nth(3, x, MARIA_SPEEDS_Y);
    cat_speed(x, 2);
    obj.picture[x] = THROWN_PICTURE;
}

/* Where it comes down it runs on, unless it has given up: then it falls through everything.
 * (On stairs or in water it isn't told to strike again: a cat thrown back there is harmless from then on.) */
void cat_bounces(void)
{
    u8 x = game.self;
    maria_weapon_moves(x);
    weapon_falls(x);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    if (obj.y_page[x] == 0 && obj.state[x] != GIVES_UP && (s8)obj.speed_y[x] >= 0) {
        u8 ground = weapon_ground_below(8, x, NULL);
        if (ground & FIRM_STAIRS) {
            cat_hops_up_stairs(x);
            return;
        }
        if (ground == 0 && (weapon_feels_at(0, x, 8) & WATER)) {
            cat_falls_in_water(x);
            return;
        }
        if (ground != 0 && weapon_in_free_cell(0, x)) {
            cat_lands(x);
            cat_speed(x, 1);
            obj.state[x] = RUNS;
            obj.side[x] = 1;
            return;
        }
    }
    cat_looks_for_stairs(x);
}

/* ---- in the water ---- */

void cat_falls_in_water(u8 x)
{
    obj.y[x] += 6 - tmp[2];
    weapon_stops_y(x);
    cat_speed(x, 6);
    obj.state[x] = SWIMS;
    weapon_act_start(SWIM_ACT, x, MARIA_WEAPON_ACTS);
}

/* Until it can jump out onto a bank. */
void cat_swims(void)
{
    u8 x = game.self;
    if (outside_by(x, 0x10)) {
        object_clear(x);
        return;
    }
    if (cat_has_hit(x)) {
        cat_bounces_off(x);
        return;
    }
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    if (layers.background == WATERFALL) cat_drifts(x);
    maria_weapon_moves(x);
    if (weapon_no_wall(rd(0xCBDD + obj.left[x]), x, 2)) return;
    obj.y[x] -= 6;
    cat_jumps(x);
    cat_speed(x, 7);
    speed_y_nth(0, x, MARIA_SPEEDS_Y);
}

/* Down the river, and over the edge at its end. */
void cat_drifts(u8 x)
{
    if (layers.x_page[0] == 0) return;
    if (layers.x_page[0] == RIVER_ENDS && obj.x[x] >= 0x58) {
        set_speed_y(x, 0x0480);
        return;
    }
    set_speed_y(x, 0x0080);
    weapon_scrolls(x);
}
