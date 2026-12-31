/* On stairs. They go a step at a time, 8 pixels across and 8 up or down, in one of four states: UP_RIGHT, UP_LEFT,
 * DOWN_RIGHT and DOWN_LEFT. Between two steps they stand still, can turn round, strike, begin an item crash, jump off,
 * or drop with down and jump. This is all of Richter's stairs, what he shares with Maria, and her way down; how they
 * get onto stairs is in to_stairs.c. */
#include "hero.h"

enum { ON_THE_STEP = 0xFF };                                 /* obj.wait: the step is done */

/* which of the four ways, for the tables, which have one entry for each */
static u8 way_on_stairs(void) { return obj.state[HERO] - UP_RIGHT; }

/* ---- both ---- */

/* Exits on stairs ask on which way the hero stands (hero.on_flight). */
void hero_on_no_flight(void)
{
    for (int way = 0; way < 4; way++) hero.on_flight[way] = 0;
}

/* Between two steps. `rests`: the picture going up and going down, and the acts of the next step for both. */
void hero_rests_on_stairs(u16 rests)
{
    u8 down = way_on_stairs() >> 1;
    hero.attack = 0;
    obj.picture[HERO] = rd(rests + down);
    obj.act[HERO] = rd(rests + 2 + down);
    obj.wait[HERO] = ON_THE_STEP;
    obj.step[HERO] = 0;
}

/* Jump, or down and jump, if there is somewhere to drop to. */
bool hero_wants_off_stairs(void)
{
    if (!hero_presses_jump()) return false;
    hero.kept_buttons = 0;
    return !(game.pad & DOWN) || hero_can_drop_off_stairs();
}

/* Is there floor further down on the screen, and are the 8 pixels above it free of stairs? */
bool hero_can_drop_off_stairs(void)
{
    enum { TELL_GROUND = 0x8006 };                           /* level/ground.c */
    if (layers.background == 1) return false;                /* two kinds of rooms that go down: never here, */
    if (layers.background == 0x18) return true;              /* and always here */
    if (obj.y_page[HERO] != 0 || obj.y[HERO] >= 0xB0) return false;
    SET16(arg[0], 24);
    if (!hero_place_below() || call_regs(TELL_GROUND, (Regs){0}).a & SOLID) return false;
    do {
        arg[0] += 8;
        if (arg[0] < 8 || !hero_place_below()) return false;
    } while (!(call_regs(TELL_GROUND, (Regs){0}).a & SOLID));
    SET16(arg[0], PTR(arg[0]) - 8);
    hero_place_below();
    return !(call_regs(TELL_GROUND, (Regs){0}).a & (STAIRS | SOLID));
}

/* The place arg[0] below the hero, in tmp[0] and tmp[2]; false: not on the screen. */
bool hero_place_below(void)
{
    SET16(tmp[0], obj.x[HERO]);
    SET16(tmp[2], AT_Y(HERO) + PTR(arg[0]));
    return tmp[3] == 0;
}

/* The level at a place near them, from a table of pairs, across and down. */
static u8 probe_from_table(u16 places, u8 at)
{
    tmp[0] = obj.x[HERO] + rd(places + at);
    SET16(tmp[2], AT_Y(HERO) + rd(places + 1 + at));
    return hero_probe();
}

/* ---- Richter ---- */

enum { RICHTER_RESTS = 0xB1A6, KNIFE = 5 };
/* Four of each, for the four ways: what of the pad takes him on (with the stairs, across; up or down alone only if I
 * and II haven't been pressed), what turns him round, and how he is after that. */
enum {
    ON_ALONG = 0xB017, ON_ACROSS = 0xB01B, ON_UP_DOWN = 0xB01F,
    BACK_ALONG = 0xB023, BACK_ACROSS = 0xB027, BACK_UP_DOWN = 0xB02B,
    TURNED_ACT = 0xB02F, TURNED_PICTURE = 0xB033, TURNED_LEFT = 0xB037, TURNED_STATE = 0xB03B, STEP_ACTS = 0xB03F,
};

void richter_goes_up_stairs(void)
{
    /* 0 richter_steps_up, 1 richter_strikes_on_stairs, 2 richter_walks_to_stairs, 3 richter_steps_onto_stairs,
     * 4 richter_steps_off_stairs, 5 richter_dagger_crash_on_stairs */
    call_at(nth(0xAF5A, obj.step[HERO]));
}

void richter_goes_down_stairs(void)
{
    /* 0 richter_steps_down, 1 richter_strikes_on_stairs, 2 richter_walks_to_stairs, 3 and 5
     * richter_dagger_crash_on_stairs, 4 richter_steps_off_stairs */
    call_at(nth(0xB1BC, obj.step[HERO]));
}

