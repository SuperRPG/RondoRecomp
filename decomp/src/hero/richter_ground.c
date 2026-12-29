/* Richter with his feet on the ground: he stands, walks, crouches, and strikes with the whip or throws from there.
 *
 * With II held after a strike he doesn't turn around: he walks backward, or forward with his guard up. A strike that
 * has begun standing goes on when he crouches in its first steps, and the other way around, and lets him turn at its
 * very start. */
#include "../weapons/weapons.h"

/* what he does (obj.act) */
enum {
    ACT_WALK = 0, ACT_STAND = 1, ACT_WHIP = 3, ACT_WHIP_LOW = 6, ACT_CROUCH = 0x0C, ACT_GET_UP,
    ACT_WALK_GUARDED = 0x32
};
enum { AT_REST = 0, STRIKES = 1, GOES_DOWN = 3, GETS_UP = 4 };           /* obj.step, standing (0, 1) or crouching */
enum { PICTURE_CROUCHED = 0x0E, PICTURE_FIST_UP = 0x47 };
enum { WALK_SPEED = 0xA490, GUARDED_SPEED = 0xA4A6 };        /* to the right, to the left */
enum { TURNS_UNTIL = 3, BENDS_UNTIL = 6 };                   /* steps of a strike */

/* ---- what puts an end to anything he does here ---- */

static bool ground_is_gone(void)
{
    hero_feels_ground(RICHTER_FEET);
    if (!hero_has_no_ground(RICHTER_FEET)) return false;
    richter_falls();
    return true;
}

static bool jumps(void)
{
    if (!hero_presses_jump()) return false;
    richter_jumps();
    return true;
}

static bool crashes_or_strikes(void (*strikes)(void))
{
    if (richter_starts_crash()) {
        richter_crash();
        return true;
    }
    if (richter_wants_strike()) {
        strikes();
        return true;
    }
    return false;
}

/* On his feet: that, stairs, or crouching. */
static bool goes_over_to_else(void)
{
    u8 foot;
    if (crashes_or_strikes(richter_strikes)) return true;
    if (richter_finds_stairs(&foot)) {
        richter_to_stairs(foot);
        return true;
    }
    if (!richter_holds_down()) return false;
    richter_crouches();
    return true;
}

/* On his knees, or on the way there or back. */
static bool leaves_crouch(void (*strikes)(void))
{
    if (ground_is_gone()) return true;
    richter_comes_up_to_ground();
    return jumps() || crashes_or_strikes(strikes);
}

/* What was pressed too early doesn't count any more. */
void richter_forgets_buttons(void)
{
    hero.kept_select = 0;
    hero.kept_buttons = 0;
    hero.not_read = 0;                                              /* (nobody reads it) */
}

/* ---- standing ---- */

void richter_stands_still(void)
{
    hero.on_stairs = 0;
    hero.attack = 0;
    obj.state[HERO] = STANDS;
    obj.step[HERO] = AT_REST;
    hero_act_start(ACT_STAND, RICHTER_ACTS);
    hero_stops();
}

void richter_stands(void)
{
    /* 0 richter_waits, 1 richter_strikes_on, 2 richter_throws_daggers */
    call_at(nth(0xA3DB, obj.step[HERO]));
}

void richter_waits(void)
{
    if (ground_is_gone() || jumps()) return;
    richter_comes_up_to_ground();
    richter_takes_orders();
}

void richter_takes_orders(void)
{
    if (goes_over_to_else()) return;
    if ((game.pad & UP) || hero.in_scene != 0) {
        obj.picture[HERO] = PICTURE_FIST_UP;
    } else {
        hero_act_step(RICHTER_ACTS);
    }
    if ((game.pad & SIDES) == 0) return;
    richter_forgets_buttons();
    if (!(game.pad & II)) obj.left[HERO] = !(game.pad & RIGHT);
    if (game.pad & I) return;
    obj.state[HERO] = WALKS;
    obj.step[HERO] = AT_REST;
    hero_act_start(game.pad & II ? ACT_WALK_GUARDED : ACT_WALK, RICHTER_ACTS);
}

/* ---- walking ---- */

/* The speed for the side he faces, from a table. */
void richter_speed_from(u16 speeds)
{
    set_speed_x(HERO, nth(speeds, obj.left[HERO]));
}

void richter_walks(void)
{
    hero_feels_ground(RICHTER_FEET);
    if (!hero_finds_ground(NULL)) {
        obj.y[HERO]++;                                       /* a pixel lower, on the way down a slope */
        hero_feels_ground(RICHTER_FEET);
        if (!hero_finds_ground(NULL)) {
            richter_falls();
            return;
        }
    }
    if (jumps()) return;
    richter_comes_up_to_ground();
    if (goes_over_to_else()) return;
    hero_act_step(RICHTER_ACTS);
    bool left = obj.left[HERO] != 0;
    if (game.pad & (left ? LEFT : RIGHT)) {
        obj.act[HERO] = ACT_WALK;
        richter_speed_from(WALK_SPEED);
    } else if ((game.pad & II) && (game.pad & (left ? RIGHT : LEFT))) {
        obj.act[HERO] = ACT_WALK_GUARDED;
        richter_speed_from(GUARDED_SPEED);
    } else {
        richter_stands_still();
    }
}

