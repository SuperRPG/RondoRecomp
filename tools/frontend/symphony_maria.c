/* Symphony's Maria: her moves, as in the Saturn's version, where she can be played. See symphony_moves.c.
 *
 * II shoots a ball of light, up and II throws the subweapon. She has a button more there, for her kicks: here she kicks
 * what is near enough for it, instead of shooting; out of a run, or a slide, she kicks flying. II held for longer and let
 * go is a stronger shot. In the air I jumps twice more, and after that down and I is a kick straight down, off what it
 * hits she jumps again. Down and I is the slide; down, up, then I the high jump. She runs with a way pressed twice or the
 * Run control held; that one only tapped is her step back.
 *
 * The rules are Symphony's, in pixels and frames; the Saturn's pixels are narrower than here, that is taken care of. */
#include "symphony_moves.h"

enum Doing {
    REST = 1, WALK, RUN, DOWN_LOW, GET_UP, SLIDE, ROLL, STEP_BACK,       /* on the ground */
    KICK, KICK_LOW, SHOOT, SHOOT_LOW,
    JUMP, FALL, DIVE, HIGH, HIGH_ENDS, BUMPED, KICK_IN_AIR, SHOOT_IN_AIR, FLY, TUMBLE,       /* in the air */
};
#define jumped_again more.jumps
#define charge more.held
#define blow_time more.time                                  /* frames since it began */
enum { AIR_JUMPS = 2 };

/* What comes after an act that is over; none: its last picture stays. */
static const struct { u8 act, then; } THEN[] = {
    {MA_STOPS_RUNNING, MA_STANDS}, {MA_BACKDASHES, MA_BACKDASHED}, {MA_BACKDASHED, MA_STEADIES}, {MA_STEADIES, MA_STANDS},
    {MA_KICKED, MA_STANDS}, {MA_HAS_SHOT, MA_STANDS}, {MA_GOES_DOWN, MA_CROUCHES}, {MA_KICKED_LOW, MA_CROUCHES},
};

/* Another act for what she does already. */
static void shows(u8 act) { sy_does(me.doing, me.state, obj.step[HERO], act, me.like); }

/* ---- the pad ---- */

enum { HIGH_JUMP };                                          /* sy_command */
static void follows_commands(void)
{
    static const u8 DOWN_UP[] = {DOWN, UP};
    enum { TIME = 16 };
    me.rise_step = sy_command(HIGH_JUMP, DOWN_UP, 2, TIME);
}

/* The Run control was let go of at once, and no way was held. */
static bool wants_step_back(void)
{
    enum { TAPPED = 14, NO_TAP = 0xFF };
    u8 held = more.tapped;
    if (sy_run_held) {
        more.tapped = game.pad & SIDES || held >= TAPPED ? NO_TAP : held + 1;
        return false;
    }
    more.tapped = 0;
    return held != 0 && held != NO_TAP;
}

/* ---- the shots ----
 *
 * A ball lies in her hand for the first frames and hits there, too; then it flies, through walls and all. How long II is
 * held is counted all the time. */

enum { FILLS = 100, FULL = 200 };                            /* frames: stronger, strongest */
static void charges(void)
{
    if (me.taps & II) charge = 1;
    else if (me.raw & II) charge += charge != 0 && charge < FULL;
    else {
        if (charge >= FILLS) more.charged = charge >= FULL ? 2 : 1;
        charge = 0;
    }
    if (obj.state[HERO] > FALLS) more.charged = 0;
    if (obj.state[HERO] > FALLS && !hero.on_stairs) charge = 0;                          /* hurt */
    if (charge == FILLS || charge == FULL) play_sound(3);
}

typedef struct { s8 hand_x, hand_y, x, y; } Aim;             /* from her middle */
enum { STANDING, CROUCHED, FLYING, SLANTING };
static const Aim AIMS[] = {{13, -14, 24, -14}, {13, 4, 24, 4}, {13, -19, 27, -19}, {13, -11, 30, 0}};
#define aims more.what
enum { IN_HAND = 4 };                                        /* frames */

/* what she has in her hand; half_w 0: it only shines */
static void in_her_hand(u8 picture, u8 half_w, u8 half_h)
{
    const Aim *a = &AIMS[aims];
    sy_blade(MA_SHOT + picture, 0, 0, half_w, half_h);
    set_x(WHIP_SLOT, AT_X(HERO) + (obj.left[HERO] ? -a->hand_x : a->hand_x));
    set_y(WHIP_SLOT, AT_Y(HERO) + a->hand_y);
}

