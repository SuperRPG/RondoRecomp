/* Symphony's Richter: his moves. See symphony_moves.c.
 *
 * The rules are Symphony's, in pixels and frames, which both games count alike. */
#include "symphony_moves.h"

enum Doing {
    REST = 1, WALK, RUN, GO_DOWN, CROUCH, GET_UP, SLIDE,        /* on the ground */
    JUMP, FALL, FLIP, KICK, TURN_AWAY, RISE, RISE_ENDS, BUMPED,      /* in the air */
    DASH,
};

/* ---- the pad ---- */

/* Two commands: up, down, down and forward, then attack; and down, up, then jump. */
static void follows_commands(void)
{
    enum { DASH_TIME = 20, RISE_TIME = 16 };
    u8 way = game.pad & WAYS, before = game.pad_before & WAYS;
    if (me.dash_wait != 0 && --me.dash_wait == 0) me.dash_step = 0;
    if (me.rise_wait != 0 && --me.rise_wait == 0) me.rise_step = 0;
    if ((way & UP) && !(before & UP)) {
        me.dash_step = 1;
        me.dash_wait = DASH_TIME;
    } else if (me.dash_step == 1 && (way & DOWN)) {
        me.dash_step = 2;
        me.dash_wait = DASH_TIME;
    }
    if (me.dash_step == 2 && (way & DOWN) && (way & SIDES)) {
        me.dash_step = 3;
        me.dash_wait = DASH_TIME;
    }
    if (way == DOWN && before == 0) {
        me.rise_step = 1;
        me.rise_wait = RISE_TIME;
    } else if (me.rise_step == 1 && (way & UP)) {
        me.rise_step = 2;
        me.rise_wait = RISE_TIME;
    }
}

/* ---- on the ground ---- */

enum { WALK_SPEED = 0x140, RUN_SPEED = 0x240, FAST = 0x580 };
static void falls(int speed_kept);
static void jumps(void);
static void rises(void);

static void stands(u8 act, int speed)
{
    richter_stands_still();
    set_speed_x(HERO, speed);
    sy_does(REST, STANDS, ON_FOOT, act, act == SY_LOOKS_UP ? LIKE_LOOKING_UP : LIKE_STANDING);
}

static void walks(bool runs)
{
    richter_forgets_buttons();
    hero.attack = 0;
    set_speed_y(HERO, 0);
    if (runs) {
        richter_raises_dust();
        me.run_for = 0;
    }
    sy_does(runs ? RUN : WALK, WALKS, ON_FOOT, runs ? SY_RUNS : SY_WALKS, LIKE_WALKING);
    forward(runs ? RUN_SPEED : WALK_SPEED);
}

/* A way is held: the same as a moment ago, and he runs. */
static bool wants_run(void)
{
    return sy_run_held || (me.tap_wait != 0 && me.tap_left == obj.left[HERO] && !(game.pad_before & SIDES));
}

static void crouches(u8 doing, u8 act, int speed)
{
    richter_forgets_buttons();
    hero.attack = 0;
    set_speed_y(HERO, 0);
    set_speed_x(HERO, speed);
    sy_does(doing, CROUCHES, doing == CROUCH ? ON_FOOT : doing == GET_UP ? GETTING_UP : GOING_DOWN, act, LIKE_CROUCHING);
}

static void slides(void)
{
    faces_way();
    richter_forgets_buttons();
    sy_body_ends();
    set_speed_y(HERO, 0);
    sy_does(SLIDE, CROUCHES, SLIDING, SY_SLIDES, LIKE_CROUCHING);
    forward(FAST);
    richter_raises_dust();
    play_sound(3);
}

static void dashes(void)
{
    faces_way();
    richter_forgets_buttons();
    sy_body_ends();
    me.dash_step = 0;
    set_speed_y(HERO, 0);
    sy_does(DASH, STANDS, STRIKING, SY_DASHES, LIKE_STANDING);
    forward(FAST);
    richter_raises_dust();
    play_sound(3);
    sy_says(SV_ATTACK_C);
}

/* a throw, a crash, the whip, or the dash */
static bool strikes(bool crouched)
{
    if (richter_starts_crash()) {
        sy_gives_back();
        richter_crash();
        return true;
    }
    if (!richter_wants_strike()) return false;
    if (me.dash_step == 3 && hero.attack == 0) {
        dashes();
        return true;
    }
    sy_gives_back();
    if (crouched) richter_strikes_crouched();
    else richter_strikes();
    return true;
}

