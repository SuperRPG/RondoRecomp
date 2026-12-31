/* Maria in the air: jumps, the second jump off nothing, falls, and how she comes down.
 *
 * She jumps not quite as high as Richter but stays up longer, and can jump once more while she is up there, with stars
 * at her feet. Once in each jump she can turn around; from a jump straight up that sends her to that side. */
#include "../weapons/weapons.h"

/* what she does (obj.act) */
enum { ACT_JUMP_UP = 0x0A, ACT_JUMP, ACT_JUMP_AGAIN, ACT_FALL, ACT_LAND = 0x10, ACT_HOVER, ACT_JUMP_AGAIN_UP = 0x14 };
enum { JUMPED_AGAIN = 4 };                                   /* obj.step */
enum { PICTURE_CROUCHED = 0x1B };
enum { TURNED_ON_THE_WAY = 0xA9C1, TURNED_ABOVE = 0xA9C5, FALL_DRIFT = 0xAD16 };                       /* right, left */
enum { FASTEST_FALL = 7, HARD_FALL = 6 };
enum { JUMP_STAR = 0x18, STARS_START = 0x0B, STARS_END = 0x0F };         /* weapons: their kind and slots */

static void speed_from(u16 speeds)
{
    set_speed_x(HERO, nth(speeds, obj.left[HERO]));
}

/* ---- up ---- */

void maria_leaps(void)
{
    int y = obj.y[HERO] + layers.y[0];
    hero.jumped_from[0] = y;
    hero.jumped_from[1] = layers.y_page[0] + (y >> 8);
    hero_stops();
    set_speed_y(HERO, -0x0380);
    hero_off_the_ground();
}

/* Forward, straight up, or backward, where she faces the same side still. */
void maria_jumps(void)
{
    hero.on_stairs = 0;
    hero.kept_buttons = 0;
    hero.has_turned = 0;
    obj.state[HERO] = JUMPS;
    obj.step[HERO] = 0;
    maria_leaps();
    if ((game.pad & SIDES) == 0) {
        hero_act_start(ACT_JUMP_UP, MARIA_ACTS);
        return;
    }
    u8 faces = obj.left[HERO], goes = !(game.pad & RIGHT);
    obj.left[HERO] = goes;
    maria_walk_speed();
    obj.left[HERO] = faces;
    hero_act_start(goes == faces ? ACT_JUMP : ACT_JUMP_UP, MARIA_ACTS);
}

void maria_jumps_again(void)
{
    maria_jump_stars();
    hero.has_turned = 0;
    obj.state[HERO] = JUMPS;
    obj.step[HERO] = JUMPED_AGAIN;
    hero_stops();
    set_speed_y(HERO, -0x0300);
    if ((game.pad & SIDES) == 0) {
        hero_act_start(ACT_JUMP_AGAIN_UP, MARIA_ACTS);
        return;
    }
    hero_act_start(ACT_JUMP_AGAIN, MARIA_ACTS);
    obj.left[HERO] = !(game.pad & RIGHT);
    maria_walk_speed();
}

void maria_jump_stars(void)
{
    for (int x = STARS_START; x < STARS_END; x++) {
        if (obj.kind[x] != 0) continue;
        object_clear(x);
        obj.kind[x] = JUMP_STAR;
    }
}

/* ---- in the air ---- */

/* One frame of falling: faster by pull. */
static void falls(u8 pull)
{
    add_speed_y(HERO, pull);
    if ((s8)obj.speed_y[HERO] >= FASTEST_FALL) obj.speed_y_part[HERO] = 0;
}

void maria_gravity(void)
{
    /* (an act that nothing seems to start: with it she would hover a while) */
    if (obj.act[HERO] == ACT_HOVER && (s8)obj.speed_y[HERO] >= 0 && act_step[HERO] < 4) return;
    falls(0x24);
}

/* When a hit has thrown her. */
void maria_thrown_gravity(void)
{
    falls(0x30);
}

/* Going up or down on the spot, a press sends her to that side, turned or not. On the way somewhere she can only turn
 * back: she still goes where she went, but slower. */
