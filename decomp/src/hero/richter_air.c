/* Richter in the air: jumps, falls, and how he comes down.
 *
 * Off the ground he can turn around once; from a jump straight up that sends him slowly to that side. A second press of
 * I at the start of a jump that doesn't go forward is his backflip. A blow begun in the air goes on when he lands. From
 * high up, or out of the backflip, he goes down on his knees. */
#include "../weapons/weapons.h"

/* what he does (obj.act) */
enum { ACT_JUMP = 2, ACT_WHIP_LOW = 6, ACT_LAND = 7, ACT_JUMP_UP = 0x0A, ACT_FALL = 0x10, ACT_BACKFLIP = 0x31 };
enum { STRIKES = 1 };                                        /* obj.step */
enum { PICTURE_FALLS = 0x12 };
enum { JUMP_SPEED = 0xA4AA, BACKFLIP_SPEED = 0xA6C1, TURNED_SPEED = 0xAB85, FALL_DRIFT = 0xAA0D };     /* right, left */
enum { STRIKES_IN_AIR = 0xAC81, STRIKES_LANDED = 0xAD08 };   /* acts, by hero.attack */
enum { FASTEST_FALL = 7 };
enum { FLIPS = 1, NO_FLIP = 0x80 };                          /* hero.backflip */
enum { FLAMES = 1 };                                         /* in the slots for what surrounds him */

/* ---- up ---- */

void richter_leaps(void)
{
    hero.backflip = 0;
    hero_stops();
    set_speed_y(HERO, -0x04B0);
    hero_off_the_ground();
}

static void leaves_the_ground(void)
{
    hero.on_stairs = 0;
    hero.kept_buttons = 0;
    hero.has_turned = 0;
    obj.state[HERO] = JUMPS;
    obj.step[HERO] = 0;
    richter_leaps();
}

/* Forward, straight up, or backward, where he faces the same side still. */
void richter_jumps(void)
{
    leaves_the_ground();
    if ((game.pad & SIDES) == 0) {
        hero_act_start(ACT_JUMP_UP, RICHTER_ACTS);
        return;
    }
    u8 left = !(game.pad & RIGHT);
    set_speed_x(HERO, nth(JUMP_SPEED, left));
    if (left == obj.left[HERO]) {
        hero_act_start(ACT_JUMP, RICHTER_ACTS);
        hero.backflip = NO_FLIP;
    } else {
        hero_act_start(ACT_JUMP_UP, RICHTER_ACTS);
    }
}

/* Early in a jump, straight up or backward. */
static bool may_flip(u8 x)
{
    if (hero.backflip != 0) return false;
    u8 across = obj.speed_x[HERO];
    if (across != 0 && (across >> 2 & 1) == (obj.left[HERO] & 1)) return false;
    return act_step[HERO] == 1 || (act_step[HERO] == 0 && obj.wait[x] < 8);
}

/* ---- down ---- */

/* One frame of falling: faster by pull. */
static void falls(u8 pull)
{
    add_speed_y(HERO, pull);
    if ((s8)obj.speed_y[HERO] >= FASTEST_FALL) obj.speed_y_part[HERO] = 0;
}
void richter_gravity(void)
{
    falls(0x38);
}

static bool finds_ground(void)
{
    u8 foot;
    hero_feels_ground(RICHTER_FEET);
    if (!hero_finds_ground(&foot) || !hero_lands_there(foot, RICHTER_FEET)) return false;
    richter_lands(foot);
    return true;
}

static bool finds_stairs(void)
{
    if (hero_catches_stairs()) {
        richter_onto_stairs();
        return true;
    }
    if (!richter_catches_stairs_below()) return false;
    richter_onto_stairs_below();
    return true;
}

/* The same as hero_catches_stairs, for stairs a little further down. */
bool richter_catches_stairs_below(void)
{
    if (obj.y[HERO] < 0x10) return false;
    u8 shape = hero_stairs_below();
    return (shape & FIRM_STAIRS) || ((shape & STAIRS) && (game.pad & UP));
}

/* Into water: a splash, which puts out the flames on him. */
void richter_splashes(void)
{
    if (((hero.ground[0] | hero.ground[1] | hero.ground[2]) & WATER) == 0) return;
    play_sound(0x23);
    for (u8 x = EFFECTS + 1; x != 0; x--) {
        if (obj.kind[x] != FLAMES) continue;
        object_clear(x);
        hero_colors_change(COLORS_FLASH);
        x = 7;                                               /* (and so on to the weapons, where 1 is the whip) */
    }
    u8 page = obj.y_page[HERO], y = obj.y[HERO];
    add_y(HERO, 0x10);
    hero_splash_drops(0, HERO);
    obj.y_page[HERO] = page;
    obj.y[HERO] = y;
}

/* ---- jumping ---- */

void richter_jump_steps(void)
{
    /* 0 richter_jumping, 1 richter_jump_striking, 2 richter_crash_rises, 3 richter_crash_hangs */
    u8 n = hero_step_offset();
    call_at_x(rd16(0xABC3 + n), n);
}

/* (x is 0 here, the hero's slot, being the step's place in the table) */
void richter_jumping(u8 x)
{
    if (may_flip(x) && (game.pressed & I)) {
        leaves_the_ground();
        hero_act_start(ACT_BACKFLIP, RICHTER_ACTS);
        richter_speed_from(BACKFLIP_SPEED);
        set_speed_y(HERO, -0x0240);
        hero.backflip = FLIPS;
        return;
    }
    if (hero.has_turned == 0) richter_turns_in_air();
    if ((s8)obj.speed_y[HERO] >= 0) {
        if (finds_ground() || finds_stairs()) return;
        richter_splashes();
    }
    richter_gravity();
    hero_act_step(RICHTER_ACTS);
    hero_keeps_select();
    if (richter_wants_strike()) richter_strikes_in_air();
}

