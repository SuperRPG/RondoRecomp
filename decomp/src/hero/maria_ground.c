/* Maria with her feet on the ground: she stands, walks and crouches. (Strikes: maria_attacks.c; the slide and the roll
 * out of a crouch: maria_slide.c.)
 *
 * With UP she holds out a hand. Left alone on level ground she turns to us after some ten seconds. */
#include "hero.h"

/* what she does (obj.act): 1 to 7 are all the same, a second and a half of standing, 8 and 9 the turn */
enum { ACT_WALK = 0, ACT_STAND = 1, ACT_STAND_LAST = 7, ACT_CROUCH = 0x0E, ACT_GET_UP, ACT_ATTACK_LOW = 0x21 };
enum { AT_REST = 0, ATTACKS = 1, GOES_DOWN = 3, GETS_UP = 4 };           /* obj.step, standing (0, 1) or crouching */
enum { WALK_SPEED = 0xA6C4 };                                /* to the right, to the left */
enum { DOUBLE_SLOT = 0x0F };

/* ---- what puts an end to anything she does here ---- */

static bool ground_is_gone(void)
{
    hero_feels_ground(MARIA_FEET);
    if (!hero_has_no_ground(MARIA_FEET)) return false;
    maria_falls();
    return true;
}

static bool jumps(void)
{
    if (!hero_presses_jump()) return false;
    maria_jumps();
    return true;
}

static bool crashes(void)
{
    if (!maria_starts_crash()) return false;
    maria_crash_on_ground();
    return true;
}

/* On her feet: that, or an attack. (r_x is what the original leaves in a register; nobody means to read it.) */
bool maria_does_else(u8 *r_x)
{
    u8 x = LEFTOVER(x);
    bool does = true;
    if (!ground_is_gone() && !jumps()) {
        maria_comes_up_to_ground();
        if (crashes()) {
            x = hero.crash;
        } else if (!maria_wants_strike(&x)) {
            does = false;
        } else if ((s8)hero.attack < 0) {
            maria_fist_starts();
            x = DOUBLE_SLOT;
        } else if (hero.attack != 0) {
            maria_attack_standing();
            maria_sends_animal();
        } else if (maria_attacks()) {
            maria_attack_standing();
        }
    }
    if (r_x) *r_x = x;
    return does;
}

/* On her knees, or on the way there. */
bool maria_does_else_crouched(void)
{
    if (ground_is_gone()) return true;
    maria_comes_up_to_ground();
    if (crashes()) return true;
    if (!maria_wants_strike(NULL)) return false;
    if (maria_attacks()) {
        obj.step[HERO] = ATTACKS;
        hero_act_start(ACT_ATTACK_LOW, MARIA_ACTS);
    }
    return true;
}

static bool takes_stairs_or_crouches(void)
{
    u8 foot;
    if (maria_finds_stairs(&foot)) {
        maria_to_stairs(foot);
        return true;
    }
    if (!maria_holds_down()) return false;
    maria_crouches();
    return true;
}

/* What was pressed too early doesn't count any more. */
void maria_forgets_buttons(void)
{
    hero.kept_select = 0;
    hero.kept_buttons = 0;
}

/* ---- standing ---- */

void maria_stands_still(void)
{
    hero.on_stairs = 0;
    obj.state[HERO] = STANDS;
    obj.step[HERO] = AT_REST;
    hero_act_start(ACT_STAND, MARIA_ACTS);
    hero_stops();
}

void maria_stands(void)
{
    /* 0 maria_waits, 1 maria_stands_attacking, 2 maria_crash_works */
    call_at(nth(0xA5E7, obj.step[HERO]));
}