void maria_turns_in_air(void)
{
    bool left = obj.left[HERO] != 0;
    bool forward = game.pressed & (left ? LEFT : RIGHT), back = game.pressed & (left ? RIGHT : LEFT);
    if (obj.act[HERO] == ACT_JUMP_UP || obj.act[HERO] == ACT_JUMP_AGAIN_UP) {
        if (!forward) {
            if (!back) return;
            hero.has_turned++;
            obj.left[HERO] = !left;
        }
        speed_from(TURNED_ABOVE);
        return;
    }
    bool goes_left = (s8)obj.speed_x[HERO] < 0;
    if (goes_left != left || !back) return;
    obj.left[HERO] = !left;
    hero.has_turned++;
    speed_from(TURNED_ON_THE_WAY);
}

static bool finds_ground(void)
{
    u8 foot;
    hero_feels_ground(MARIA_FEET);
    if (!hero_finds_ground(&foot) || !hero_lands_there(foot, MARIA_FEET)) return false;
    maria_lands(foot);
    return true;
}

static bool finds_stairs(void)
{
    if (hero_catches_stairs()) {
        maria_onto_stairs();
        return true;
    }
    if (!maria_catches_stairs_below()) return false;
    maria_onto_stairs_below();
    return true;
}

/* An attack, which doesn't change how she flies, or the second jump. */
static void does_in_air(void)
{
    if (maria_wants_strike(NULL)) {
        maria_attacks();
    } else if (obj.step[HERO] == 0 && hero_presses_jump()) {
        maria_jumps_again();
    }
}

void maria_jumping(void)
{
    if (hero.has_turned == 0) maria_turns_in_air();
    if ((s8)obj.speed_y[HERO] >= 0) {
        if (finds_ground() || finds_stairs()) return;
        maria_feels_water();
    }
    maria_gravity();
    hero_act_step(MARIA_ACTS);
    hero_keeps_select();
    does_in_air();
}

/* Off an edge. */
void maria_falls(void)
{
    obj.state[HERO] = FALLS;
    obj.step[HERO] = 0;
    hero_act_start(ACT_FALL, MARIA_ACTS);
    set_speed_y(HERO, 0x0200);
    obj.timer[HERO] = 4;
    hero_stops_x();
    maria_forgets_buttons();
}

void maria_falling(void)
{
    if (finds_ground()) return;
    if (obj.timer[HERO] != 0 && --obj.timer[HERO] == 0) speed_from(FALL_DRIFT);     /* at first straight down */
    if (finds_stairs()) return;
    maria_feels_water();
    falls(0x48);
    hero_act_step(MARIA_ACTS);
    if (obj.step[HERO] != 0) return;
    hero_keeps_select();
    does_in_air();
}

/* ---- landing ---- */

/* On her feet, or on her knees after a deep fall, or where the ceiling is too low even after a step aside. */
void maria_lands(u8 foot)
{
    maria_comes_up_by(foot);
    bool room = maria_has_headroom();
    if (!room) {
        obj.state[HERO] = ROLLS;                             /* as low as she is then */
        hero_free_to_left(LEFTOVER(x));
        hero_free_to_right(LEFTOVER(x));
        room = maria_has_headroom();
    }
    if (room && obj.speed_y[HERO] < HARD_FALL) {
        maria_stands_still();
        return;
    }
    maria_forgets_buttons();
    maria_raises_landing_dust();
    play_sound(2);
    obj.state[HERO] = LANDS;
    obj.step[HERO] = 0;
    hero_act_start(ACT_LAND, MARIA_ACTS);
    hero_stops();
}

void maria_landing(void)
{
    hero_feels_ground(MARIA_FEET);
    if (hero_has_no_ground(MARIA_FEET)) {
        maria_falls();
        return;
    }
    maria_comes_up_to_ground();
    if (hero_act_goes_on(MARIA_ACTS)) return;
    obj.picture[HERO] = PICTURE_CROUCHED;
    obj.state[HERO] = CROUCHES;
    obj.step[HERO] = 0;
}