/* ---- the whip and what he throws ---- */

void richter_strikes(void)
{
    richter_forgets_buttons();
    hero.whip_has_hit = 0;
    richter_faces_pad();
    obj.state[HERO] = STANDS;
    hero_stops();
    richter_strike_starts(rd(0xA51D + hero.attack));
}

/* The whip has its slot; up to three subweapons fly at a time. */
void richter_strike_starts(u8 act)
{
    hero_act_start(act, RICHTER_ACTS);
    obj.step[HERO] = STRIKES;
    guest_speaks(SAYS_NOTHING);
    if (hero.attack == 0) {
        richter_whip_clear();
        obj.kind[WHIP_SLOT] = 1;
        play_sound(3);
        return;
    }
    u8 what = game.subweapon;
    u8 slot = obj.kind[SUBWEAPONS] == 0 ? SUBWEAPONS : obj.kind[SUBWEAPONS + 3] == 0 ? SUBWEAPONS + 3 : SUBWEAPONS + 6;
    object_clear(slot);
    obj.kind[slot] = what;
}

void richter_whip_clear(void)
{
    object_clear(WHIP_SLOT);
}

void richter_turns_on_press(void)
{
    if (game.pressed & (obj.left[HERO] != 0 ? RIGHT : LEFT)) obj.left[HERO] = obj.left[HERO] == 0;
}

void richter_strikes_on(void)
{
    hero_feels_ground(RICHTER_FEET);
    if (hero_has_no_ground(RICHTER_FEET)) {
        richter_falls_striking();
        return;
    }
    richter_comes_up_to_ground();
    if (act_step[HERO] < TURNS_UNTIL) richter_turns_on_press();
    if (hero.attack == 0 && obj.kind[WHIP_SLOT] == 1 && act_step[HERO] < BENDS_UNTIL && richter_holds_down()) {
        obj.act[HERO] = ACT_WHIP_LOW;
        hero_act_step(RICHTER_ACTS);
        obj.state[HERO] = CROUCHES;
        return;
    }
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    richter_stands_still();
}

/* ---- crouching ---- */

void richter_crouches(void)
{
    richter_forgets_buttons();
    obj.state[HERO] = CROUCHES;
    obj.step[HERO] = GOES_DOWN;
    hero_act_start(ACT_CROUCH, RICHTER_ACTS);
    hero_stops();
}

void richter_crouch_steps(void)
{
    /* 0 richter_stays_crouched, 1 richter_strikes_on_crouched, 2 nothing, 3 richter_goes_down, 4 richter_gets_up */
    call_at(nth(0xA864, obj.step[HERO]));
}

void richter_goes_down(void)
{
    richter_forgets_buttons();
    if (leaves_crouch(richter_strikes_crouched) || hero_act_goes_on(RICHTER_ACTS)) return;
    obj.step[HERO] = AT_REST;
}

void richter_stays_crouched(void)
{
    if (leaves_crouch(richter_strikes_crouched)) return;
    if (!richter_holds_down()) {
        hero_act_start(ACT_GET_UP, RICHTER_ACTS);
        obj.step[HERO] = GETS_UP;
        return;
    }
    u8 side = game.pressed & SIDES;
    if (side == RIGHT) obj.left[HERO] = 0;
    if (side == LEFT) obj.left[HERO] = 1;
}

void richter_gets_up(void)
{
    if (leaves_crouch(richter_strikes) || hero_act_goes_on(RICHTER_ACTS)) return;
    richter_stands_still();
}

void richter_strikes_crouched(void)
{
    richter_forgets_buttons();
    hero.whip_has_hit = 0;
    richter_faces_pad();
    hero_stops();
    richter_strike_starts(ACT_WHIP_LOW);
}

void richter_strikes_on_crouched(void)
{
    hero_feels_ground(RICHTER_FEET);
    if (hero_has_no_ground(RICHTER_FEET)) {
        richter_falls_striking();
        return;
    }
    richter_comes_up_to_ground();
    if (act_step[HERO] < TURNS_UNTIL) richter_turns_on_press();
    if (act_step[HERO] < BENDS_UNTIL && !richter_holds_down()) {
        obj.state[HERO] = STANDS;
        obj.act[HERO] = ACT_WHIP;
        hero_act_step(RICHTER_ACTS);
        return;
    }
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    obj.picture[HERO] = PICTURE_CROUCHED;
    obj.step[HERO] = AT_REST;
}
