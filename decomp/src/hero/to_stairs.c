/* Onto stairs, from the ground at their foot or top and out of the air, and Richter's ways off them in the middle. On
 * them hero_stairs.c and maria_stairs.c go on.
 *
 * A flight rises to the right or to the left. To find out which, the code asks for stairs beside the hero: to the right
 * and a step up there are some, or not. */
#include "hero.h"

enum { ACT_WALK = 0 };
enum { WALKS_THERE = 2, STRIKES = 1 };                       /* obj.step, on stairs */
enum { FASTEST_FALL = 7 };
enum { RISES_LEFT = 2 };                                     /* added to the side they face, in tables */

/* Stairs at this place, from the hero's? */
static bool stairs_at(int across, int down)
{
    tmp[0] = obj.x[HERO] + across;
    int at = obj.y[HERO] + down;
    return hero_probe_below(at, at >> 8) & STAIRS;
}

/* ---- from the ground ---- */

/* The foot that has found them, and in tmp[1] whether they go down from here; if up, tmp[0] is how far across in its
 * cell the foot is. Gives the state for them, and in *to how far they have to walk first. */
static u8 way_to_stairs(u8 foot, u16 feet, u8 down_left, u8 down_right, u8 *to)
{
    u8 side = hero_foot(foot, feet, NULL, NULL);
    if (tmp[1] != 0) {
        bool right = stairs_at(side + 8, 0x1E);
        *to = side - hero.cell_x[foot] + (right ? down_right : down_left);
        return right ? DOWN_RIGHT : DOWN_LEFT;
    }
    u8 across = tmp[0];
    bool right = stairs_at(side + 8, 0x0A);
    tmp[0] = across;
    *to = side - across + (right ? -8 : 0x0F);
    return right ? UP_RIGHT : UP_LEFT;
}

static void walks_to_stairs(u8 way, u8 to, u16 acts)
{
    hero.to_stairs = to;
    if (obj.state[HERO] != WALKS) hero_act_start(ACT_WALK, acts);
    obj.step[HERO] = WALKS_THERE;
    obj.state[HERO] = way;
    hero_stops();
}

void richter_to_stairs(u8 foot)
{
    u8 to;
    richter_forgets_buttons();
    hero.turn_wait = 0;
    hero.on_stairs = 1;
    u8 way = way_to_stairs(foot, RICHTER_FEET, 8, -1, &to);
    walks_to_stairs(way, to, RICHTER_ACTS);
}

/* She turns to where she walks, if the stairs go down (Richter may go there backward). */
void maria_to_stairs(u8 foot)
{
    u8 to;
    maria_forgets_buttons();
    hero.turn_wait = 0;
    hero.on_stairs = 1;
    u8 way = way_to_stairs(foot, MARIA_FEET, 0, 7, &to);
    if (way >= DOWN_RIGHT) obj.left[HERO] = (s8)to < 0;
    walks_to_stairs(way, to, MARIA_ACTS);
}

/* ---- out of the air: Richter ---- */

/* what goes with a flight that rises to the right, and to the left: how far to move him to be in the middle of a step,
 * by where in its cell his middle is */
enum { RICHTER_TO_STEP_RIGHT = 0xAE4E, RICHTER_TO_STEP_LEFT = 0xAE56, RICHTER_RESTS = 0xAE42 };

/* The place found is this far down in its cell (tmp[2]). */
void richter_onto_stairs_below(void)
{
    obj.y[HERO] += 8 - tmp[2];
    richter_on_stairs_at_once();
}
void richter_onto_stairs(void)
{
    obj.y[HERO] -= hero.sunk[0];
    richter_on_stairs_at_once();
}

void richter_on_stairs_at_once(void)
{
    if ((hero.backflip & 1) || obj.speed_y[HERO] == FASTEST_FALL) {
        richter_raises_dust();
        play_sound(2);
        scripted_for[HERO] = 6;                              /* a moment without the pad */
        scripted_pad[HERO] = 0;
    }
    hero.backflip = 0;
    hero.on_stairs = 1;
    hero.past_flight = 0;
    hero_stops();
    obj.x_part[HERO] = 0;
    obj.y_part[HERO] = 0;
    if (stairs_at(8, 0x0E)) {
        richter_on_stairs_right();
    } else {
        richter_on_stairs_left(obj.x[HERO]);
    }
}

/* On a step of the flight: a blow goes on there. */
static void richter_on_step(u8 which, u16 to_step)
{
    u8 across = rd(to_step + hero.cell_x[0]);
    if (obj.step[HERO] == STRIKES) {
        obj.x[HERO] += across;
        richter_stairs_striking(which);
        return;
    }
    richter_stairs_place(across);
    hero_stairs_state(which, RICHTER_RESTS);
}

/* The flight rises to the right. At its upper end, facing back down, he lands as on the ground. */
void richter_on_stairs_right(void)
{
    if (hero.past_flight != 0) {
        richter_touches_down();
        return;
    }
    richter_on_step(obj.left[HERO], RICHTER_TO_STEP_RIGHT);
}

/* The flight doesn't rise to the right from here: it rises to the left, or here is the upper end of one or the other.
 * */