/* To the place where the stairs begin, a pixel each frame. */
void richter_walks_to_stairs(void)
{
    if (hero_presses_jump()) {
        richter_jumps();
        return;
    }
    if (hero.to_stairs != 0) {
        bool to_left = (s8)hero.to_stairs < 0;
        hero_act_step(RICHTER_ACTS);
        set_speed_x(HERO, to_left ? -0x0100 : 0x0100);
        hero.to_stairs += to_left ? 1 : -1;
        return;
    }
    u8 to_left = way_on_stairs();
    if (obj.state[HERO] >= DOWN_RIGHT) {
        to_left -= 2;
        obj.step[HERO] = 0;
        hero_act_start(8, RICHTER_ACTS);
    } else {
        obj.picture[HERO] = 6;
        obj.wait[HERO] = 6;
        obj.step[HERO]++;
    }
    obj.left[HERO] = rd(0xB1A0 + to_left);
    obj.x_part[HERO] = 0;
    obj.y_part[HERO] = 0;
    hero_stops_x();
}

/* A foot on the lowest step. */
void richter_steps_onto_stairs(void)
{
    if (hero_presses_jump()) {
        richter_jumps();
        return;
    }
    if (--obj.wait[HERO] != 0) return;
    u8 way = way_on_stairs();
    obj.x[HERO] += rd(0xB1A2 + way);
    if (!(game.pad & rd(0xB1A4 + way))) {
        hero_rests_on_stairs(RICHTER_RESTS);
        return;
    }
    hero_act_start(4, RICHTER_ACTS);
    obj.step[HERO] = 0;
}

/* He moves only with the frames where the act goes on to its next picture. */
void richter_goes_a_step(void)
{
    hero_stops();
    game.self = act_step[HERO];
    richter_step_moves(hero_act_ended(RICHTER_ACTS));
}

void richter_step_moves(bool ended)
{
    if (ended || act_step[HERO] == game.self) return;
    u8 way = way_on_stairs() << 1;
    obj.speed_x[HERO] = rd(0xAF8F + way);
    obj.speed_y[HERO] = rd(0xAF90 + way);
}

u8 richter_probe_next_step(u8 at)
{
    return probe_from_table(0xB7B1, at);
}

void richter_steps_up(void)
{
    richter_goes_a_step();
    richter_keeps_buttons();
    if (hero_wants_off_stairs()) {
        richter_leaves_stairs_up();
        return;
    }
    if (obj.wait[HERO] != ON_THE_STEP) return;
    u8 way = way_on_stairs();
    hero.on_flight[way] = 1;
    obj.picture[HERO] = 0x32;
    if (!(richter_probe_next_step(rd(0xB09E + way)) & STAIRS)) {        /* the top */
        obj.step[HERO] = 4;
        obj.picture[HERO] = 7;
        obj.wait[HERO] = 4;
        return;
    }
    if (richter_starts_crash()) {
        richter_forgets_buttons();
        if (game.subweapon == KNIFE) {
            richter_daggers_on_stairs(0x2B);
            return;
        }
        richter_off_stairs_up();
        richter_crash();
    } else if (richter_wants_strike_on_stairs()) {
        richter_starts_strike_on_stairs();
    } else {
        richter_stairs_by_pad();
    }
}

void richter_steps_down(void)
{
    richter_goes_a_step();
    richter_keeps_buttons();
    if (hero_wants_off_stairs()) {
        richter_leaves_stairs_down();
        return;
    }
    if (obj.wait[HERO] != ON_THE_STEP) return;
    u8 to_left = obj.state[HERO] - DOWN_RIGHT;
    obj.picture[HERO] = 0x33;
    hero.on_flight[2 + to_left] = 1;
    if (richter_starts_crash()) {
        richter_forgets_buttons();
        if (game.subweapon == KNIFE) {
            richter_daggers_on_stairs(0x2C);
            return;
        }
        richter_off_stairs_down();
        richter_crash();
    } else if (richter_wants_strike_on_stairs()) {
        richter_starts_strike_on_stairs();
    } else if (richter_probe_next_step(4 + (to_left << 1)) & STAIRS) {
        richter_stairs_by_pad();
    } else {                                                 /* the bottom */
        richter_speed_from(0xA490);
        obj.step[HERO] = 4;
        obj.picture[HERO] = 5;
        obj.wait[HERO] = 2;
    }
}

void richter_steps_off_stairs(void)
{
    if (--obj.wait[HERO] == 0) richter_stands_still();
}