static void ball_goes_on(void)
{
    const Aim *a = &AIMS[aims];
    if (blow_time < 0xFF) blow_time++;
    if (blow_time <= IN_HAND) in_her_hand(MA_SHOT_BALL + 1 + blow_time / 2, 13, 8);
    if (blow_time != IN_HAND + 1) return;
    sy_blade_away();
    if (aims == SLANTING) sy_shoots(MA_BALL_SLANTING, a->x, a->y, 0x1FB, 0x279, 5, 4, 0, 0);
    else sy_shoots(MA_BALL, a->x, a->y, 0x2CD, 0, 5, 4, 0, 0);
}

static void charged_shot(void)
{
    const Aim *a = &AIMS[aims];
    if (more.charged == 2) sy_shoots(MA_DISC, a->x, a->y, 0x366, 0, 11, 12, 0, SY_GOES_THROUGH);
    else sy_shoots(MA_BIG_BALL, a->x, a->y, 0x366, 0, 11, 7, 0, SY_GOES_THROUGH);
    more.charged = 0;
    blow_time = IN_HAND + 1;
}

/* ---- the kicks ---- */

typedef struct { u8 act, from, to; s8 x, y; u8 w, h; } Kick;         /* it hits from step to step; the middle from hers, half the size */
enum { HIGH_KICK, LOW_KICK, RISING_KICK, FALLING_KICK };
static const Kick KICKS[] = {
    {MA_KICKS, 3, 0xFF, 22, -6, 13, 5}, {MA_KICKS_LOW, 3, 0xFF, 18, 20, 13, 6},
    {MA_KICKS_RISING, 3, 7, 21, 3, 13, 5}, {MA_KICKS_FALLING, 2, 5, 16, 17, 10, 5},
};
#define which_kick more.what

/* Is there something it would hit? */
static bool reaches(u8 which)
{
    enum { NEARER_SOON = 6 };
    const Kick *k = &KICKS[which];
    int x = AT_X(HERO) + (obj.left[HERO] ? -k->x : k->x), y = AT_Y(HERO) + k->y;
    for (u8 s = WEAPONS_END; s < SLOTS; s++) {
        if (obj.side[s] < AN_ENEMY || obj.side[s] >= 0x80 || (obj.box_w[s] | obj.box_h[s]) == 0) continue;
        int its_x = AT_X(s) + (obj.left[s] ? -(s8)obj.box_x[s] : (s8)obj.box_x[s]), its_y = AT_Y(s) + (s8)obj.box_y[s];
        if (far(x - its_x) < k->w + NEARER_SOON + obj.box_w[s] && far(y - its_y) < k->h + obj.box_h[s]) return true;
    }
    return false;
}

static void leg_hits(u8 step)
{
    const Kick *k = &KICKS[which_kick];
    if (step >= k->from && step <= k->to) sy_body_strikes(k->x, k->y, k->w, k->h);
    else if (me.body) obj.side[WHIP_SLOT] = 0;
}

/* ---- either of them ---- */

static bool shoots_now(void) { return me.doing == SHOOT || me.doing == SHOOT_LOW || me.doing == SHOOT_IN_AIR; }

static void begins_blow(u8 doing, u8 state, u8 act)
{
    richter_forgets_buttons();
    hero.attack = 0;
    hero.whip_has_hit = 0;
    blow_time = 0;
    sy_body_ends();
    sy_blade_away();
    sy_does(doing, state, ON_FOOT, act, state == CROUCHES ? LIKE_CROUCHING : state == STANDS ? LIKE_STANDING : LIKE_JUMPING);
    play_sound(3);
}

static void kicks(u8 doing, u8 state, u8 which)
{
    begins_blow(doing, state, KICKS[which].act);
    which_kick = which;
    if (which == RISING_KICK) sy_says(SV_ATTACK_D);
    else sy_grunts();
}

static void shoots(u8 doing, u8 state, u8 how)
{
    static const u8 ACTS[] = {MA_SHOOTS, MA_SHOOTS_LOW, MA_SHOOTS_IN_AIR, MA_SHOOTS_SLANTING};
    begins_blow(doing, state, ACTS[how]);
    aims = how;
    sy_grunts();
    if (more.charged) charged_shot();
}

