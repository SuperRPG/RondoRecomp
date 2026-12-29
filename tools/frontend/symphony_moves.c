/* Symphony's Richter: what he does, and how he is drawn. See symphony.h.
 *
 * The game's own Richter is still there: his place in RAM, his state (standing, walking, crouching, jumping, falling), a
 * picture of his for each of the other's, by which the game takes his size and loads his tiles. Enemies, doors and
 * scenes see nothing else. What is new is only what he does in those five states, once a frame, in place of the
 * game's routine for it (hero_does). Stairs, hits, item crashes, scenes and his death stay the game's, and so do the whip
 * and all he throws: then he only looks different, each of his pictures having one that stands for it.
 *
 * While he does something of this file, obj.act has MINE set, which no act of the game has. As soon as the game puts
 * him to something else, that is over by itself.
 *
 * The rules are Symphony's, in pixels and frames, which both games count alike. */
#include "symphony.h"                /* (before the game's names for its RAM, which are common words) */

#include "pce/state.h"
#include "pce/video.h"

#include "../../decomp/src/weapons/weapons.h"

enum { MINE = 0x80 };
enum Doing {
    NOTHING, REST, WALK, RUN, GO_DOWN, CROUCH, GET_UP, SLIDE,        /* on the ground */
    JUMP, FALL, FLIP, KICK, TURN_AWAY, RISE, RISE_ENDS, BUMPED,      /* in the air */
    DASH,
};

enum { SHADES = 7, SHADE_EVERY = 3, SHADE_LASTS = SHADES * SHADE_EVERY };

/* goes with save states; all 0: nothing */
static struct {
    uint8_t doing, act, step;        /* enum Doing; the pictures (enum SymphonyAct), and how far in them he is */
    uint8_t fresh, over;             /* the act has just been started; its last picture has been shown for its time */
    uint16_t wait;                   /* frames the picture stays */
    uint8_t picture, like;           /* and the game's own that stands for it */
    uint8_t state;                   /* obj.state while he does it */
    uint8_t raw, taps;               /* the pad itself, and what has just been pressed on it */
    uint8_t fast;                    /* jumped out of a run */
    uint8_t may_flip, no_flight, bumped;     /* a jump: straight up; its height isn't his to choose; the ceiling was hit */
    uint8_t ledge;                   /* frames in which a jump is still possible after the ground has gone */
    uint8_t tap_left, tap_wait;      /* the last way he walked, and frames to tap it again for a run */
    uint8_t run_for;
    uint8_t dash_step, dash_wait, rise_step, rise_wait;      /* how much of a command is in, and time for the next of it */
    uint8_t time;
    uint8_t body, body_rests, body_hit;      /* he strikes with himself; not just now, having hit something; he has */
    int16_t from_y;                  /* where a jump began */
    uint8_t shade_wait, shade_next, last_frame, room;
    struct { int16_t x, y; uint8_t picture, left, age, behind; } shade[SHADES];
} me;

static bool on, run_held;

/* ---- his pictures ---- */

static bool mine(void)
{
    return obj.act[HERO] >= MINE && obj.state[HERO] == me.state && me.doing != NOTHING;
}

/* `like`: the picture of the game's that stands for all of these */
static void does(u8 doing, u8 state, u8 step, u8 act, u8 like)
{
    me.doing = doing;
    me.state = state;
    me.act = act;
    me.step = 0;
    me.fresh = 1;
    me.over = 0;
    me.wait = symphony_act(act)[0].frames;
    me.picture = symphony_act(act)[0].picture;
    obj.state[HERO] = state;
    obj.step[HERO] = step;
    obj.act[HERO] = MINE | doing;
    act_step[HERO] = 0;
    obj.wait[HERO] = 0xFF;
    obj.picture[HERO] = me.like = like;
}

static void goes_to_step(u8 step)
{
    const SymphonyStep *s = symphony_act(me.act);
    if (s[step].frames == SYMPHONY_STAYS) {
        me.over = 1;
        return;
    }
    if (s[step].frames == 0) step = s[step].picture;
    me.step = step;
    me.wait = s[step].frames;
    me.picture = s[step].picture;
}