static bool pad_points(u16 along, u16 across, u16 up_down)
{
    u8 way = way_on_stairs(), ways = game.pad & WAYS;
    return ways == rd(along + way) || ways == rd(across + way) || (hero.kept_buttons == 0 && ways == rd(up_down + way));
}

/* On, or round. */
void richter_stairs_by_pad(void)
{
    u8 way = way_on_stairs();
    if (pad_points(ON_ALONG, ON_ACROSS, ON_UP_DOWN)) {
        if (game.pad & (I | II)) return;
        u8 other_foot = (obj.act[HERO] + 1) & 1;
        hero_act_start(other_foot + rd(STEP_ACTS + way), RICHTER_ACTS);
    } else if (pad_points(BACK_ALONG, BACK_ACROSS, BACK_UP_DOWN)) {
        richter_turns_on_stairs(way);
    }
}

/* The pad has to point back for a while. */
void richter_turns_on_stairs(u8 way)
{
    if (hero.turn_wait < 7) {
        hero.turn_wait++;
        return;
    }
    hero.turn_wait = 0;
    obj.act[HERO] = rd(TURNED_ACT + way);
    obj.wait[HERO] = ON_THE_STEP;
    obj.picture[HERO] = rd(TURNED_PICTURE + way);
    obj.left[HERO] = rd(TURNED_LEFT + way);
    obj.state[HERO] = rd(TURNED_STATE + way);
    obj.step[HERO] = 0;
    obj.x_part[HERO] = 0;
    obj.y_part[HERO] = 0;
}

void richter_starts_strike_on_stairs(void)
{
    u8 way = way_on_stairs(), sides = game.pad & SIDES;
    if (sides != 0 && sides != rd(ON_ACROSS + way)) richter_turns_on_stairs(way);
    hero.whip_has_hit = 0;
    hero.kept_buttons = 0;
    hero_stops();
    richter_strike_starts(richter_act_for_stairs_strike());
}

/* With the whip, or how the subweapon is thrown: going up, and going down. */
u8 richter_act_for_stairs_strike(void)
{
    return rd(0xAF4C + (u8)((way_on_stairs() >> 1 << 2) + hero.attack));
}

void richter_strikes_on_stairs(void)
{
    if (act_step[HERO] < 3) richter_turns_before_strike();
    obj.act[HERO] = richter_act_for_stairs_strike();
    if (!hero_act_goes_on(RICHTER_ACTS)) hero_rests_on_stairs(RICHTER_RESTS);
}

/* As long as he only reaches back he can still turn round. */
void richter_turns_before_strike(void)
{
    bool faces_left = obj.left[HERO] != 0;
    if (!(game.pad & (faces_left ? RIGHT : LEFT))) return;
    obj.left[HERO] = !faces_left;
    obj.state[HERO] = rd(TURNED_STATE + way_on_stairs());
}

void richter_dagger_crash_on_stairs(void)
{
    richter_daggers_fly();
}

/* ---- Maria ---- */

void maria_goes_down_stairs(void)
{
    /* 0 maria_steps_down, 1 3 4 maria_stairs_attack_goes_on, 2 maria_walks_to_stairs, 5 maria_crash_works */
    call_at(nth(0xAF40, obj.step[HERO]));
}

u8 maria_probe_next_step(u8 at)
{
    return probe_from_table(0xBADA, at);
}

void maria_steps_down(void)
{
    maria_climbs();
    maria_keeps_buttons();
    if (hero_wants_off_stairs()) {
        maria_jumps_off_stairs();
        return;
    }
    if (obj.wait[HERO] != ON_THE_STEP) return;
    u8 to_left = obj.state[HERO] - DOWN_RIGHT;
    obj.picture[HERO] = 5;
    hero.on_flight[2 + to_left] = 1;
    if (maria_starts_crash()) maria_crash_on_stairs();
    else if (maria_wants_strike_on_stairs()) maria_attacks_on_stairs();
    else if (maria_probe_next_step(4 + (to_left << 1)) & STAIRS) maria_stairs_pad();
    else maria_stands_still();
}

/* The step at the top. */
void maria_steps_off_stairs(void)
{
    if (hero_act_ended(MARIA_ACTS)) maria_stands_still();
}

void maria_jumps_off_stairs(void)
{
    hero_on_no_flight();
    hero.kept_buttons = 0;
    hero.has_turned = 0;
    if (!(game.pad & DOWN)) {
        hero.on_stairs = 0;
        maria_jumps();
    } else if (hero_can_drop_off_stairs()) {
        hero.on_stairs = 0;
        maria_falls();
    }
}