void maria_waits(void)
{
    if (maria_does_else(NULL) || takes_stairs_or_crouches()) return;
    if (obj.step[HERO] != ATTACKS) {
        if (game.pressed & UP) {
            obj.act[HERO] = ACT_STAND_LAST;
            maria_reaches_out(ACT_STAND_LAST);
            return;
        }
        if (obj.state[HERO] != STANDS && hero.in_scene != 0) {
            obj.picture[HERO] = 1;                           /* (never: this is what she does when she stands) */
        } else if (hero_act_ended(MARIA_ACTS)) {
            bool level = !(game.hero_flags & ON_OBJECT) && (hero.ground[0] & hero.ground[1] & hero.ground[2] & SOLID);
            if (level) obj.act[HERO]++;
            hero_act_start(level ? obj.act[HERO] : ACT_STAND_LAST, MARIA_ACTS);
        }
    }
    maria_may_walk();
}

/* The picture for it is past the end of the act, two steps on. */
void maria_reaches_out(u8 act)
{
    hero_act_start(act, MARIA_ACTS);
    act_step[HERO] = 9;
    obj.wait[HERO] = 0x20;
    hero_act_step(MARIA_ACTS);
    maria_may_walk();
}

/* ---- walking ---- */

void maria_may_walk(void)
{
    if ((game.pad & SIDES) == 0) return;
    maria_forgets_buttons();
    obj.left[HERO] = !(game.pad & RIGHT);
    if (game.pad & I) return;
    obj.state[HERO] = WALKS;
    obj.step[HERO] = AT_REST;
    maria_walk_act();
}

void maria_walk_act(void)
{
    hero_act_start(ACT_WALK, MARIA_ACTS);
}

void maria_walk_speed(void)
{
    set_speed_x(HERO, nth(WALK_SPEED, obj.left[HERO]));
}

/* The doves fly without her stopping. */
void maria_walks(void)
{
    hero_feels_ground(MARIA_FEET);
    if (!hero_finds_ground(NULL)) {
        obj.y[HERO]++;                                       /* a pixel lower, on the way down a slope */
        hero_feels_ground(MARIA_FEET);
        if (!hero_finds_ground(NULL)) {
            maria_falls();
            return;
        }
    }
    if (jumps()) return;
    maria_comes_up_to_ground();
    if (crashes()) return;
    if (maria_wants_strike(NULL)) {
        maria_attacks();
        return;
    }
    if (takes_stairs_or_crouches()) return;
    hero_act_step(MARIA_ACTS);
    if (game.pad & (obj.left[HERO] != 0 ? LEFT : RIGHT)) {
        maria_walk_speed();
    } else {
        maria_stands_still();
    }
}

/* ---- crouching ---- */

void maria_crouches(void)
{
    maria_forgets_buttons();
    obj.state[HERO] = CROUCHES;
    obj.step[HERO] = GOES_DOWN;
    hero_act_start(ACT_CROUCH, MARIA_ACTS);
    hero_stops();
}

void maria_crouch_steps(void)
{
    /* 0 maria_stays_crouched, 1 maria_attacks_crouched, 2 nothing, 3 maria_goes_down, 4 maria_gets_up */
    call_at(nth(0xA8A2, obj.step[HERO]));
}

void maria_goes_down(void)
{
    maria_forgets_buttons();
    if (maria_does_else_crouched()) return;
    if (maria_may_slide()) {
        maria_starts_slide();
        return;
    }
    if (hero_act_goes_on(MARIA_ACTS)) return;
    obj.step[HERO] = AT_REST;
}

void maria_stays_crouched(void)
{
    if (maria_does_else_crouched()) return;
    if (!maria_stays_down()) {
        hero_act_start(ACT_GET_UP, MARIA_ACTS);
        obj.step[HERO] = GETS_UP;
    } else if (maria_may_slide()) {
        maria_starts_slide();
    } else {
        maria_faces(game.pressed);
    }
}

/* To the side of the pad, if it is one. */
void maria_faces(u8 pad)
{
    u8 side = pad & SIDES;
    if (side == RIGHT) obj.left[HERO] = 0;
    if (side == LEFT) obj.left[HERO] = 1;
}

void maria_gets_up(void)
{
    if (maria_does_else(NULL) || hero_act_goes_on(MARIA_ACTS)) return;
    maria_stands_still();
}