static void next_picture(void)
{
    if (me.fresh) me.fresh = 0;
    else if (!me.over && --me.wait == 0) goes_to_step(me.step + 1);
}

/* The game goes on with him as if he had been its own all the time. (Its tables may not be in memory.) */
static void gives_back(void)
{
    enum { ACT_WALK = 0, ACT_STAND = 1, ACT_CROUCH = 0x0C, ACT_FALL = 0x10, NOT_THIS_JUMP = 0x80 };
    u8 state = obj.state[HERO];
    if (obj.act[HERO] < MINE) return;
    me.doing = NOTHING;
    obj.act[HERO] = state == WALKS ? ACT_WALK : state == CROUCHES ? ACT_CROUCH : state == JUMPS || state == FALLS ? ACT_FALL : ACT_STAND;
    act_step[HERO] = 0;
    obj.wait[HERO] = 1;
    if (state <= FALLS) obj.step[HERO] = 0;
    if (state == JUMPS) {
        hero.backflip = NOT_THIS_JUMP;
        hero.has_turned = 1;
    }
}

/* ---- speed ---- */

static int speed_x(void) { return (s16)(obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO]); }
static int speed_y(void) { return (s16)(obj.speed_y[HERO] << 8 | obj.speed_y_part[HERO]); }
static void forward(int speed) { set_speed_x(HERO, obj.left[HERO] ? -speed : speed); }
static void slows(int by)
{
    int v = speed_x();
    set_speed_x(HERO, v > by ? v - by : v < -by ? v + by : 0);
}
static int far(int speed) { return speed < 0 ? -speed : speed; }

/* The side he is to go to, and he faces it. False: none. */
static bool faces_way(void)
{
    if (!(game.pad & SIDES)) return false;
    obj.left[HERO] = !(game.pad & RIGHT);
    return true;
}
static bool holds_back(void) { return game.pad & (obj.left[HERO] ? RIGHT : LEFT); }
static bool holds_forward(void) { return game.pad & (obj.left[HERO] ? LEFT : RIGHT); }

/* A wall as far as he gets in this frame: that is how far he goes, then. (The game looks for one where he is, which
 * does for its speeds.) */
static bool meets_wall(void)
{
    int speed = speed_x();
    if (speed == 0) return false;
    bool left = speed < 0, none = true;
    u8 state = obj.state[HERO], x = obj.x[HERO];
    obj.state[HERO] = STANDS;                                /* (so all of his height counts) */
    for (int n = 1; none && n <= (far(speed) + 0xFF) >> 8; n++) {
        int at = left ? x - n : x + n;
        if (at < 0 || at > 0xFF) break;
        obj.x[HERO] = at;
        richter_at_wall(left, &none);
        if (!none) set_speed_x(HERO, left ? -(n - 1) * 0x100 : (n - 1) * 0x100);
    }
    obj.x[HERO] = x;
    obj.state[HERO] = state;
    return !none;
}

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

static void reads_pad(void)
{
    u8 raw = scripted_for[HERO] != 0 ? 0 : pads_held[0];
    me.taps = raw & ~me.raw;
    me.raw = raw;
    follows_commands();
    if (me.tap_wait != 0) me.tap_wait--;
}

/* The game counts a jump two frames after it was pressed, he at once. */
static bool taps_jump(void) { return me.taps & I; }

/* ---- a blow with all of him: the slide, the kick, the dash, the rise ----
 *
 * To what it hits it is the whip, so it does as much harm. It is an object in the whip's slot that isn't seen. */

static void body_ends(void)
{
    if (me.body && obj.kind[WHIP_SLOT] == 0) object_clear(WHIP_SLOT);
    me.body = 0;
    me.body_rests = 0;
    me.body_hit = 0;
}