/* What he does out of standing, walking and running. */
static bool does_else(void)
{
    u8 foot;
    if (sy_taps_jump()) {
        if (me.rise_step == 2) rises();
        else if (richter_holds_down()) slides();
        else jumps();
        return true;
    }
    if (strikes(false)) return true;
    if (richter_finds_stairs(&foot)) {
        sy_gives_back();
        richter_to_stairs(foot);
        return true;
    }
    if (!richter_holds_down()) return false;
    crouches(GO_DOWN, SY_GOES_DOWN, 0);
    return true;
}

static void rests(void)
{
    if (!sy_on_ground(0)) {
        falls(0);
        return;
    }
    if (does_else()) return;
    slows(0x20);
    if (faces_way()) {
        walks(wants_run());
        return;
    }
    bool up = game.pad & UP;
    if (up != (me.act == SY_LOOKS_UP)) stands(up ? SY_LOOKS_UP : SY_STANDS, speed_x());
    else if (me.over && me.act == SY_STOPS_RUNNING) stands(SY_STANDS, 0);
}

static void walks_on(void)
{
    enum { SKIDS_AFTER = 40, TAP_TIME = 10 };
    bool runs = me.doing == RUN;
    if (!sy_on_ground(runs ? 4 : 2)) {
        falls(runs ? speed_x() : 0);
        return;
    }
    if (does_else()) return;
    me.tap_left = obj.left[HERO];
    me.tap_wait = TAP_TIME;
    if (!faces_way()) {
        if (runs && me.run_for >= SKIDS_AFTER && !sy_meets_wall()) {
            richter_raises_dust();
            stands(SY_STOPS_RUNNING, speed_x());
        } else {
            stands(SY_STANDS, 0);
        }
        return;
    }
    if (!runs && sy_run_held) {
        walks(true);
        return;
    }
    if (runs && me.run_for < 0xFF) me.run_for++;
    forward(runs ? RUN_SPEED : WALK_SPEED);
}

static void is_down(void)
{
    if (!sy_on_ground(speed_x() ? 4 : 0)) {
        falls(0);
        return;
    }
    slows(0x20);
    sy_meets_wall();
    if (sy_taps_jump()) {
        if (me.rise_step == 2) rises();
        else if (richter_holds_down()) slides();
        else jumps();
        return;
    }
    if (strikes(me.doing != GET_UP)) return;
    bool down = richter_holds_down();
    if (me.doing == GO_DOWN) {
        if (me.over) crouches(CROUCH, SY_CROUCHES, speed_x());
    } else if (me.doing == GET_UP) {
        if (down) crouches(GO_DOWN, SY_GOES_DOWN, 0);
        else if (me.over) stands(SY_STANDS, 0);
    } else if (!down) {
        crouches(GET_UP, SY_GETS_UP, speed_x());
    } else {
        u8 side = game.pressed & SIDES;
        if (side == RIGHT) obj.left[HERO] = 0;
        if (side == LEFT) obj.left[HERO] = 1;
    }
}

static void kicks(void);

static void slides_on(void)
{
    enum { NEARLY_OVER = 6 };                                /* steps of the slide */
    if (me.step < NEARLY_OVER && sy_meets_wall()) {
        sy_goes_to_step(NEARLY_OVER);
        me.fresh = 1;
        if (far(speed_x()) > 0x200) set_speed_x(HERO, speed_x() < 0 ? -0x200 : 0x200);
        richter_raises_dust();
    }
    if (!sy_on_ground(6)) {
        falls(speed_x() / 2);
        return;
    }
    if (me.step >= 5 && sy_taps_jump() && richter_holds_down()) {
        slides();
        return;
    }
    if (me.step < 5 && sy_taps_jump()) {
        kicks();
        return;
    }
    if (richter_starts_crash()) {
        sy_gives_back();
        richter_crash();
        return;
    }
    slows(0x20);
    sy_meets_wall();
    if (me.over) {
        crouches(CROUCH, SY_CROUCHES, speed_x());
        return;
    }
    if (me.step >= 2 && me.step <= 7) sy_body_strikes(0x14, 0x0C, 9, 9);
    else if (me.body) obj.side[WHIP_SLOT] = 0;
}