void richter_jump_striking(void)
{
    if (hero.has_turned == 0 && act_step[HERO] < 3) richter_turns_in_air();
    if ((s8)obj.speed_y[HERO] >= 0) {
        if (finds_ground() || finds_stairs()) return;
        richter_splashes();
    }
    richter_gravity();
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    obj.picture[HERO] = PICTURE_FALLS;
    obj.step[HERO] = 0;
}

void richter_strikes_in_air(void)
{
    richter_forgets_buttons();
    richter_strike_starts(rd(STRIKES_IN_AIR + hero.attack));
}

/* From standing still in the air the pad sends him to a side, slowly. On his way somewhere he just turns around; with I
 * held he goes back, too. */
void richter_turns_in_air(void)
{
    bool left = obj.left[HERO] != 0;
    bool forward = game.pad & (left ? LEFT : RIGHT), back = game.pad & (left ? RIGHT : LEFT);
    if ((obj.speed_x[HERO] | obj.speed_x_part[HERO]) == 0) {
        if (!forward) {
            if (!back) return;
            hero.has_turned++;
            obj.left[HERO] = !left;
        }
    } else {
        bool goes_left = (s8)obj.speed_x[HERO] < 0;
        if (goes_left != left || !back) return;
        obj.left[HERO] = !left;
        hero.has_turned++;
        if (!(game.pad & I)) return;
    }
    if (obj.step[HERO] != STRIKES) richter_speed_from(TURNED_SPEED);
}

/* ---- falling ---- */

static void falls_off(void)
{
    set_speed_y(HERO, 0x0300);
    obj.timer[HERO] = 4;
    hero_stops_x();
}

void richter_falls(void)
{
    obj.state[HERO] = FALLS;
    obj.step[HERO] = 0;
    hero_act_start(ACT_FALL, RICHTER_ACTS);
    falls_off();
    richter_forgets_buttons();
}

/* The strike goes on, if it isn't at its end. */
void richter_falls_striking(void)
{
    richter_forgets_buttons();
    obj.act[HERO] = rd(STRIKES_IN_AIR + hero.attack);
    if (hero_act_ended(RICHTER_ACTS)) {
        richter_falls();
        return;
    }
    obj.state[HERO] = FALLS;
    obj.step[HERO] = STRIKES;
    falls_off();
}

void richter_falling(void)
{
    if (finds_ground()) return;
    if (obj.timer[HERO] != 0 && --obj.timer[HERO] == 0) richter_speed_from(FALL_DRIFT);     /* at first straight down */
    richter_splashes();
    if (finds_stairs()) return;
    falls(0x48);
    if (obj.step[HERO] == 0) {
        hero_keeps_select();
        if (richter_wants_strike()) richter_strikes_in_air();
        return;
    }
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    obj.picture[HERO] = PICTURE_FALLS;
    obj.step[HERO] = 0;
    hero.attack = 0;
}

/* ---- landing ---- */

void richter_lands(u8 foot)
{
    richter_comes_up_by(foot);
    hero.whip_has_hit = 0;
    richter_touches_down();
}

/* What he throws goes on with his feet on the ground. */
static void strike_goes_on(void)
{
    richter_forgets_buttons();
    hero.backflip = 0;
    obj.state[HERO] = STANDS;
    obj.act[HERO] = rd(STRIKES_LANDED + hero.attack);
    if (hero_act_ended(RICHTER_ACTS)) {
        richter_stands_still();
    } else {
        hero_stops();
    }
}

void richter_touches_down(void)
{
    if (obj.speed_y[HERO] != FASTEST_FALL) {
        if (obj.step[HERO] == STRIKES) {
            strike_goes_on();
            return;
        }
        if (hero.backflip == 0 || hero.backflip >= NO_FLIP) {
            richter_stands_still();
            return;
        }
    }
    richter_forgets_buttons();
    richter_raises_dust();
    if (hero.attack != 0) {
        strike_goes_on();
        return;
    }
    play_sound(2);
    if (obj.step[HERO] == STRIKES) {
        obj.act[HERO] = ACT_WHIP_LOW;
        if (!hero_act_ended(RICHTER_ACTS)) {
            obj.state[HERO] = CROUCHES;
            hero_stops();
            scripted_for[HERO] = 0x10;                       /* down he stays for so long */
            scripted_pad[HERO] = DOWN;
            return;
        }
    }
    obj.state[HERO] = LANDS;
    obj.step[HERO] = 0;
    hero_act_start(ACT_LAND, RICHTER_ACTS);
    bool flipped = hero.backflip & FLIPS;
    hero.backflip = 0;
    if (flipped && !(game.hero_flags & ON_OBJECT)) {
        set_speed_y(HERO, 0);
        richter_goes_to_side(obj.left[HERO]);                /* backward: he slides */
    } else {
        hero_stops();
    }
}

void richter_landing(void)
{
    hero_feels_ground(RICHTER_FEET);
    if (hero_has_no_ground(RICHTER_FEET)) {
        richter_falls();
        obj.timer[HERO] = 0xFF;
        return;
    }
    richter_comes_up_to_ground();
    if (richter_finds_stairs(NULL)) hero_stops_x();
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero_stops_x();
    obj.state[HERO] = CROUCHES;
    obj.step[HERO] = 0;
}