/* What came of the last frame's. After a hit it does nothing for a while, and what was hit can't hurt him. */
static void body_has_hit(void)
{
    enum { RESTS = 12 };
    if (!me.body) return;
    if (obj.kind[WHIP_SLOT] != 0) {
        me.body = 0;
        return;
    }
    u8 what = obj.hit[WHIP_SLOT];
    obj.hit[WHIP_SLOT] = 0;
    if (what < WEAPONS_END || obj.side[what] < AN_ENEMY) return;
    whip_makes_spark(WHIP_SLOT);
    me.body_hit = 1;
    me.body_rests = RESTS;
    if (safe_for[HERO] < RESTS + 4) safe_for[HERO] = RESTS + 4;
}

/* The middle of what strikes, from his own, and half its size. */
static void body_strikes(int ahead, int down, u8 half_w, u8 half_h)
{
    if (!me.body) {
        object_clear(WHIP_SLOT);
        me.body = 1;
    }
    if (me.body_rests != 0) me.body_rests--;
    obj.side[WHIP_SLOT] = me.body_rests == 0;
    obj.weapon[WHIP_SLOT] = AS_WHIP;
    obj.left[WHIP_SLOT] = obj.left[HERO];
    set_x(WHIP_SLOT, AT_X(HERO));
    set_y(WHIP_SLOT, AT_Y(HERO));
    obj.box_x[WHIP_SLOT] = ahead;
    obj.box_y[WHIP_SLOT] = down;
    obj.box_w[WHIP_SLOT] = half_w;
    obj.box_h[WHIP_SLOT] = half_h;
}

/* ---- on the ground ---- */

enum { WALK_SPEED = 0x140, RUN_SPEED = 0x240, FAST = 0x580 };
enum { LIKE_STANDING = 0x01, LIKE_WALKING = 0x04, LIKE_CROUCHING = 0x0E, LIKE_JUMPING = 0x12, LIKE_ROLLED_UP = 0x14,
       LIKE_FLIPPING = 0x54, LIKE_LOOKING_UP = 0x47 };
enum { ON_FOOT = 0, STRIKING = 1, SLIDING = 2, GOING_DOWN = 3, GETTING_UP = 4 };     /* obj.step */

static void falls(int speed_kept);
static void jumps(void);
static void rises(void);

static void stands(u8 act, int speed)
{
    richter_stands_still();
    set_speed_x(HERO, speed);
    does(REST, STANDS, ON_FOOT, act, act == SY_LOOKS_UP ? LIKE_LOOKING_UP : LIKE_STANDING);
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
    does(runs ? RUN : WALK, WALKS, ON_FOOT, runs ? SY_RUNS : SY_WALKS, LIKE_WALKING);
    forward(runs ? RUN_SPEED : WALK_SPEED);
}

/* A way is held: the same as a moment ago, and he runs. */
static bool wants_run(void)
{
    return run_held || (me.tap_wait != 0 && me.tap_left == obj.left[HERO] && !(game.pad_before & SIDES));
}

static void crouches(u8 doing, u8 act, int speed)
{
    richter_forgets_buttons();
    hero.attack = 0;
    set_speed_y(HERO, 0);
    set_speed_x(HERO, speed);
    does(doing, CROUCHES, doing == CROUCH ? ON_FOOT : doing == GET_UP ? GETTING_UP : GOING_DOWN, act, LIKE_CROUCHING);
}

static void slides(void)
{
    faces_way();
    richter_forgets_buttons();
    body_ends();
    set_speed_y(HERO, 0);
    does(SLIDE, CROUCHES, SLIDING, SY_SLIDES, LIKE_CROUCHING);
    forward(FAST);
    richter_raises_dust();
    play_sound(3);
}

static void dashes(void)
{
    faces_way();
    richter_forgets_buttons();
    body_ends();
    me.dash_step = 0;
    set_speed_y(HERO, 0);
    does(DASH, STANDS, STRIKING, SY_DASHES, LIKE_STANDING);
    forward(FAST);
    richter_raises_dust();
    play_sound(3);
}