/* For most of it nothing below is needed. */
static void dashes_on(void)
{
    enum { ENDS = 18 };                                      /* steps of the dash */
    bool ground = sy_on_ground(6);
    slows(0x1C);
    if (me.over) {
        stands(SY_STANDS, 0);
        return;
    }
    if (me.step >= ENDS && !ground) {
        falls(0);
        return;
    }
    sy_meets_wall();
    if (ground && me.step == ENDS && me.fresh) richter_raises_dust();
    if (me.step < ENDS) sy_body_strikes(0, 0, 20, 20);
    else sy_body_ends();
}

/* ---- in the air ---- */

enum { JUMP_SPEED = -0x570, AIR_SPEED = 0x140, FALL_SPEED = 0xC0, FASTEST = 0x700 };

static void in_the_air(u8 doing, u8 act, u8 like)
{
    hero.on_stairs = 0;
    hero.kept_buttons = 0;
    hero.has_turned = 1;
    hero.backflip = 0x80;                                    /* (not one of the game's) */
    me.from_y = AT_Y(HERO);
    me.no_flight = 0;
    me.bumped = 0;
    me.may_flip = 0;
    sy_does(doing, JUMPS, 0, act, like);
}

static void jumps(void)
{
    bool fast = me.doing == RUN || (me.doing == FALL && me.fast), way = faces_way();
    sy_body_ends();
    in_the_air(JUMP, way ? SY_JUMPS : SY_JUMPS_UP, LIKE_JUMPING);
    me.fast = fast && way;
    me.may_flip = !way;
    me.ledge = 0;
    hero_stops();
    hero_off_the_ground();
    if (way) forward(fast ? RUN_SPEED : AIR_SPEED);
    set_speed_y(HERO, JUMP_SPEED);
}

static void flips(int across, int up, u8 like)
{
    sy_body_ends();
    in_the_air(FLIP, SY_FLIPS, like);
    me.no_flight = 1;
    forward(across);
    set_speed_y(HERO, up);
}

static void falls(int speed_kept)
{
    enum { CAN_STILL_JUMP = 8 };
    bool from_slide = me.doing == SLIDE, was_down = obj.step[HERO] != ON_FOOT;
    bool runs = me.doing == RUN;
    sy_body_ends();
    richter_forgets_buttons();
    hero.has_turned = 1;
    sy_does(FALL, FALLS, 0, SY_FALLS, LIKE_JUMPING);
    me.fast = runs;
    me.ledge = from_slide || was_down ? 0 : CAN_STILL_JUMP;
    me.may_flip = 0;
    me.bumped = 0;
    set_speed_x(HERO, speed_kept);
    set_speed_y(HERO, 0x200);
}

static void kicks(void)
{
    sy_body_ends();
    set_y(HERO, AT_Y(HERO) - 4 < 0 ? 0 : AT_Y(HERO) - 4);
    in_the_air(KICK, SY_KICKS, LIKE_ROLLED_UP);
    me.fast = 0;
    me.no_flight = 1;
    forward(FAST);
    set_speed_y(HERO, -0x200);
    play_sound(3);
    sy_says(SV_ATTACK_B);
}

static void rises(void)
{
    faces_way();
    richter_forgets_buttons();
    sy_body_ends();
    in_the_air(RISE, SY_RISES, LIKE_JUMPING);
    me.fast = 0;
    me.no_flight = 1;
    me.rise_step = 0;
    me.time = 0;
    hero_off_the_ground();
    forward(AIR_SPEED);
    set_speed_y(HERO, -0x780);
    richter_raises_dust();
    play_sound(3);
    sy_says(SV_ATTACK_C);
}

/* His feet touch the ground. */
static void lands(u8 foot)
{
    int down = speed_y(), across = speed_x();
    u8 was = me.doing;
    if (obj.step[HERO] == STRIKING) {                        /* the blow goes on, on the ground */
        sy_gives_back();
        obj.step[HERO] = STRIKING;
        richter_lands(foot);
        return;
    }
    richter_comes_up_by(foot);
    hero.whip_has_hit = 0;
    hero.backflip = 0;
    sy_body_ends();
    if (was == FLIP || was == KICK || was == TURN_AWAY) {
        if (was == KICK) {
            across /= 2;
            obj.left[HERO] ^= 1;
        }
        crouches(GO_DOWN, SY_LANDS, across);
    } else if (down > 0x6E0) {
        crouches(GO_DOWN, SY_LANDS_LOW, 0);
    } else if (faces_way()) {
        walks(me.fast);
        return;
    } else {
        stands(SY_STANDS, 0);
        return;
    }
    richter_raises_dust();
    play_sound(2);
}