void richter_on_stairs_left(u8 x)
{
    tmp[0] = x - 8;
    int at = obj.y[HERO] + 0x0E;
    if (!(hero_probe_below(at, at >> 8) & STAIRS)) {
        hero.past_flight = obj.left[HERO];
        if (stairs_at(-8, 0x1E)) {
            richter_on_stairs_right();
            return;
        }
        if (obj.left[HERO] != 1) {
            richter_touches_down();
            return;
        }
    }
    richter_on_step(obj.left[HERO] + RISES_LEFT, RICHTER_TO_STEP_LEFT);
}

void richter_stairs_place(u8 across)
{
    obj.x[HERO] += across;
    obj.wait[HERO] = 0xFF;                                   /* at rest on the step */
    obj.step[HERO] = 0;
}

/* The blow begun in the air, in the act for these stairs: going up or down, by what he strikes with. */
void richter_stairs_striking(u8 which)
{
    obj.state[HERO] = rd(RICHTER_RESTS + which);
    tmp[0] = (u8)(obj.state[HERO] - UP_RIGHT) >> 1;
    obj.act[HERO] = rd(0xAD0C + (u8)((hero.attack << 1) + tmp[0]));
    hero_act_step(RICHTER_ACTS);
}

/* ---- out of the air: Maria ---- */

/* how far to the middle of a step, across and down, as above; and her rest */
enum { MARIA_TO_STEP_RIGHT = 0xABFF, MARIA_TO_STEP_LEFT = 0xAC0F, MARIA_RESTS = 0xABF3 };

/* As hero_catches_stairs, a little further down. With more than 5 pixels to go she only slows down, and has them soon
 * after. */
bool maria_catches_stairs_below(void)
{
    if (obj.y[HERO] < 0x10) return false;
    u8 shape = hero_stairs_below();
    if (!(shape & FIRM_STAIRS) && !((shape & STAIRS) && (game.pad & UP))) return false;
    if (tmp[2] >= 3) return true;
    set_speed_y(HERO, 0x0300);
    return false;
}

void maria_onto_stairs_below(void)
{
    obj.y[HERO] += 8 - tmp[2];
    maria_on_stairs_at_once();
}
void maria_onto_stairs(void)
{
    obj.y[HERO] -= hero.sunk[0];
    maria_on_stairs_at_once();
}

static void maria_on_step(u8 which, u16 to_step)
{
    u16 across_down = to_step + hero.cell_x[0];
    obj.x[HERO] += rd(across_down);
    u8 down = rd(across_down + 8);
    maria_stairs_height(obj.y[HERO] + down);
    hero_stairs_state(which, MARIA_RESTS);
    if (maria_above_stairs()) obj.y[HERO] -= down;           /* that was a step too high */
}

void maria_on_stairs_at_once(void)
{
    if (obj.speed_y[HERO] == FASTEST_FALL) {
        maria_raises_landing_dust();
        play_sound(2);
    }
    hero.on_stairs = 1;
    hero_stops();
    obj.x_part[HERO] = 0;
    obj.y_part[HERO] = 0;
    bool rises_right = stairs_at(8, 0x0E) || (!stairs_at(-8, 0x0E) && stairs_at(-8, 0x1E));
    if (rises_right) {
        maria_on_step(obj.left[HERO], MARIA_TO_STEP_RIGHT);
    } else {
        maria_on_step(obj.left[HERO] + RISES_LEFT, MARIA_TO_STEP_LEFT);
    }
}

void maria_stairs_height(u8 y)
{
    obj.y[HERO] = y;
    obj.wait[HERO] = 0xFF;
    obj.step[HERO] = 0;
}

/* No stairs at her soles? */
bool maria_above_stairs(void)
{
    return !stairs_at(0, 0x16);
}

/* ---- off them in the middle: Richter ---- */

/* From the way up, and from the way down, he has to step aside a little first, by the side he faces. */
enum { ASIDE_GOING_UP = 0xA5EE, ASIDE_GOING_DOWN = 0xA5F0 };

void richter_off_stairs_by(u8 across)
{
    obj.x[HERO] += across;
    hero.on_stairs = 0;
}
void richter_off_stairs_up(void)
{
    richter_off_stairs_by(rd(ASIDE_GOING_UP + obj.left[HERO]));
}
void richter_off_stairs_down(void)
{
    richter_off_stairs_by(rd(ASIDE_GOING_DOWN + obj.left[HERO]));
}

void richter_jumps_off_stairs(void)
{
    richter_jumps();
    set_speed_y(HERO, -0x0540);
}
void richter_falls_off_stairs(u8 across)
{
    richter_off_stairs_by(across);
    richter_falls();
}

/* I pressed: a jump, or, with DOWN held, a drop, if there is somewhere to come down. */
static void leaves_stairs(u16 aside)
{
    hero_on_no_flight();
    hero.kept_buttons = 0;
    hero.has_turned = 0;
    u8 across = rd(aside + obj.left[HERO]);
    if ((game.pad & DOWN) == 0) {
        richter_off_stairs_by(across);
        richter_jumps_off_stairs();
    } else if (hero_can_drop_off_stairs()) {
        richter_falls_off_stairs(across);
    }
}
void richter_leaves_stairs_up(void)
{
    leaves_stairs(ASIDE_GOING_UP);
}
void richter_leaves_stairs_down(void)
{
    leaves_stairs(ASIDE_GOING_DOWN);
}