/* Is there ground, no further down than a slope takes it? He goes onto it. */
static bool on_ground(int slope)
{
    u8 foot;
    int y = AT_Y(HERO);
    for (int n = 0; n <= slope; n++) {
        hero_feels_ground(RICHTER_FEET);
        if (hero_finds_ground(&foot) && hero_lands_there(foot, RICHTER_FEET)) {
            richter_comes_up_by(foot);
            return true;
        }
        add_y(HERO, 1);
    }
    set_y(HERO, y);
    return false;
}

/* a throw, a crash, the whip, or the dash */
static bool strikes(bool crouched)
{
    if (richter_starts_crash()) {
        gives_back();
        richter_crash();
        return true;
    }
    if (!richter_wants_strike()) return false;
    if (me.dash_step == 3 && hero.attack == 0) {
        dashes();
        return true;
    }
    gives_back();
    if (crouched) richter_strikes_crouched();
    else richter_strikes();
    return true;
}

/* What he does out of standing, walking and running. */
static bool does_else(void)
{
    u8 foot;
    if (taps_jump()) {
        if (me.rise_step == 2) rises();
        else if (richter_holds_down()) slides();
        else jumps();
        return true;
    }
    if (strikes(false)) return true;
    if (richter_finds_stairs(&foot)) {
        gives_back();
        richter_to_stairs(foot);
        return true;
    }
    if (!richter_holds_down()) return false;
    crouches(GO_DOWN, SY_GOES_DOWN, 0);
    return true;
}