static void is_pulled_down(void)
{
    int v = speed_y();
    bool floats = obj.state[HERO] == JUMPS && !me.no_flight && !me.bumped && (me.raw & I) && v > -0x20 && v < 0x60;
    v += floats ? 0x0B : 0x38;
    set_speed_y(HERO, v > FASTEST ? FASTEST : v);
}

/* Letting go of the button ends the way up. */
static void chooses_height(void)
{
    enum { AS_HIGH_AS_ITS_OWN = 0x32 };
    if (!me.no_flight && speed_y() < -0x100 && !(me.raw & I)) set_speed_y(HERO, -0x100);
    if (speed_y() < -0x100 && sy_hits_ceiling(AS_HIGH_AS_ITS_OWN)) {
        set_speed_y(HERO, -0x40);
        me.bumped = 1;
    }
}

/* He goes where the pad says, at once. */
static void steers(void)
{
    bool falling = obj.state[HERO] == FALLS;
    if (!faces_way()) {
        me.fast = 0;
        return;
    }
    forward(falling ? FALL_SPEED : me.fast ? RUN_SPEED : AIR_SPEED);
    me.may_flip = 0;
}

static void jumps_on(void)
{
    if (obj.state[HERO] == FALLS) {
        if (me.ledge != 0 && me.ledge-- && sy_taps_jump()) {
            jumps();
            return;
        }
    } else {
        chooses_height();
    }
    if (me.rise_step == 2 && sy_taps_jump()) {
        rises();
        return;
    }
    is_pulled_down();
    if (sy_comes_down()) return;
    hero_keeps_select();
    if (richter_wants_strike()) {
        sy_gives_back();
        richter_strikes_in_air();
        return;
    }
    slows(0x10);
    if (me.may_flip && me.step < 2 && sy_taps_jump() && !(game.pad & SIDES)) {
        flips(-0x180, -0x2A0, LIKE_FLIPPING);
        return;
    }
    steers();
}

/* The whip in the air: the game's own act, by its own time, on his way through the air. */
static void strikes_on_in_air(void)
{
    enum { TURNS_UNTIL = 3 };
    if (obj.state[HERO] == JUMPS) chooses_height();
    is_pulled_down();
    if (sy_comes_down()) return;
    slows(0x10);
    if (act_step[HERO] < TURNS_UNTIL || holds_forward()) steers();
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    u8 state = obj.state[HERO];
    sy_does(state == JUMPS ? JUMP : FALL, state, 0, SY_COMES_DOWN, LIKE_JUMPING);
}

/* No way back into it: the flip, and what is left of a kick. */
static void flips_on(void)
{
    is_pulled_down();
    if (sy_comes_down()) return;
    sy_meets_wall();
    hero_keeps_select();
    if (me.doing == TURN_AWAY && richter_wants_strike()) {
        sy_gives_back();
        richter_strikes_in_air();
    }
}

static void kicks_on(void)
{
    enum { SPEED_OF_KICK = 0x300 };
    if (me.body_hit && (me.raw & (II | I))) {                /* off what he has hit */
        flips(-0x180, -0x480, LIKE_JUMPING);
        return;
    }
    slows(holds_back() ? 0x30 : 0x10);
    set_speed_y(HERO, speed_y() + 0x10);
    if (sy_comes_down()) return;
    if (sy_meets_wall() || far(speed_x()) < SPEED_OF_KICK) {
        sy_body_ends();
        obj.left[HERO] ^= 1;
        set_speed_x(HERO, speed_x() / 2);
        sy_does(TURN_AWAY, JUMPS, 0, SY_TURNS_AWAY, LIKE_JUMPING);
        return;
    }
    sy_body_strikes(0x14, me.step == 0 ? 0 : 12, 9, 9);
}