/* On stairs it is the game that strikes with its whip: with this, then. */
static bool whips(u8 x)
{
    enum { SHOT = 1, KICKED };
    if (obj.step[HERO] != STRIKING) {
        object_clear(x);
        return true;
    }
    if (obj.state[x] == 0) {
        obj.state[x] = reaches(HIGH_KICK) || !sy_can_shoot() ? KICKED : SHOT;
        blow_time = 0;
        aims = STANDING;
    }
    bool shot = obj.state[x] == SHOT;
    const SymphonyStep *s = symphony_act(sy_who, shot ? MA_SHOOTS : MA_KICKS);
    int step = 0, time = blow_time;
    while (s[step].frames != SYMPHONY_STAYS && time >= s[step].frames) time -= s[step++].frames;
    if (s[step].frames == SYMPHONY_STAYS) step--;
    whip_sparks(x);
    more.picture = s[step].picture;
    const Kick *k = &KICKS[HIGH_KICK];
    if (!shot) {
        if (blow_time < 0xFF) blow_time++;
        sy_blade(0, k->x, k->y, step >= k->from ? k->w : 0, k->h);
        return true;
    }
    ball_goes_on();
    if (blow_time > IN_HAND) sy_blade(0, 0, 0, 0, 0);        /* (there is nothing to see of it) */
    return true;
}

/* ---- on the ground ---- */

enum { WALK_SPEED = 0x146, RUN_SPEED = 0x240, FAST = 0x54D, FRICTION = 0x20 };
static void falls(int speed_kept);
static void jumps(void);
static void jumps_high(void);
static void flies(void);

static void stands(u8 act, int speed)
{
    richter_stands_still();
    sy_body_ends();
    set_speed_x(HERO, speed);
    sy_does(REST, STANDS, ON_FOOT, act, LIKE_STANDING);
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
    sy_does(runs ? RUN : WALK, WALKS, ON_FOOT, runs ? MA_RUNS : MA_WALKS, LIKE_WALKING);
    forward(runs ? RUN_SPEED : WALK_SPEED);
}

/* A way is held: the same as a moment ago, and she runs. */
static bool wants_run(void)
{
    return sy_run_held || (me.tap_wait != 0 && me.tap_left == obj.left[HERO] && !(game.pad_before & SIDES));
}

static void crouches(u8 doing, u8 act, int speed)
{
    richter_forgets_buttons();
    hero.attack = 0;
    sy_body_ends();
    set_speed_y(HERO, 0);
    set_speed_x(HERO, speed);
    sy_does(doing, CROUCHES, doing == GET_UP ? GETTING_UP : GOING_DOWN, act, LIKE_CROUCHING);
}

static void slides(void)
{
    faces_way();
    richter_forgets_buttons();
    sy_body_ends();
    sy_blade_away();
    set_speed_y(HERO, 0);
    sy_does(SLIDE, CROUCHES, SLIDING, MA_SLIDES, LIKE_CROUCHING);
    forward(FAST);
    richter_raises_dust();
    play_sound(3);
}

static void steps_back(void)
{
    enum { BACK_SPEED = 0x380 };
    richter_forgets_buttons();
    hero.attack = 0;
    sy_body_ends();
    sy_blade_away();
    set_speed_y(HERO, 0);
    sy_does(STEP_BACK, STANDS, ON_FOOT, MA_BACKDASHES, LIKE_STANDING);
    forward(-BACK_SPEED);
    me.time = 0;
    richter_raises_dust();
    play_sound(3);
}

/* a throw, a crash, a shot or a kick */
static bool strikes(bool crouched)
{
    bool runs = me.doing == RUN;
    if (richter_starts_crash()) {
        sy_body_ends();
        sy_blade_away();
        sy_gives_back();
        richter_crash();
        return true;
    }
    bool wants = richter_wants_strike();
    if (wants && hero.attack != 0) {
        sy_body_ends();
        sy_blade_away();
        sy_gives_back();
        if (crouched) richter_strikes_crouched();
        else richter_strikes();
        return true;
    }
    bool can_shoot = sy_can_shoot();
    if (more.charged && can_shoot) wants = true;
    else if (!wants) return false;
    else if (runs) {
        flies();
        return true;
    }
    int speed = runs ? speed_x() : 0;
    faces_way();
    u8 kick = crouched ? LOW_KICK : HIGH_KICK;
    if (!more.charged && (reaches(kick) || !can_shoot)) kicks(crouched ? KICK_LOW : KICK, crouched ? CROUCHES : STANDS, kick);
    else shoots(crouched ? SHOOT_LOW : SHOOT, crouched ? CROUCHES : STANDS, crouched ? CROUCHED : STANDING);
    set_speed_x(HERO, speed);
    return true;
}

/* What she does out of anything on the ground. */
static bool does_else(bool crouched)
{
    u8 foot;
    if (sy_taps_jump()) {
        sy_body_ends();
        if (me.rise_step) jumps_high();
        else if (richter_holds_down()) slides();
        else jumps();
        return true;
    }
    if (wants_step_back()) {
        steps_back();
        return true;
    }
    if (strikes(crouched)) return true;
    if (!crouched && richter_finds_stairs(&foot)) {
        sy_body_ends();
        sy_blade_away();
        sy_gives_back();
        richter_to_stairs(foot);
        return true;
    }
    return false;
}

