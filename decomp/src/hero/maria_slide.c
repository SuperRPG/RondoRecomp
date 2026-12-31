/* Maria close to the floor: jump while she crouches makes her slide on her belly, or roll with left or right held. Both
 * slow down and end crouching, both can start again before that; under a low ceiling she crawls on instead, and over an
 * edge she falls as she is, to slide on where she lands if down and jump are held. */
#include "hero.h"

enum { SLIDES_ON = 0, CRAWLS };                              /* obj.step in the state SLIDES */

/* A speed for each side: right, left. */
static void speed_from(u16 speeds) { set_speed_x(HERO, nth(speeds, obj.left[HERO])); }

/* The level straight below her middle. */
static u8 level_below(u8 below)
{
    tmp[0] = obj.x[HERO];
    int y = obj.y[HERO] + below;
    return hero_probe_below(y, y >> 8);
}

/* ---- the start ---- */

/* Jump is pressed, and neither a wall nor the side of the screen is close. */
bool maria_may_slide(void)
{
    enum { CLOSE = 0xB095 };                                 /* how far to the side a wall is too close */
    u8 left = obj.left[HERO];
    maria_faces(game.pad);
    bool at_side = obj.left[HERO] ? obj.x[HERO] <= 0x10 : obj.x[HERO] >= 0xF0;
    if (hero_presses_jump() && !at_side && maria_no_wall_ahead(rd(CLOSE + obj.left[HERO]))) return true;
    obj.left[HERO] = left;
    return false;
}

bool maria_no_wall_ahead(u8 across)
{
    tmp[0] = across + obj.x[HERO];
    int y = obj.y[HERO] + 0x10;
    return !(hero_probe_below(y, y >> 8) & WALL);
}

void maria_starts_slide(void)
{
    if (level_below(0x10) & WATER || level_below(8) & WATER) maria_splashes();
    else maria_raises_slide_dust();
    hero_stops();
    speed_from(0xB0FF);
    bool rolls = game.pad & SIDES;
    obj.state[HERO] = rolls ? ROLLS : SLIDES;
    obj.step[HERO] = SLIDES_ON;
    hero_act_start(rolls ? 0x16 : 0x17, MARIA_ACTS);
}

/* ---- on the floor ---- */

/* A roll, and a slide until it ends. */
void maria_rolls(void)
{
    enum { SLOWS_FROM = 5 };                                 /* act_step */
    u8 foot;
    hero_feels_ground(MARIA_FEET);
    if (hero_has_no_ground(MARIA_FEET)) {
        obj.y[HERO]++;
        hero_feels_ground(MARIA_FEET);
        bool lower = !hero_has_no_ground(MARIA_FEET);        /* (even a pixel lower is an edge) */
        if (!lower) {
            obj.y[HERO] -= 2;
            hero_feels_ground(MARIA_FEET);
        }
        if (lower || hero_has_no_ground(MARIA_FEET)) {
            maria_slides_off_edge();
            return;
        }
    }
    maria_comes_up_to_ground();
    if (maria_finds_stairs(&foot)) {
        maria_to_stairs(foot);
        return;
    }
    if (act_step[HERO] >= SLOWS_FROM) {
        if (!maria_holds_down()) {
            maria_ends_slide();
            return;
        }
        maria_slide_slows();
        if (maria_may_slide()) {
            maria_starts_slide();
            return;
        }
    }
    if (hero_act_ended(MARIA_ACTS)) maria_ends_slide();
}

void maria_slides(void)
{
    if (obj.step[HERO] == SLIDES_ON) {
        maria_feels_ceiling();
        maria_rolls();
        if (obj.state[HERO] != CROUCHES || hero.under_ceiling == 0) return;
        hero_act_start(0x18, MARIA_ACTS);
        obj.state[HERO] = SLIDES;
        obj.step[HERO] = CRAWLS;
        return;
    }
    hero_feels_ground(MARIA_FEET);
    if (hero_has_no_ground(MARIA_FEET)) {
        obj.y[HERO]++;
        hero_feels_ground(MARIA_FEET);
        if (hero_has_no_ground(MARIA_FEET)) {
            maria_slides_off_edge();
            return;
        }
    }
    maria_feels_ceiling();
    hero_act_step(MARIA_ACTS);
    if (hero.under_ceiling == 0) {
        maria_ends_slide();
        return;
    }
    hero_stops_x();
    if (game.pad & SIDES) set_speed_x(HERO, nth(0xB21E, !(game.pad & RIGHT)));
}

void maria_slide_slows(void)
{
    enum { SLOWS_BY = 0xB1AB };
    if ((obj.speed_x[HERO] | obj.speed_x_part[HERO]) == 0) return;
    tmp[0] = obj.speed_x[HERO];
    add_speed_x(HERO, nth(SLOWS_BY, obj.left[HERO]));
    bool turns = (obj.speed_x[HERO] ^ tmp[0]) & 0x80;
    if (turns) hero_stops_x();
}

void maria_ends_slide(void)
{
    hero_stops();
    obj.picture[HERO] = 0x1B;
    obj.state[HERO] = CROUCHES;
    obj.step[HERO] = 0;
}

/* ---- over an edge ---- */

void maria_slides_off_edge(void)
{
    speed_from(0xB1B1);
    obj.state[HERO] = ROLLS_OFF;
    obj.step[HERO] = 0;
}

void maria_falls_from_slide(void)
{
    enum { TOO_FAST = 4, FASTEST = 7 };
    u8 foot;
    hero_feels_ground(MARIA_FEET);
    if (hero_finds_ground(&foot) && hero_lands_there(foot, MARIA_FEET)) {
        if (obj.speed_y[HERO] < TOO_FAST && game.pad & I && game.pad & DOWN) {
            obj.y[HERO] -= hero.sunk[foot];
            maria_starts_slide();
        } else {
            maria_lands(foot);
        }
        return;
    }
    if (hero_catches_stairs()) {
        maria_onto_stairs();
        return;
    }
    if (maria_catches_stairs_below()) {
        maria_onto_stairs_below();
        return;
    }
    maria_feels_water();
    add_speed_y(HERO, 0x38);
    if ((s8)obj.speed_y[HERO] >= FASTEST) obj.speed_y_part[HERO] = 0;
    if (hero_presses_jump()) maria_jumps_again();
    else hero_act_step(MARIA_ACTS);
}
