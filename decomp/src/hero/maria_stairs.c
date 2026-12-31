/* Maria on stairs, on the way up, and what she does alike going down (hero_stairs.c has the rest of that). She goes a
 * step at a time; between two of them she can turn around, attack, call for an item crash, jump off, or drop with down
 * and jump. */
#include "hero.h"

/* what she does (obj.act) */
enum { ACT_UP_STAIRS = 0x12, ACT_DOWN_STAIRS, ACT_OFF_STAIRS = 0x15 };
enum { ON_A_STEP = 0, STEPS_OFF = 4 };                       /* obj.step */
enum { STEP_IS_DONE = 0xFF };                                /* obj.wait */
/* Four of each, for UP_RIGHT, UP_LEFT, DOWN_RIGHT and DOWN_LEFT: what of the pad takes her on (with the stairs, across;
 * up or down alone only if I and II haven't been pressed), what turns her around, and how she is after that. */
enum {
    ON_ALONG = 0xADDC, ON_ACROSS = 0xADE0, ON_UP_DOWN = 0xADE4,
    BACK_ALONG = 0xADE8, BACK_ACROSS = 0xADEC, BACK_UP_DOWN = 0xADF0,
    TURNED_ACT = 0xADF4, TURNED_PICTURE = 0xADF8, TURNED_LEFT = 0xADFC, TURNED_STATE = 0xAE00,
};

static u8 way_on_stairs(void)
{
    return obj.state[HERO] - UP_RIGHT;
}

void maria_up_stairs_steps(void)
{
    /* 0 maria_up_stairs, 1 maria_stairs_attack_goes_on, 2 maria_walks_to_stairs, 3 maria_steps_onto_stairs,
       4 maria_steps_off_stairs, 5 maria_crash_works */
    call_at(nth(0xAD20, obj.step[HERO]));
}

/* ---- to their foot, or their top ---- */

/* To the place where the stairs begin, a pixel each frame. */
void maria_walks_to_stairs(void)
{
    if (hero_wants_off_stairs()) {
        maria_jumps();
        return;
    }
    if (hero.to_stairs != 0) {
        bool to_left = (s8)hero.to_stairs < 0;
        hero_act_step(MARIA_ACTS);
        set_speed_x(HERO, to_left ? -0x0100 : 0x0100);
        hero.to_stairs += to_left ? 1 : -1;
        return;
    }
    u8 left = way_on_stairs();
    if (obj.state[HERO] >= DOWN_RIGHT) {
        left -= 2;
        obj.step[HERO] = ON_A_STEP;
        hero_act_start(ACT_DOWN_STAIRS, MARIA_ACTS);
    } else {
        obj.picture[HERO] = 6;
        obj.wait[HERO] = 6;
        obj.step[HERO]++;
    }
    obj.left[HERO] = rd(0xAF27 + left);
    obj.x_part[HERO] = 0;
    obj.y_part[HERO] = 0;
    hero_stops_x();
}

/* A foot on the lowest step. */
void maria_steps_onto_stairs(void)
{
    if (hero_wants_off_stairs()) {
        maria_jumps();
        return;
    }
    if (--obj.wait[HERO] != 0) return;
    if (game.pad & rd(0xAF2B + way_on_stairs())) {
        hero_act_start(ACT_UP_STAIRS, MARIA_ACTS);
        obj.step[HERO] = ON_A_STEP;
    } else {
        hero_rests_on_stairs(0xAF2D);
    }
}

/* ---- on them ---- */

/* She moves only with the frames where the act goes on to its next picture. */
void maria_climbs(void)
{
    hero_stops();
    game.self = act_step[HERO];
    if (hero_act_ended(MARIA_ACTS) || act_step[HERO] == game.self) return;
    u8 way = way_on_stairs() << 1;
    obj.speed_x[HERO] = rd(0xAD5B + way);
    obj.speed_y[HERO] = rd(0xAD5C + way);
    obj.speed_x_part[HERO] = 0;
    obj.speed_y_part[HERO] = 0;
}

void maria_up_stairs(void)
{
    maria_climbs();
    maria_keeps_buttons();
    if (hero_wants_off_stairs()) {
        maria_jumps_off_stairs();
        return;
    }
    if (obj.wait[HERO] != STEP_IS_DONE) return;
    u8 way = way_on_stairs();
    hero.on_flight[way] = 1;
    obj.picture[HERO] = 5;
    if (!(maria_probe_next_step(rd(0xAE64 + way)) & STAIRS)) {           /* the top */
        obj.step[HERO] = STEPS_OFF;
        maria_walk_act();
        maria_walk_speed();
        obj.act[HERO] = ACT_OFF_STAIRS;
    } else if (maria_starts_crash()) {
        maria_crash_on_stairs();
    } else if (maria_wants_strike_on_stairs()) {
        maria_attacks_on_stairs();
    } else {
        maria_stairs_pad();
    }
}

static bool pad_points(u16 along, u16 across, u16 up_down)
{
    u8 way = way_on_stairs(), ways = game.pad & WAYS;
    return ways == rd(along + way) || ways == rd(across + way) || (hero.kept_buttons == 0 && ways == rd(up_down + way));
}

/* On, or around: for that the pad has to point back for a while. */
void maria_stairs_pad(void)
{
    if (pad_points(ON_ALONG, ON_ACROSS, ON_UP_DOWN)) {
        if ((game.pad & (I | II)) == 0) hero_act_start(obj.act[HERO], MARIA_ACTS);
        return;
    }
    if (!pad_points(BACK_ALONG, BACK_ACROSS, BACK_UP_DOWN)) return;
    if (hero.turn_wait < 7) {
        hero.turn_wait++;
        return;
    }
    hero.turn_wait = 0;
    u8 way = way_on_stairs();
    obj.act[HERO] = rd(TURNED_ACT + way);
    obj.wait[HERO] = STEP_IS_DONE;
    obj.picture[HERO] = rd(TURNED_PICTURE + way);
    obj.left[HERO] = rd(TURNED_LEFT + way);
    obj.state[HERO] = rd(TURNED_STATE + way);
    obj.step[HERO] = ON_A_STEP;
    obj.x_part[HERO] = 0;
    obj.y_part[HERO] = 0;
}