static void rises_on(void)
{
    enum { UP_FOR = 0x1C, STUCK_FOR = 4 };
    me.time++;
    if (safe_for[HERO] < 2) safe_for[HERO] = 2;              /* nothing can hurt him */
    if (me.doing == BUMPED) {
        if (me.time <= STUCK_FOR) return;
    } else {
        if (!holds_forward()) slows(0x10);
        if (sy_hits_ceiling(4)) {
            sy_body_ends();
            hero_stops();
            me.doing = BUMPED;
            me.time = 0;
            return;
        }
        sy_body_strikes(0x0C, -0x1A, 12, 12);
        if (me.doing == RISE) {
            if (me.time <= UP_FOR) return;
            me.doing = RISE_ENDS;
            set_speed_y(HERO, -0x600);
            return;
        }
        set_speed_y(HERO, speed_y() + 0x60);
        if (speed_y() <= 0x80) return;
    }
    sy_body_ends();
    sy_does(JUMP, JUMPS, 0, SY_FALLS, LIKE_JUMPING);
    me.no_flight = 1;
}

/* ---- a frame ---- */

/* The game has just put him into one of the five states: from here on it is his. False: it stays the game's. */
static bool takes_over(void)
{
    u8 state = obj.state[HERO], step = obj.step[HERO];
    int up = speed_y();
    switch (state) {
    case STANDS:
        if (step != 0) return false;                         /* he strikes, he throws daggers */
        stands(SY_STANDS, speed_x());
        return true;
    case WALKS:
        if (step != 0) return false;
        walks(false);
        return true;
    case CROUCHES:
        if (step == STRIKING || step == SLIDING) return false;
        crouches(CROUCH, SY_CROUCHES, speed_x());
        return true;
    case JUMPS:
    case FALLS:
        if (step > STRIKING) return false;                   /* an item crash */
        if (step == STRIKING) return true;
        bool jumped = state == JUMPS && (obj.act[HERO] == ACT_JUMP || obj.act[HERO] == ACT_JUMP_UP) && up <= -0x480;
        if (state == JUMPS) in_the_air(JUMP, !jumped ? SY_COMES_DOWN : speed_x() ? SY_JUMPS : SY_JUMPS_UP, LIKE_JUMPING);
        else sy_does(FALL, FALLS, 0, SY_FALLS, LIKE_JUMPING);
        me.fast = 0;
        me.ledge = 0;
        me.no_flight = !jumped;
        if (jumped) set_speed_y(HERO, JUMP_SPEED);
        return true;
    }
    return false;
}

static void goes_on(void)
{
    if (!sy_mine()) {                                           /* (only a blow in the air can be here and not his) */
        strikes_on_in_air();
        return;
    }
    switch (me.doing) {
    case REST: rests(); break;
    case WALK: case RUN: walks_on(); break;
    case GO_DOWN: case CROUCH: case GET_UP: is_down(); break;
    case SLIDE: slides_on(); break;
    case DASH: dashes_on(); break;
    case JUMP: case FALL: jumps_on(); break;
    case FLIP: case TURN_AWAY: flips_on(); break;
    case KICK: kicks_on(); break;
    case RISE: case RISE_ENDS: case BUMPED: rises_on(); break;
    }
}

/* ---- how he looks ---- */

/* The picture that stands for each of the game's Richter; 0: none does (stairs), and he keeps that, in the other's
 * colors. */
static const u8 STANDS_FOR[0x7B] = {
    [0x01] = 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20,
    [0x10] = 19, 21, 24, 23, 22,
    [0x25] = 38, 39, 40, 41, 42, 43, 44, 47, 48, 49, 50, 51, 53,
    [0x42] = 54, 55, 40, 206, 32, 38, 52,
    [0x51] = 207, 33, 35, 37, 38, 42, 54,
    [0x5C] = 45, 46,
    [0x62] = 203, 203, 204, 205,
    [0x68] = 33, 125, 126, 126,
    [0x72] = 200, 41, 42, 43, 44, 42, 45, 46,
};
/* He leaves shadows behind. */
static bool leaves_shadows(void)
{
    if (sy_mine()) return me.doing == RUN || me.doing == SLIDE || me.doing == KICK || me.doing == DASH || me.doing == RISE || me.doing == RISE_ENDS;
    return obj.state[HERO] == JUMPS && obj.step[HERO] > STRIKING;        /* an item crash */
}

const SymphonyMoves RICHTER_MOVES = {
    .stands_for = STANDS_FOR, .stands_for_n = sizeof STANDS_FOR / sizeof *STANDS_FOR, .reads_pad = follows_commands,
    .takes_over = takes_over, .goes_on = goes_on, .lands = lands, .leaves_shadows = leaves_shadows,
};