static void rests(void)
{
    if (!sy_on_ground(0)) {
        falls(0);
        return;
    }
    if (does_else(false)) return;
    if (richter_holds_down()) {
        crouches(DOWN_LOW, MA_GOES_DOWN, 0);
        return;
    }
    slows(FRICTION);
    sy_meets_wall();
    if (faces_way()) walks(wants_run());
}

static void walks_on(void)
{
    enum { SKIDS_AFTER = 40, TAP_TIME = 10 };
    bool runs = me.doing == RUN;
    if (!sy_on_ground(runs ? 4 : 2)) {
        falls(runs ? speed_x() : 0);
        return;
    }
    if (does_else(false)) return;
    if (richter_holds_down()) {
        crouches(DOWN_LOW, MA_GOES_DOWN, 0);
        return;
    }
    me.tap_left = obj.left[HERO];
    me.tap_wait = TAP_TIME;
    if (!faces_way()) {
        if (runs && me.run_for >= SKIDS_AFTER && !sy_meets_wall()) {
            richter_raises_dust();
            stands(MA_STOPS_RUNNING, speed_x() / 2);
        } else {
            stands(MA_STANDS, runs ? speed_x() / 2 : 0);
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
    slows(FRICTION);
    sy_meets_wall();
    if (does_else(me.doing != GET_UP)) return;
    bool down = richter_holds_down();
    if (me.doing == GET_UP) {
        if (down) crouches(DOWN_LOW, MA_GOES_DOWN, 0);
        else if (me.over) stands(MA_STANDS, 0);
        else if (faces_way()) walks(wants_run());
    } else if (!down) {
        crouches(GET_UP, MA_GETS_UP, speed_x());
    } else {
        u8 side = game.pressed & SIDES;
        if (side == RIGHT) obj.left[HERO] = 0;
        if (side == LEFT) obj.left[HERO] = 1;
    }
}

static void rolls(void)
{
    enum { AT_WALL = 0x19A };
    if (far(speed_x()) > AT_WALL) set_speed_x(HERO, speed_x() < 0 ? -AT_WALL : AT_WALL);
    sy_body_ends();
    sy_does(ROLL, CROUCHES, SLIDING, MA_ROLLS, LIKE_CROUCHING);
}

/* The dive, and the roll at its end. */
static void slides_on(void)
{
    if (!sy_on_ground(6)) {
        falls(speed_x() / 2);
        return;
    }
    if (me.doing == SLIDE && game.pressed & II && !(game.pad & UP)) {
        flies();
        return;
    }
    if (me.doing == ROLL && me.step >= 1 && sy_taps_jump() && richter_holds_down()) {
        slides();
        return;
    }
    if (richter_starts_crash()) {
        sy_body_ends();
        sy_gives_back();
        richter_crash();
        return;
    }
    slows(FRICTION);
    bool wall = sy_meets_wall();
    if (me.doing == ROLL) {
        if (me.over) crouches(DOWN_LOW, MA_CROUCHES, speed_x());
        return;
    }
    if (wall || me.over) {
        if (wall) richter_raises_dust();
        rolls();
        return;
    }
    if (me.step >= 2) sy_body_strikes(20, 9, 9, 9);
}

static void steps_back_on(void)
{
    enum { WALKS_AFTER = 13 };
    if (!sy_on_ground(5)) {
        falls(speed_x() / 2);
        return;
    }
    if (me.time < 0xFF) me.time++;
    if (me.act == MA_BACKDASHES && wants_step_back()) more.tapped = 0;                   /* (not another one yet) */
    if (does_else(false)) return;
    if (richter_holds_down()) {
        crouches(DOWN_LOW, MA_GOES_DOWN, speed_x());
        return;
    }
    if (me.time >= WALKS_AFTER && faces_way()) {
        walks(wants_run());
        return;
    }
    slows(FRICTION);
    sy_meets_wall();
    if (me.act == MA_STEADIES) stands(MA_STEADIES, 0);
}

/* A kick she sees through; after a shot she can soon do something else. */
static void blow_goes_on(void)
{
    enum { SHOT_LOCKS = 18 };
    bool low = me.doing == KICK_LOW || me.doing == SHOOT_LOW, shot = shoots_now();
    if (!sy_on_ground(speed_x() ? 4 : 0)) {
        falls(0);
        return;
    }
    slows(FRICTION);
    sy_meets_wall();
    if (shot) {
        ball_goes_on();
        if (blow_time > SHOT_LOCKS && does_else(low)) return;
    } else {
        leg_hits(me.step);
    }
    if (!me.over) return;
    if (low) crouches(DOWN_LOW, shot ? MA_CROUCHES : MA_KICKED_LOW, 0);
    else stands(shot ? MA_HAS_SHOT : MA_KICKED, speed_x());
}

/* ---- in the air ---- */

enum { JUMP_SPEED = -0x400, AGAIN_SPEED = -0x4C0, AIR_SPEED = 0x146, AGAIN_ACROSS = 0x140, FALL_SPEED = 0xC0, FASTEST = 0x700 };

static void in_the_air(u8 doing, u8 act, u8 like)
{
    hero.on_stairs = 0;
    hero.kept_buttons = 0;
    hero.has_turned = 1;
    hero.backflip = 0x80;                                    /* (not one of the game's) */
    me.from_y = AT_Y(HERO);
    me.no_flight = 0;
    me.bumped = 0;
    me.ledge = 0;
    sy_body_ends();
    sy_blade_away();
    sy_does(doing, JUMPS, 0, act, like);
}

static void jumps(void)
{
    bool fast = me.doing == RUN || (me.doing == FALL && me.fast), way = faces_way();
    in_the_air(JUMP, way ? MA_JUMPS : MA_JUMPS_UP, LIKE_JUMPING);
    jumped_again = 0;
    me.fast = fast && way;
    hero_stops();
    hero_off_the_ground();
    if (way) forward(fast ? RUN_SPEED : AIR_SPEED);
    set_speed_y(HERO, JUMP_SPEED);
}

static void jumps_again(void)
{
    bool way = faces_way();
    in_the_air(JUMP, MA_JUMPS, LIKE_JUMPING);
    jumped_again++;
    if (way) forward(me.fast ? RUN_SPEED : AGAIN_ACROSS);
    set_speed_y(HERO, AGAIN_SPEED);
    play_sound(3);
}

static void falls(int speed_kept)
{
    enum { CAN_STILL_JUMP = 8 };
    bool runs = me.doing == RUN, was_up = me.doing == WALK || me.doing == REST || runs;
    richter_forgets_buttons();
    sy_body_ends();
    sy_blade_away();
    hero.has_turned = 1;
    sy_does(FALL, FALLS, 0, MA_FALLS, LIKE_JUMPING);
    jumped_again = 0;
    me.fast = runs;
    me.ledge = was_up ? CAN_STILL_JUMP : 0;
    me.bumped = 0;
    me.no_flight = 0;
    set_speed_x(HERO, speed_kept);
    set_speed_y(HERO, 0x200);
}

static void dives(void)
{
    bool way = faces_way();
    in_the_air(DIVE, way ? MA_DIVES : MA_STOMPS, LIKE_JUMPING);
    me.no_flight = 1;
    set_speed_x(HERO, 0);
    if (way) forward(0x480);
    set_speed_y(HERO, 0x600);
    play_sound(3);
    sy_says(SV_DIVE);
}

/* Off what she has kicked: a jump like any other, and both the ones after it are hers again. */
static void jumps_off(void)
{
    bool way = faces_way();
    in_the_air(JUMP, way ? MA_JUMPS : MA_JUMPS_UP, LIKE_JUMPING);
    me.no_flight = 1;
    me.fast = 0;
    jumped_again = 0;
    set_speed_x(HERO, 0);
    if (way) forward(AIR_SPEED);
    set_speed_y(HERO, me.raw & I ? JUMP_SPEED : AGAIN_SPEED);
}

/* The kick out of a run. */
static void flies(void)
{
    faces_way();
    richter_forgets_buttons();
    set_y(HERO, AT_Y(HERO) - 4 < 0 ? 0 : AT_Y(HERO) - 4);
    in_the_air(FLY, MA_KICKS_FLYING, LIKE_ROLLED_UP);
    me.no_flight = 1;
    me.fast = 0;
    jumped_again = 0;
    forward(FAST);
    set_speed_y(HERO, -0x200);
    play_sound(3);
    sy_says(SV_ATTACK_B);
}

static void jumps_high(void)
{
    bool way = faces_way();
    richter_forgets_buttons();
    in_the_air(HIGH, way ? MA_FLIES : MA_FLIES_UP, LIKE_JUMPING);
    me.no_flight = 1;
    me.fast = 0;
    me.time = 0;
    jumped_again = AIR_JUMPS;
    sy_forget_command(HIGH_JUMP);
    hero_off_the_ground();
    set_speed_x(HERO, 0);
    forward(way ? 0x3D3 : 0);
    set_speed_y(HERO, -0x780);
    richter_raises_dust();
    play_sound(3);
    sy_says(SV_ATTACK_B);
}

static void lands(u8 foot)
{
    enum { HARD = 0x6E0 };
    int down = speed_y(), across = speed_x();
    u8 was = me.doing, step = me.step;
    if (!sy_mine() && obj.step[HERO] == STRIKING) {          /* a throw goes on, on the ground */
        richter_lands(foot);
        return;
    }
    richter_comes_up_by(foot);
    hero.whip_has_hit = 0;
    hero.backflip = 0;
    jumped_again = 0;
    if (was == SHOOT_IN_AIR) {                               /* so does a shot */
        set_speed_y(HERO, 0);
        sy_does(SHOOT, STANDS, ON_FOOT, MA_SHOOTS, LIKE_STANDING);
        sy_goes_to_step(step);
        return;
    }
    sy_body_ends();
    sy_blade_away();
    if (was == FLY || was == TUMBLE) crouches(DOWN_LOW, MA_CROUCHES, across / 2);
    else if (down > HARD || was == DIVE) crouches(DOWN_LOW, MA_GOES_DOWN, across / 2);
    else if (was != KICK_IN_AIR && faces_way()) {
        walks(me.fast);
        return;
    } else {
        stands(MA_STANDS, 0);
        return;
    }
    richter_raises_dust();
    play_sound(2);
}

static void is_pulled_down(void)
{
    int v = speed_y();
    bool floats = !me.no_flight && !me.bumped && (me.raw & I) && v > -0x20 && v < 0x60;
    v += floats ? 0x0A : 0x34;
    set_speed_y(HERO, v > FASTEST ? FASTEST : v);
}

/* Letting go of the button ends the way up. */
static void chooses_height(void)
{
    enum { FREE = 8 };
    if (!me.no_flight && speed_y() < -0x100 && !(me.raw & I)) set_speed_y(HERO, -0x100);
    if (speed_y() < -0x100 && sy_hits_ceiling(FREE)) {
        set_speed_y(HERO, -0x40);
        me.bumped = 1;
    }
}

/* She goes where the pad says, at once. */
static void steers(void)
{
    if (!faces_way()) {
        slows(0x10);
        me.fast = 0;
        return;
    }
    forward(obj.state[HERO] == FALLS && !me.fast ? FALL_SPEED : me.fast ? RUN_SPEED : AIR_SPEED);
}

/* In the air, too: a throw, a shot or a kick. Down and II shoots slantwise. */
static bool strikes_in_air(void)
{
    bool wants = richter_wants_strike(), can_shoot = sy_can_shoot();
    if (wants && hero.attack != 0) {
        sy_body_ends();
        sy_blade_away();
        sy_gives_back();
        richter_strikes_in_air();
        return true;
    }
    if (!(more.charged && can_shoot) && !wants) return false;
    u8 kick = speed_y() <= 0 ? RISING_KICK : FALLING_KICK;
    faces_way();
    if (!more.charged && (reaches(kick) || !can_shoot)) kicks(KICK_IN_AIR, obj.state[HERO], kick);
    else shoots(SHOOT_IN_AIR, obj.state[HERO], game.pad & DOWN && !more.charged ? SLANTING : FLYING);
    return true;
}

static void flies_on(void)
{
    if (obj.state[HERO] == JUMPS) chooses_height();
    else if (me.ledge != 0 && me.ledge-- && sy_taps_jump()) {
        jumps();
        return;
    }
    if (sy_taps_jump()) {
        if (jumped_again < AIR_JUMPS) {
            jumps_again();
            return;
        }
        if (richter_holds_down()) {
            dives();
            return;
        }
    }
    is_pulled_down();
    if (sy_comes_down()) return;
    hero_keeps_select();
    if (strikes_in_air()) return;
    steers();
    if (me.act != MA_FALLS && speed_y() > 0x100) shows(MA_FALLS);
}

static void blow_goes_on_in_air(void)
{
    bool shot = shoots_now();
    if (obj.state[HERO] == JUMPS) chooses_height();
    is_pulled_down();
    if (sy_comes_down()) return;
    if (shot) {
        if (holds_forward()) forward(me.fast ? RUN_SPEED : AIR_SPEED);
        else slows(0x10);
        ball_goes_on();
    } else {
        leg_hits(me.step);
        sy_meets_wall();
    }
    if (!me.over && !(sy_taps_jump() && (!shot || blow_time > IN_HAND + 1) && jumped_again < AIR_JUMPS)) return;
    sy_body_ends();
    sy_blade_away();
    if (!me.over) jumps_again();
    else sy_does(obj.state[HERO] == JUMPS ? JUMP : FALL, obj.state[HERO], 0, MA_FALLS, LIKE_JUMPING);
}

/* The throw in the air: the game's own act, by its own time, on her way through the air. */
static void throws_on_in_air(void)
{
    if (obj.state[HERO] == JUMPS) chooses_height();
    is_pulled_down();
    if (sy_comes_down()) return;
    if (holds_forward()) steers();
    else slows(0x10);
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    u8 state = obj.state[HERO];
    sy_does(state == JUMPS ? JUMP : FALL, state, 0, MA_FALLS, LIKE_JUMPING);
}

static void dives_on(void)
{
    if (me.body_hit) {
        jumps_off();
        return;
    }
    slows(0x10);
    is_pulled_down();
    if (sy_comes_down()) return;
    sy_meets_wall();
    hero_keeps_select();
    /* (wider than Symphony has it, or what the feet just miss would touch the rest of her in this game: it is 3 +- 6) */
    if (me.act == MA_DIVES) sy_body_strikes(11, 23, 16, 8);
    else sy_body_strikes(3, 24, 9, 8);
}

/* Off what she has hit she turns over backward, unless II is still held: then she goes on through it. */
static void kick_flies_on(void)
{
    enum { ENDS_BELOW = 0x266 };
    if (me.body_hit && !(me.raw & II)) {
        in_the_air(TUMBLE, MA_BOUNCES, LIKE_JUMPING);
        forward(-0x180);
        set_speed_y(HERO, -0x480);
        return;
    }
    slows(holds_back() ? 0x30 : 0x10);
    set_speed_y(HERO, speed_y() + 0x10);
    if (sy_comes_down()) return;
    if (sy_meets_wall() || far(speed_x()) < ENDS_BELOW) {
        int across = speed_x() / 2;
        in_the_air(TUMBLE, MA_TURNS_AWAY, LIKE_JUMPING);
        me.no_flight = 1;
        obj.left[HERO] ^= 1;
        set_speed_x(HERO, across);
        return;
    }
    sy_body_strikes(20, -3, 9, 9);
}

/* No way back into it, but another jump. */
static void tumbles_on(void)
{
    chooses_height();
    is_pulled_down();
    if (sy_comes_down()) return;
    sy_meets_wall();
    hero_keeps_select();
    if (sy_taps_jump() && jumped_again < AIR_JUMPS) jumps_again();
}

static void high_on(void)
{
    enum { UP_FOR = 0x1C, STUCK_FOR = 5 };
    me.time++;
    if (safe_for[HERO] < 4) safe_for[HERO] = 4;              /* nothing can hurt her */
    if (me.doing == BUMPED) {
        if (me.time <= STUCK_FOR) return;
    } else {
        if (!holds_forward()) slows(0x10);
        sy_meets_wall();
        if (sy_hits_ceiling(4)) {
            sy_body_ends();
            hero_stops();
            me.doing = BUMPED;
            me.time = 0;
            return;
        }
        sy_body_strikes(6, -29, 8, 12);
        if (me.doing == HIGH) {
            if (me.time <= UP_FOR) return;
            me.doing = HIGH_ENDS;
            set_speed_y(HERO, -0x600);
            return;
        }
        set_speed_y(HERO, speed_y() + 0x60);
        if (speed_y() <= 0x80) return;
    }
    sy_body_ends();
    sy_does(JUMP, JUMPS, 0, MA_FALLS, LIKE_JUMPING);
    me.no_flight = 1;
}

/* ---- a frame ---- */

/* The game has just put her into one of the five states: from here on it is hers. False: it stays the game's. */
static bool takes_over(void)
{
    u8 state = obj.state[HERO], step = obj.step[HERO];
    int up = speed_y(), across = speed_x();
    switch (state) {
    case STANDS:
        if (step != 0) return false;                         /* she throws */
        stands(MA_STANDS, across);
        return true;
    case WALKS:
        if (step != 0) return false;
        walks(false);
        return true;
    case CROUCHES:
        if (step == STRIKING || step == SLIDING) return false;
        crouches(DOWN_LOW, MA_CROUCHES, across);
        return true;
    case JUMPS:
    case FALLS:
        if (step > STRIKING) return false;                   /* an item crash */
        if (step == STRIKING) return true;
        me.fast = 0;
        if (state == FALLS) {
            sy_does(FALL, FALLS, 0, MA_FALLS, LIKE_JUMPING);
            me.ledge = 0;
            return true;
        }
        bool jumped = (obj.act[HERO] == ACT_JUMP || obj.act[HERO] == ACT_JUMP_UP) && up <= -0x480;
        in_the_air(JUMP, !jumped ? MA_FALLS : across ? MA_JUMPS : MA_JUMPS_UP, LIKE_JUMPING);
        me.no_flight = !jumped;
        if (jumped) {
            jumped_again = 0;
            set_speed_y(HERO, JUMP_SPEED);
        }
        return true;
    }
    return false;
}

static void goes_on(void)
{
    if (!sy_mine()) {                                        /* (only a throw in the air can be here and not hers) */
        throws_on_in_air();
        return;
    }
    switch (me.doing) {
    case REST: rests(); break;
    case WALK: case RUN: walks_on(); break;
    case DOWN_LOW: case GET_UP: is_down(); break;
    case SLIDE: case ROLL: slides_on(); break;
    case STEP_BACK: steps_back_on(); break;
    case KICK: case KICK_LOW: case SHOOT: case SHOOT_LOW: blow_goes_on(); break;
    case JUMP: case FALL: flies_on(); break;
    case KICK_IN_AIR: case SHOOT_IN_AIR: blow_goes_on_in_air(); break;
    case DIVE: dives_on(); break;
    case HIGH: case HIGH_ENDS: case BUMPED: high_on(); break;
    case FLY: kick_flies_on(); break;
    case TUMBLE: tumbles_on(); break;
    }
    if (!sy_mine() || !me.over) return;
    for (unsigned n = 0; n < sizeof THEN / sizeof *THEN; n++) {
        if (THEN[n].act != me.act) continue;
        shows(THEN[n].then);
        return;
    }
}

/* While the strong shot fills up it shines in her hand. */
static void shown(void)
{
    if (me.body || shoots_now()) return;
    if (charge < FILLS) {
        sy_blade_away();
        return;
    }
    aims = obj.state[HERO] == CROUCHES && me.doing != GET_UP ? CROUCHED : STANDING;
    in_her_hand(charge < FULL ? MA_SHOT_BALL + 1 + (game.frame >> 2) % 3 : MA_SHOT_BIG + (game.frame >> 1) % 8, 0, 0);
}

/* ---- how she looks ---- */

/* The picture that stands for each of the game's Richter. There are none of her on stairs: they are put together from
 * others. */
static const u8 STANDS_FOR[0x7B] = {
    [0x01] = MA(47), MA(47), MA(47), MA(24), MA(26), MA(27), MA(28), MA(30), MA(31), MA(33), MA(35), MA(102), MA(101), MA(71), MA(97),
    [0x10] = MA(98), MA(21), MA(81), MA(79), MA(99),
    [0x15] = MA(28), MA(160), MA(102), MA(27), MA(28), MA(160), MA(102), MA(27),         /* up stairs */
    [0x1D] = MA(24), MA(31), MA(94), MA(29), MA(24), MA(31), MA(94), MA(29),             /* down stairs */
    [0x25] = MA(145), MA(145), MA(146), MA(147), MA(147), MA(146), MA(145),
    [0x2C] = MA(185), MA(186), MA(187), MA(188), MA(189), MA(191), MA(47), MA(47),
    [0x34] = MA(145), MA(145), MA(146), MA(147), MA(147), MA(146), MA(145),
    [0x3B] = MA(145), MA(145), MA(146), MA(147), MA(147), MA(146), MA(145),
    [0x42] = MA(143), MA(144), MA(147), MA(111), MA(120), MA(47), MA(191), MA(27), MA(102),
    [0x4B] = MA(47), MA(47), MA(47), MA(47), MA(47), MA(47),
    [0x51] = MA(112), MA(121), MA(136), MA(138), MA(146), MA(147), MA(143), MA(143), MA(143), MA(47), MA(47),
    [0x5C] = MA(146), MA(145), MA(146), MA(145), MA(146), MA(145),
    [0x62] = MA(120), MA(121), MA(138), MA(302), MA(47), MA(47),
    [0x68] = MA(120), MA(262), MA(264), MA(265), MA(263), MA(264), MA(265), MA(263), MA(264), MA(265),
    [0x72] = MA(109), MA(146), MA(147), MA(147), MA(145), MA(147), MA(146), MA(145),
};

/* She leaves shadows behind as she goes. */
static bool leaves_shadows(void)
{
    if (!sy_mine()) return obj.state[HERO] == JUMPS && obj.step[HERO] > STRIKING;        /* an item crash */
    switch (me.doing) {
    case RUN: return me.run_for > 5;
    case SLIDE: case ROLL: case STEP_BACK: case JUMP: case FALL: case DIVE: case HIGH: case HIGH_ENDS: case FLY: case TUMBLE: return true;
    }
    return false;
}

const SymphonyMoves MARIA_MOVES = {
    .stands_for = STANDS_FOR, .stands_for_n = sizeof STANDS_FOR / sizeof *STANDS_FOR, .reads_pad = follows_commands,
    .takes_over = takes_over, .goes_on = goes_on, .always = charges, .shown = shown, .lands = lands,
    .leaves_shadows = leaves_shadows, .whips = whips, .without_whip = true,
};