static void rests(void)
{
    if (!on_ground(0)) {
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
    if (!on_ground(runs ? 4 : 2)) {
        falls(runs ? speed_x() : 0);
        return;
    }
    if (does_else()) return;
    me.tap_left = obj.left[HERO];
    me.tap_wait = TAP_TIME;
    if (!faces_way()) {
        if (runs && me.run_for >= SKIDS_AFTER && !meets_wall()) {
            richter_raises_dust();
            stands(SY_STOPS_RUNNING, speed_x());
        } else {
            stands(SY_STANDS, 0);
        }
        return;
    }
    if (!runs && run_held) {
        walks(true);
        return;
    }
    if (runs && me.run_for < 0xFF) me.run_for++;
    forward(runs ? RUN_SPEED : WALK_SPEED);
}

static void is_down(void)
{
    if (!on_ground(speed_x() ? 4 : 0)) {
        falls(0);
        return;
    }
    slows(0x20);
    meets_wall();
    if (taps_jump()) {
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
    if (me.step < NEARLY_OVER && meets_wall()) {
        goes_to_step(NEARLY_OVER);
        me.fresh = 1;
        if (far(speed_x()) > 0x200) set_speed_x(HERO, speed_x() < 0 ? -0x200 : 0x200);
        richter_raises_dust();
    }
    if (!on_ground(6)) {
        falls(speed_x() / 2);
        return;
    }
    if (me.step >= 5 && taps_jump() && richter_holds_down()) {
        slides();
        return;
    }
    if (me.step < 5 && taps_jump()) {
        kicks();
        return;
    }
    if (richter_starts_crash()) {
        gives_back();
        richter_crash();
        return;
    }
    slows(0x20);
    meets_wall();
    if (me.over) {
        crouches(CROUCH, SY_CROUCHES, speed_x());
        return;
    }
    if (me.step >= 2 && me.step <= 7) body_strikes(0x14, 0x0C, 9, 9);
    else if (me.body) obj.side[WHIP_SLOT] = 0;
}

/* For most of it nothing below is needed. */
static void dashes_on(void)
{
    enum { ENDS = 18 };                                      /* steps of the dash */
    bool ground = on_ground(6);
    slows(0x1C);
    if (me.over) {
        stands(SY_STANDS, 0);
        return;
    }
    if (me.step >= ENDS && !ground) {
        falls(0);
        return;
    }
    meets_wall();
    if (ground && me.step == ENDS && me.fresh) richter_raises_dust();
    if (me.step < ENDS) body_strikes(0, 0, 20, 20);
    else body_ends();
}

/* ---- in the air ---- */

enum { JUMP_SPEED = -0x570, AIR_SPEED = 0x140, FALL_SPEED = 0xC0, FASTEST = 0x700 };
enum { ACT_JUMP = 2, ACT_JUMP_UP = 0x0A };                   /* the game's own */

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
    does(doing, JUMPS, 0, act, like);
}

static void jumps(void)
{
    bool fast = me.doing == RUN || (me.doing == FALL && me.fast), way = faces_way();
    body_ends();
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
    body_ends();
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
    body_ends();
    richter_forgets_buttons();
    hero.has_turned = 1;
    does(FALL, FALLS, 0, SY_FALLS, LIKE_JUMPING);
    me.fast = runs;
    me.ledge = from_slide || was_down ? 0 : CAN_STILL_JUMP;
    me.may_flip = 0;
    me.bumped = 0;
    set_speed_x(HERO, speed_kept);
    set_speed_y(HERO, 0x200);
}

static void kicks(void)
{
    body_ends();
    set_y(HERO, AT_Y(HERO) - 4 < 0 ? 0 : AT_Y(HERO) - 4);
    in_the_air(KICK, SY_KICKS, LIKE_ROLLED_UP);
    me.fast = 0;
    me.no_flight = 1;
    forward(FAST);
    set_speed_y(HERO, -0x200);
    play_sound(3);
}

static void rises(void)
{
    faces_way();
    richter_forgets_buttons();
    body_ends();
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
}

/* His feet touch the ground. */
static void lands(u8 foot)
{
    int down = speed_y(), across = speed_x();
    u8 was = me.doing;
    if (obj.step[HERO] == STRIKING) {                        /* the blow goes on, on the ground */
        gives_back();
        obj.step[HERO] = STRIKING;
        richter_lands(foot);
        return;
    }
    richter_comes_up_by(foot);
    hero.whip_has_hit = 0;
    hero.backflip = 0;
    body_ends();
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

/* On his way up nothing below him counts; only where a slope rises faster than he does it takes him along. (The
 * game's Richter never gets far into one before he comes down again.) */
static void goes_over_slope(void)
{
    enum { NOT_FROM_BELOW = 10 };                            /* pixels he can be in it */
    if (far(speed_x()) <= -speed_y()) return;
    for (int n = 0; n < 2; n++) {
        hero_feels_ground(RICHTER_FEET);
        u8 at = hero.ground[0];
        if (!(at & (SLOPE | SOLID)) || hero.sunk[0] > NOT_FROM_BELOW) return;
        if (!(at & SLOPE)) {                                 /* below its surface: is that right above? */
            int above = AT_Y(HERO) + 22 - hero.sunk[0] - 1;
            tmp[0] = hero_foot(0, RICHTER_FEET, NULL, NULL) + obj.x[HERO];
            if (above < 0 || !(hero_probe_below(above, above >> 8) & SLOPE)) return;
        }
        richter_comes_up_by(0);
        if (at & SLOPE) return;
        set_y(HERO, AT_Y(HERO) - 1);
    }
}

/* On his way down: the ground, or stairs? */
static bool comes_down(void)
{
    u8 foot;
    if (speed_y() < 0) {
        goes_over_slope();
        return false;
    }
    hero_feels_ground(RICHTER_FEET);
    if (hero_finds_ground(&foot) && hero_lands_there(foot, RICHTER_FEET)) {
        lands(foot);
        return true;
    }
    bool here = hero_catches_stairs();
    if (here || richter_catches_stairs_below()) {
        body_ends();
        gives_back();
        if (here) richter_onto_stairs();
        else richter_onto_stairs_below();
        return true;
    }
    richter_splashes();
    return false;
}

static void is_pulled_down(void)
{
    int v = speed_y();
    bool floats = obj.state[HERO] == JUMPS && !me.no_flight && !me.bumped && (me.raw & I) && v > -0x20 && v < 0x60;
    v += floats ? 0x0B : 0x38;
    set_speed_y(HERO, v > FASTEST ? FASTEST : v);
}

/* Nothing stops this game's Richter on his way up: he only never jumps high enough for it to matter. Where the other
 * gets higher than that, a ceiling is one. */
static bool hits_ceiling(int free)
{
    if (speed_y() >= 0 || me.from_y - AT_Y(HERO) < free) return false;
    return AT_Y(HERO) <= 8 || !richter_room_above();
}

/* Letting go of the button ends the way up. */
static void chooses_height(void)
{
    enum { AS_HIGH_AS_ITS_OWN = 0x32 };
    if (!me.no_flight && speed_y() < -0x100 && !(me.raw & I)) set_speed_y(HERO, -0x100);
    if (speed_y() < -0x100 && hits_ceiling(AS_HIGH_AS_ITS_OWN)) {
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
        if (me.ledge != 0 && me.ledge-- && taps_jump()) {
            jumps();
            return;
        }
    } else {
        chooses_height();
    }
    if (me.rise_step == 2 && taps_jump()) {
        rises();
        return;
    }
    is_pulled_down();
    if (comes_down()) return;
    hero_keeps_select();
    if (richter_wants_strike()) {
        gives_back();
        richter_strikes_in_air();
        return;
    }
    slows(0x10);
    if (me.may_flip && me.step < 2 && taps_jump() && !(game.pad & SIDES)) {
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
    if (comes_down()) return;
    slows(0x10);
    if (act_step[HERO] < TURNS_UNTIL || holds_forward()) steers();
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    u8 state = obj.state[HERO];
    does(state == JUMPS ? JUMP : FALL, state, 0, SY_COMES_DOWN, LIKE_JUMPING);
}

/* No way back into it: the flip, and what is left of a kick. */
static void flips_on(void)
{
    is_pulled_down();
    if (comes_down()) return;
    meets_wall();
    hero_keeps_select();
    if (me.doing == TURN_AWAY && richter_wants_strike()) {
        gives_back();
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
    if (comes_down()) return;
    if (meets_wall() || far(speed_x()) < SPEED_OF_KICK) {
        body_ends();
        obj.left[HERO] ^= 1;
        set_speed_x(HERO, speed_x() / 2);
        does(TURN_AWAY, JUMPS, 0, SY_TURNS_AWAY, LIKE_JUMPING);
        return;
    }
    body_strikes(0x14, me.step == 0 ? 0 : 12, 9, 9);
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
        if (hits_ceiling(4)) {
            body_ends();
            hero_stops();
            me.doing = BUMPED;
            me.time = 0;
            return;
        }
        body_strikes(0x0C, -0x1A, 12, 12);
        if (me.doing == RISE) {
            if (me.time <= UP_FOR) return;
            me.doing = RISE_ENDS;
            set_speed_y(HERO, -0x600);
            return;
        }
        set_speed_y(HERO, speed_y() + 0x60);
        if (speed_y() <= 0x80) return;
    }
    body_ends();
    does(JUMP, JUMPS, 0, SY_FALLS, LIKE_JUMPING);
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
        else does(FALL, FALLS, 0, SY_FALLS, LIKE_JUMPING);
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
    if (!mine()) {                                           /* (only a blow in the air can be here and not his) */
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

static bool moves(void)
{
    reads_pad();
    if (!mine()) {
        body_ends();
        me.doing = NOTHING;
        if (obj.act[HERO] >= MINE) obj.act[HERO] = 1;        /* (hit in the middle of it) */
    }
    if (hero.in_scene || game.demo != 0) {
        gives_back();
        return false;
    }
    if (hero.fell_out || hero.on_stairs) return false;
    if (!mine() && !takes_over()) return false;
    body_has_hit();
    goes_on();
    if (mine()) {
        next_picture();
        obj.picture[HERO] = me.like;                         /* (a scene may have hidden him) */
    }
    return true;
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
enum { CRASHES = 0x69, CRASHES_TOO = 0x6B };                 /* these the game has 8 pixels lower */

enum { DEMO = 3, PLAY = 5, OVER = 7 };                        /* game.mode; before DEMO the logo and the title */
static bool is_richter(void)
{
    return (game.mode == PLAY || game.mode == DEMO || game.mode == OVER) && game.character == 0 && game.hero_loaded == 0;
}
static bool is_he(void) { return third_hero != 0 && is_richter(); }

/* He leaves shadows behind. */
static bool leaves_shadows(void)
{
    if (mine()) return me.doing == RUN || me.doing == SLIDE || me.doing == KICK || me.doing == DASH || me.doing == RISE || me.doing == RISE_ENDS;
    return obj.state[HERO] == JUMPS && obj.step[HERO] > STRIKING;        /* an item crash */
}

/* where a picture of his goes: its top left corner, from his place */
static int picture_x(const SymphonyPicture *p, bool left) { return left ? -p->x - p->w - 1 : p->x + 1; }
static int picture_y(const SymphonyPicture *p, bool low) { return p->y + (low ? 6 : -2); }

static int camera_x(void) { return (s16)(layers.x_page[0] << 8 | layers.x[0]); }
static int camera_y(void) { return (s16)(layers.y_page[0] << 8 | layers.y[0]); }

static void shadows(u8 picture)
{
    if (me.room != game.room) {
        me.room = game.room;
        for (int n = 0; n < SHADES; n++) me.shade[n].picture = 0;
    }
    if (me.last_frame != game.frame) {
        me.last_frame = game.frame;
        for (int n = 0; n < SHADES; n++)
            if (me.shade[n].picture && ++me.shade[n].age >= SHADE_LASTS) me.shade[n].picture = 0;
        if (me.shade_wait != 0) me.shade_wait--;
        if (picture && leaves_shadows() && me.shade_wait == 0) {
            int n = me.shade_next;
            me.shade[n].x = camera_x() + AT_X(HERO);
            me.shade[n].y = camera_y() + AT_Y(HERO);
            me.shade[n].picture = picture;
            me.shade[n].left = obj.left[HERO] != 0;
            me.shade[n].behind = obj.behind[HERO] & 0x80;
            me.shade[n].age = 0;
            me.shade_next = (n + 1) % SHADES;
            me.shade_wait = SHADE_EVERY;
        }
    }
    /* the newest first: it is in front */
    for (int k = 1; k <= SHADES; k++) {
        int n = (me.shade_next + SHADES - k) % SHADES;
        const SymphonyPicture *p = symphony_picture(me.shade[n].picture);
        if (!p || me.shade[n].age == 0) continue;
        int x = (s16)(me.shade[n].x - camera_x()), y = (s16)(me.shade[n].y - camera_y());
        if (x < -512 || x > 768 || y < -128 || y > 384) continue;
        vdc_shade(y + 0x40 + picture_y(p, false), x + 0x20 + picture_x(p, me.shade[n].left), me.shade[n].picture,
                  (me.shade[n].left ? 0x0800 : 0) | (0x80 ^ me.shade[n].behind), 1 + me.shade[n].age / SHADE_EVERY);
    }
}

static bool looks(u8 x, HeroLook *look)
{
    if (!is_he() || (x != HERO && x < WEAPONS_END)) return false;
    bool in_move = x == HERO && mine();
    u8 his = obj.picture[x], picture = in_move ? me.picture : his < sizeof STANDS_FOR ? STANDS_FOR[his] : 0;
    const SymphonyPicture *p = symphony_picture(picture);
    if (x == HERO) shadows(p ? picture : 0);
    if (!p) return true;
    look->picture = picture;
    look->x = picture_x(p, obj.left[x] != 0);
    look->y = picture_y(p, !in_move && his >= CRASHES && his <= CRASHES_TOO);
    return true;
}

/* ---- */

void symphony_moves_go_with_states(void) { pce_add_state_extra(&me, sizeof me); }

/* ---- among those to choose from ---- */

const char *const SYMPHONY_NAMES[3] = {"RICHTER", "MARIA", "SYMPHONY"};

static void at_work_on(const Pce *p)
{
    G = (Pce *)p;
    ram = G->wram;
}

/* a picture of the port's on a file's page: one of his, or a plate */
static bool on_page(u8 picture, bool left, HeroLook *look)
{
    look->picture = picture;
    if (picture >= THIRD_PLATE) {
        look->x = -32;
        look->y = -7;
        return picture < THIRD_PLATE + SYMPHONY_PLATES;
    }
    const SymphonyPicture *p = symphony_picture(picture);
    if (!p) return false;
    look->x = picture_x(p, left);
    look->y = p->y;
    return true;
}

/* He can no longer be chosen, and a file's page has him: it is this game's Richter there. */
static void leaves_page(void)
{
    enum { FILE_MENU = 4, MENU_BANK = 0x6A, FILE_HERO = 0x1DE0, IN_FRONT = 0x1F, BEHIND = 0x3F, PAIR = 0x33, PLATE = 0x34, FIGURES = 4, SAYS_RICHTER = 0x38, RICHTER_WAITS = 0x23 };
    if (game.mode != FILE_MENU || (obj.sheet[IN_FRONT] != PORT_SHEET && obj.sheet[BEHIND] != PORT_SHEET && obj.sheet[PLATE] != PORT_SHEET)) return;
    obj.sheet[IN_FRONT] = obj.picture[IN_FRONT] = 0;
    obj.sheet[BEHIND] = obj.picture[BEHIND] = 0;
    obj.x[PAIR] = obj.x[PLATE];
    obj.x_page[PAIR] = obj.x_page[PLATE];
    if (obj.v1[PAIR]) {                                      /* the two were dark (third_hero.c): he was the chosen one */
        obj.v1[PAIR] = 0;
        obj.picture[PAIR] = RICHTER_WAITS;
        obj.param[PAIR] = obj.timer[PAIR] = PLAYS_RICHTER;
        obj.anim_wait[PAIR] = obj.anim_at[PAIR] = 0;
    }
    if (obj.sheet[PLATE] == PORT_SHEET) {
        obj.sheet[PLATE] = FIGURES;
        obj.picture[PLATE] = SAYS_RICHTER;
        obj.palette[PLATE] = 0;
    }
    u8 *menu = G->page[MENU_BANK];
    for (int file = 0; menu && file < 3; file++)
        if (menu[FILE_HERO + file] == PLAYS_THIRD) menu[FILE_HERO + file] = PLAYS_RICHTER;
}

bool symphony_can_be_chosen(void) { return third_hero_ready; }

int symphony_who_plays(const Pce *p)
{
    at_work_on(p);
    return who_plays();
}

bool symphony_plays(const Pce *p) { return symphony_who_plays(p) == PLAYS_THIRD; }

int symphony_next(int player, bool maria, int way) { return next_player((u8)player, maria, way); }

int symphony_at_game_over(const Pce *p)
{
    enum { MENU_WORKS = 5, PLAYER_CHANGE = 2 };
    at_work_on(p);
    return third_hero_ready && game.mode == OVER && game.phase == MENU_WORKS && game.choice == PLAYER_CHANGE && player_wanted < PLAYERS ? player_wanted : -1;
}

void symphony_change(int player) { player_asked = player < 0 ? NO_PLAYER : (u8)player; }
bool symphony_changing(void) { return player_asked != NO_PLAYER; }

void symphony_state_loaded(Pce *p)
{
    at_work_on(p);
    if (third_hero_ready && is_richter() && mine()) third_hero = 1;
}

/* ---- */

void symphony_moves_on(Pce *p, bool ready, bool run)
{
    at_work_on(p);
    third_hero_ready = ready;
    third_hero_stands = ready ? symphony_stands : NULL;
    port_picture = ready ? on_page : NULL;
    if (game.mode <= DEMO) third_hero = 0;                   /* the title, and the recordings it plays, are for the others */
    on = ready && third_hero != 0;
    run_held = run;
    hero_looks = on ? looks : NULL;
    hero_does = on ? moves : NULL;
    if (!ready) leaves_page();
    /* another one, or a state from a time when it was he */
    if (!on && is_richter() && obj.act[HERO] >= MINE && obj.state[HERO] <= FALLS) gives_back();
}
