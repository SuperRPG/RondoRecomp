/* Symphony's Alucard: his moves. See symphony_moves.c.
 *
 * II swings his sword, wherever he is, up and II throws the subweapon. In the air I jumps once more, and after that down
 * and I is the dive kick, off what it hits he bounces. The Run control, or down and I, is his step back. Down, up, then I
 * is the high jump. He walks as fast at once as he ever does, and stands as soon as he is let go: his cape takes its time.
 *
 * The rules are Symphony's, in pixels and frames, which both games count alike. */
#include "symphony_moves.h"

enum Doing {
    REST = 1, WALK, DOWN_LOW, GET_UP, STEP_BACK,             /* on the ground */
    SWING, SWING_LOW,
    JUMP, FALL, DIVE, HIGH, HIGH_ENDS, BUMPED, SWING_IN_AIR,         /* in the air */
};
#define jumped_again more.jumps
#define which_swing more.what
#define swing_time more.time                                 /* on stairs: frames since it began */

/* What comes after an act that is over; none: its last picture stays. */
static const u8 THEN[SY_ALUCARD_ACTS] = {
    [AL_STANDS] = AL_STILL, [AL_STILL] = AL_TURNS_AWAY, [AL_TURNS_AWAY] = AL_WAITS,
    [AL_STARTS_WALKING] = AL_WALKS_IN, [AL_WALKS_IN] = AL_WALKS, [AL_WALKS] = AL_WALKS, [AL_TURNS] = AL_TURNED, [AL_TURNED] = AL_WALKS,
    [AL_STOPS] = AL_STANDS, [AL_LANDS] = AL_STANDS, [AL_BACKDASHES] = AL_STOPS,
    [AL_JUMPS_UP] = AL_RISES, [AL_LEANS] = AL_JUMPS, [AL_JUMPS] = AL_JUMPS, [AL_STRAIGHTENS] = AL_RISES, [AL_STARTS_TO_FALL] = AL_FALLS,
};

/* Another act for what he does already. */
static void shows(u8 act) { sy_does(me.doing, me.state, obj.step[HERO], act, me.like); }

/* ---- the pad ---- */

enum { HIGH_JUMP };                                          /* sy_command */
static void follows_commands(void)
{
    static const u8 DOWN_UP[] = {DOWN, UP};
    enum { TIME = 16 };
    me.rise_step = sy_command(HIGH_JUMP, DOWN_UP, 2, TIME);
}

static bool wants_step_back(void)
{
    bool run = sy_run_held && !me.run_for;
    me.run_for = sy_run_held;
    return run;
}

/* ---- the sword ----
 *
 * It goes with his pictures, one of its own for each. It is behind him and glows. */

typedef struct {
    u8 act;
    u8 sword[4];                     /* its pictures: from his first on, his second, sixth and tenth; 0: none any more */
    struct { s8 x, y; u8 w, h; } reach[3];                   /* what it hits then: the middle from his own, half the size */
} Swing;
enum { STANDING, CROUCHED, SLANTING, RISING, FALLING, DOWNWARDS };
static const Swing SWINGS[] = {
    {AL_SWINGS, {1, 2, 6, 10}, {{4, -23, 8, 5}, {30, -17, 35, 8}, {30, -14, 18, 4}}},
    {AL_SWINGS_LOW, {14, 15, 19, 31}, {{-4, -6, 8, 5}, {22, 0, 35, 8}, {22, 3, 18, 4}}},
    {AL_SWINGS_SLANTING, {14, 23, 27, 31}, {{-4, -6, 8, 5}, {21, 14, 21, 16}, {14, 14, 18, 4}}},
    {AL_SWINGS_RISING, {35, 36, 40, 0}, {{1, -25, 8, 5}, {27, -19, 35, 8}, {27, -16, 18, 4}}},
    {AL_SWINGS_FALLING, {45, 46, 50, 0}, {{-8, -26, 8, 5}, {24, -17, 35, 8}, {24, -14, 18, 4}}},
    {AL_SWINGS_DOWN, {45, 54, 58, 0}, {{-8, -26, 8, 5}, {23, 0, 27, 14}, {18, 2, 21, 11}}},
};
enum { SWING_LOCKS = 10 };                                   /* steps: from then on he can do something else */

static void sword_at(const Swing *s, u8 step)
{
    static const u8 FROM[] = {0, 1, 5, 9, 13};
    enum { HIGHER = 3 };                                     /* his middle, over the ground, than the game's Richter's */
    int part = 0;
    while (part < 4 && step >= FROM[part + 1]) part++;
    if (part == 4 || s->sword[part] == 0) {
        sy_blade_away();
        obj.side[WHIP_SLOT] = 0;
        if (obj.kind[WHIP_SLOT] != 0) obj.picture[WHIP_SLOT] = 0;
        return;
    }
    u8 picture = AL_SWORD + s->sword[part] + step - FROM[part];
    if (part == 3) sy_blade(picture, 0, 0, 0, 0);
    else sy_blade(picture, s->reach[part].x, s->reach[part].y - HIGHER, s->reach[part].w, s->reach[part].h);
}

static bool swings_now(void) { return me.doing == SWING || me.doing == SWING_LOW || me.doing == SWING_IN_AIR; }

static void swings(u8 doing, u8 state, u8 which)
{
    richter_forgets_buttons();
    hero.whip_has_hit = 0;
    which_swing = which;
    sy_body_ends();
    sy_blade_away();
    sy_does(doing, state, ON_FOOT, SWINGS[which].act, state == CROUCHES ? LIKE_CROUCHING : state == STANDS ? LIKE_STANDING : LIKE_JUMPING);
    play_sound(3);
    sy_grunts();
}

/* On stairs it is the game that strikes with its whip: with his sword, then. */
static bool whips(u8 x)
{
    if (obj.step[HERO] != STRIKING) {
        object_clear(x);
        return true;
    }
    if (obj.state[x] == 0) {
        obj.state[x] = 1;
        swing_time = 0;
    }
    const SymphonyStep *s = symphony_act(sy_who, AL_SWINGS);
    int step = 0, time = swing_time;
    if (swing_time < 0xFF) swing_time++;
    while (s[step].frames != SYMPHONY_STAYS && time >= s[step].frames) time -= s[step++].frames;
    if (s[step].frames == SYMPHONY_STAYS) step--;
    whip_sparks(x);
    more.picture = s[step].picture;
    sword_at(&SWINGS[STANDING], step);
    return true;
}

/* ---- on the ground ---- */

enum { WALK_SPEED = 0x180, FRICTION = 0x20 };
static void falls(int speed_kept);
static void jumps(void);
static void jumps_high(void);

static void stands(u8 act, int speed)
{
    richter_stands_still();
    set_speed_x(HERO, speed);
    sy_does(REST, STANDS, ON_FOOT, act, act == AL_LOOKS_UP ? LIKE_LOOKING_UP : LIKE_STANDING);
}

static void walks(u8 act)
{
    richter_forgets_buttons();
    hero.attack = 0;
    set_speed_y(HERO, 0);
    sy_does(WALK, WALKS, ON_FOOT, act, LIKE_WALKING);
    forward(WALK_SPEED);
}

static void crouches(u8 doing, u8 act, int speed)
{
    richter_forgets_buttons();
    hero.attack = 0;
    set_speed_y(HERO, 0);
    set_speed_x(HERO, speed);
    sy_does(doing, CROUCHES, doing == GET_UP ? GETTING_UP : GOING_DOWN, act, LIKE_CROUCHING);
}

static void steps_back(void)
{
    enum { BACK_SPEED = 0x380 };
    richter_forgets_buttons();
    hero.attack = 0;
    sy_blade_away();
    set_speed_y(HERO, 0);
    sy_does(STEP_BACK, STANDS, ON_FOOT, AL_BACKDASHES, LIKE_STANDING);
    forward(-BACK_SPEED);
    me.time = 0;
    richter_raises_dust();
    play_sound(3);
}

/* a throw, a crash or the sword */
static bool strikes(bool crouched)
{
    if (richter_starts_crash()) {
        sy_blade_away();
        sy_gives_back();
        richter_crash();
        return true;
    }
    if (!richter_wants_strike()) return false;
    if (hero.attack != 0) {
        sy_blade_away();
        sy_gives_back();
        if (crouched) richter_strikes_crouched();
        else richter_strikes();
        return true;
    }
    int speed = speed_x() / 2;
    faces_way();
    if (crouched) swings(SWING_LOW, CROUCHES, game.pad & SIDES ? SLANTING : CROUCHED);
    else swings(SWING, STANDS, STANDING);
    set_speed_x(HERO, speed);
    return true;
}

/* What he does out of anything on the ground. */
static bool does_else(bool crouched)
{
    u8 foot;
    if (sy_taps_jump()) {
        if (me.rise_step) jumps_high();
        else if (richter_holds_down()) steps_back();
        else jumps();
        return true;
    }
    if (wants_step_back()) {
        steps_back();
        return true;
    }
    if (strikes(crouched)) return true;
    if (!crouched && richter_finds_stairs(&foot)) {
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
        crouches(DOWN_LOW, AL_GOES_DOWN, 0);
        return;
    }
    slows(FRICTION);
    sy_meets_wall();
    if (faces_way()) {
        walks(AL_STARTS_WALKING);
        return;
    }
    bool up = game.pad & UP;
    if (up != (me.act == AL_LOOKS_UP)) stands(up ? AL_LOOKS_UP : AL_STANDS, speed_x());
}

static void walks_on(void)
{
    if (!sy_on_ground(2)) {
        falls(0);
        return;
    }
    if (does_else(false)) return;
    if (richter_holds_down()) {
        crouches(DOWN_LOW, AL_GOES_DOWN, 0);
        return;
    }
    u8 left = obj.left[HERO];
    if (!faces_way()) {
        stands(me.act == AL_STARTS_WALKING ? AL_STANDS : AL_STOPS, 0);
        return;
    }
    if (obj.left[HERO] != left) shows(AL_TURNS);
    forward(WALK_SPEED);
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
    bool down = richter_holds_down(), comes_down_hard = !me.over && (me.act == AL_LANDS_HARD || me.act == AL_LANDS_LOW);
    if (me.doing == GET_UP) {
        if (down) crouches(DOWN_LOW, AL_GOES_DOWN, 0);
        else if (me.over) stands(AL_STANDS, 0);
        else if (faces_way()) walks(AL_STARTS_WALKING);
    } else if (!down && !comes_down_hard) {
        crouches(GET_UP, AL_GETS_UP, speed_x());
    } else if (!comes_down_hard) {
        u8 side = game.pressed & SIDES;
        if (side == RIGHT) obj.left[HERO] = 0;
        if (side == LEFT) obj.left[HERO] = 1;
    }
}

static void steps_back_on(void)
{
    enum { WALKS_AFTER = 13 };
    if (!sy_on_ground(5)) {
        falls(speed_x() / 2);
        return;
    }
    if (me.time < 0xFF) me.time++;
    if (sy_taps_jump() && !me.rise_step && !richter_holds_down()) {
        jumps();
        return;
    }
    if (me.time < WALKS_AFTER ? strikes(false) : does_else(false)) return;
    if (me.time >= WALKS_AFTER) {
        if (richter_holds_down()) {
            crouches(DOWN_LOW, AL_GOES_DOWN, speed_x());
            return;
        }
        if (faces_way()) {
            walks(AL_STARTS_WALKING);
            return;
        }
    }
    slows(FRICTION);
    sy_meets_wall();
    if (speed_x() == 0) stands(AL_STOPS, 0);
}

/* As long as he only reaches back he can still turn, crouch and get up again. */
static void swings_on(void)
{
    enum { TURNS_UNTIL = 3, CROUCHED_ENDS = 18 };
    bool low = me.doing == SWING_LOW;
    if (!sy_on_ground(speed_x() ? 4 : 0)) {
        falls(0);
        return;
    }
    if (me.step < TURNS_UNTIL) {
        faces_way();
        if (low != richter_holds_down()) {
            u8 step = me.step;
            me.doing = low ? SWING : SWING_LOW;
            which_swing = low ? STANDING : game.pad & SIDES ? SLANTING : CROUCHED;
            shows(SWINGS[which_swing].act);
            obj.state[HERO] = me.state = low ? STANDS : CROUCHES;
            me.like = low ? LIKE_STANDING : LIKE_CROUCHING;
            sy_goes_to_step(step);
        }
    }
    slows(FRICTION);
    sy_meets_wall();
    if (me.step >= SWING_LOCKS) {
        if (does_else(low)) return;
        if (richter_holds_down() != low) {
            if (low) crouches(GET_UP, AL_GETS_UP, 0);
            else crouches(DOWN_LOW, AL_GOES_DOWN, 0);
            return;
        }
        if (!low && faces_way()) {
            walks(AL_STARTS_WALKING);
            return;
        }
    }
    if (low && (me.over || me.step >= CROUCHED_ENDS)) {
        crouches(DOWN_LOW, AL_GOES_DOWN, 0);
        sy_goes_to_step(12);                                 /* (he is down already) */
    } else if (me.over) {
        stands(AL_STANDS, 0);
    }
}

/* ---- in the air ---- */

enum { JUMP_SPEED = -0x4E0, AGAIN_SPEED = -0x440, AIR_SPEED = 0x180, FALL_SPEED = 0xC0, FASTEST = 0x700 };

static void in_the_air(u8 doing, u8 act)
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
    sy_does(doing, JUMPS, 0, act, LIKE_JUMPING);
}

static void jumps(void)
{
    bool way = faces_way();
    in_the_air(JUMP, way ? AL_JUMPS : AL_JUMPS_UP);
    hero_stops();
    hero_off_the_ground();
    if (way) forward(AIR_SPEED);
    set_speed_y(HERO, JUMP_SPEED);
}

static void jumps_again(void)
{
    bool way = faces_way();
    in_the_air(JUMP, AL_JUMPS_AGAIN);
    jumped_again = 1;
    set_speed_x(HERO, 0);
    if (way) forward(AIR_SPEED);
    set_speed_y(HERO, AGAIN_SPEED);
    me.bumped = 1;                                           /* (this one has no slow top) */
    play_sound(3);
}

static void falls(int speed_kept)
{
    enum { CAN_STILL_JUMP = 8 };
    bool was_up = me.doing == WALK || me.doing == REST;
    richter_forgets_buttons();
    sy_body_ends();
    sy_blade_away();
    hero.has_turned = 1;
    sy_does(FALL, FALLS, 0, AL_FALLS, LIKE_JUMPING);
    me.ledge = was_up ? CAN_STILL_JUMP : 0;
    me.bumped = 0;
    set_speed_x(HERO, speed_kept);
    set_speed_y(HERO, 0x200);
}

static void dives(void)
{
    bool way = faces_way();
    in_the_air(DIVE, AL_DIVES);
    me.no_flight = 1;
    set_speed_x(HERO, 0);
    if (way) forward(0x480);
    set_speed_y(HERO, 0x600);
    play_sound(3);
    sy_says(SV_ATTACK_C);
}

/* Off what he has kicked: that is a jump like any other. */
static void bounces(void)
{
    bool way = faces_way();
    in_the_air(JUMP, way ? AL_JUMPS : AL_JUMPS_UP);
    me.no_flight = 1;
    jumped_again = 0;
    set_speed_x(HERO, 0);
    if (way) forward(AIR_SPEED);
    set_speed_y(HERO, me.raw & I ? JUMP_SPEED : AGAIN_SPEED);
}

/* (There it is half again as fast; the levels here can't be drawn at that speed.) */
static void jumps_high(void)
{
    bool way = faces_way();
    richter_forgets_buttons();
    in_the_air(HIGH, AL_JUMPS_UP);
    me.no_flight = 1;
    me.time = 0;
    jumped_again = 1;
    sy_forget_command(HIGH_JUMP);
    hero_off_the_ground();
    set_speed_x(HERO, 0);
    if (way) forward(0x300);
    set_speed_y(HERO, -0x780);
    richter_raises_dust();
    play_sound(3);
}

static void lands(u8 foot)
{
    enum { HARD = 0x6E0 };
    int down = speed_y(), across = speed_x();
    u8 was = me.doing;
    if (!sy_mine() && obj.step[HERO] == STRIKING) {          /* a throw goes on, on the ground */
        richter_lands(foot);
        return;
    }
    richter_comes_up_by(foot);
    hero.whip_has_hit = 0;
    hero.backflip = 0;
    sy_body_ends();
    sy_blade_away();
    jumped_again = 0;
    if (down > HARD) {
        bool out_of_jump = was == JUMP || was == DIVE;
        crouches(DOWN_LOW, out_of_jump ? AL_LANDS_LOW : AL_LANDS_HARD, out_of_jump ? across / 2 : 0);
        richter_raises_dust();
        play_sound(2);
    } else if (was == DIVE && far(across) > 0x200) {
        stands(AL_STOPS, across);
        richter_raises_dust();
    } else if (faces_way()) {
        walks(AL_WALKS);
    } else {
        stands(AL_LANDS, 0);
    }
}

static void is_pulled_down(void)
{
    int v = speed_y();
    bool floats = !me.no_flight && !me.bumped && (me.raw & I) && v > -0x20 && v < 0x60;
    v += floats ? 0x09 : 0x2C;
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

/* What he looks like on his way up and down, by the pad. */
static void leans(bool way)
{
    u8 act = me.act;
    if (me.doing != JUMP) return;
    if (speed_y() > 0) {
        if (act == AL_JUMPS_UP || act == AL_RISES || act == AL_LEANS || act == AL_JUMPS || act == AL_STRAIGHTENS || (act == AL_JUMPS_AGAIN && me.over)) shows(AL_STARTS_TO_FALL);
    } else if (way) {
        if (act == AL_JUMPS_UP || act == AL_RISES || act == AL_STRAIGHTENS) shows(AL_LEANS);
    } else if (act == AL_LEANS || act == AL_JUMPS) {
        shows(AL_STRAIGHTENS);
    }
}

/* He goes where the pad says, at once. With the sword out he doesn't turn. */
static bool steers(bool turns)
{
    int speed = obj.state[HERO] == FALLS ? FALL_SPEED : AIR_SPEED;
    slows(0x10);
    if (!(game.pad & SIDES)) return false;
    if (turns) faces_way();
    set_speed_x(HERO, game.pad & RIGHT ? speed : -speed);
    return true;
}

static void flies_on(void)
{
    if (obj.state[HERO] == JUMPS) chooses_height();
    else if (me.ledge != 0 && me.ledge-- && sy_taps_jump()) {
        jumps();
        return;
    }
    if (me.doing != SWING_IN_AIR && sy_taps_jump()) {
        if (!jumped_again) {
            jumps_again();
            return;
        }
        if (me.rise_step) {
            jumps_high();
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
    if (me.doing != SWING_IN_AIR && richter_wants_strike()) {
        if (hero.attack != 0) {
            sy_gives_back();
            richter_strikes_in_air();
            return;
        }
        swings(SWING_IN_AIR, obj.state[HERO], speed_y() <= 0 ? RISING : game.pad & DOWN ? DOWNWARDS : FALLING);
    }
    bool way = steers(me.doing != SWING_IN_AIR);
    if (me.doing == SWING_IN_AIR) {
        if (!me.over) return;
        sy_blade_away();
        sy_does(obj.state[HERO] == JUMPS ? JUMP : FALL, obj.state[HERO], 0, speed_y() > 0x100 ? AL_FALLS_ON : AL_STARTS_TO_FALL, LIKE_JUMPING);
        return;
    }
    leans(way);
}

/* The throw in the air: the game's own act, by its own time, on his way through the air. */
static void throws_on_in_air(void)
{
    if (obj.state[HERO] == JUMPS) chooses_height();
    is_pulled_down();
    if (sy_comes_down()) return;
    steers(false);
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero.attack = 0;
    u8 state = obj.state[HERO];
    sy_does(state == JUMPS ? JUMP : FALL, state, 0, AL_FALLS_ON, LIKE_JUMPING);
}

static void dives_on(void)
{
    if (me.body_hit) {
        bounces();
        return;
    }
    slows(0x10);
    is_pulled_down();
    if (sy_comes_down()) return;
    sy_meets_wall();
    hero_keeps_select();
    if (richter_wants_strike()) {
        sy_body_ends();
        me.no_flight = 1;
        if (hero.attack != 0) {
            sy_gives_back();
            richter_strikes_in_air();
        } else {
            swings(SWING_IN_AIR, JUMPS, game.pad & DOWN ? DOWNWARDS : FALLING);
        }
        return;
    }
    sy_body_strikes(6, 21, 11, 10);                          /* (ahead of all of him: Symphony has 9, 18, 6, 7) */
}

static void high_on(void)
{
    enum { UP_FOR = 0x1C, STUCK_FOR = 4 };
    me.time++;
    if (safe_for[HERO] < 2) safe_for[HERO] = 2;              /* nothing can hurt him */
    if (me.doing == BUMPED) {
        if (me.time <= STUCK_FOR) return;
        in_the_air(JUMP, AL_LETS_GO);
        me.no_flight = me.bumped = 1;
        return;
    }
    if (!holds_forward()) slows(0x10);
    sy_meets_wall();
    if (sy_hits_ceiling(4)) {
        hero_stops();
        me.doing = BUMPED;
        me.time = 0;
        return;
    }
    if (me.doing == HIGH) {
        if (me.time <= UP_FOR) return;
        me.doing = HIGH_ENDS;
        set_speed_y(HERO, -0x600);
        shows(AL_STARTS_TO_FALL);
        return;
    }
    set_speed_y(HERO, speed_y() + 0x60);
    if (speed_y() <= 0x80) return;
    me.doing = JUMP;
    obj.act[HERO] = MINE | JUMP;
}

/* ---- a frame ---- */

/* The game has just put him into one of the five states: from here on it is his. False: it stays the game's. */
static bool takes_over(void)
{
    u8 state = obj.state[HERO], step = obj.step[HERO];
    int up = speed_y(), across = speed_x();
    switch (state) {
    case STANDS:
        if (step != 0) return false;                         /* he throws */
        stands(AL_STANDS, across);
        return true;
    case WALKS:
        if (step != 0) return false;
        walks(AL_WALKS);
        return true;
    case CROUCHES:
        if (step == STRIKING || step == SLIDING) return false;
        crouches(DOWN_LOW, AL_GOES_DOWN, across);
        sy_goes_to_step(12);
        return true;
    case JUMPS:
    case FALLS:
        if (step > STRIKING) return false;                   /* an item crash */
        if (step == STRIKING) return true;
        if (state == FALLS) {
            sy_does(FALL, FALLS, 0, AL_FALLS, LIKE_JUMPING);
            me.ledge = 0;
            return true;
        }
        bool jumped = (obj.act[HERO] == ACT_JUMP || obj.act[HERO] == ACT_JUMP_UP) && up <= -0x480;
        in_the_air(JUMP, !jumped ? AL_FALLS_ON : across ? AL_JUMPS : AL_JUMPS_UP);
        me.no_flight = !jumped;
        if (jumped) set_speed_y(HERO, JUMP_SPEED);
        return true;
    }
    return false;
}

static void goes_on(void)
{
    if (!sy_mine()) {                                        /* (only a throw in the air can be here and not his) */
        throws_on_in_air();
        return;
    }
    switch (me.doing) {
    case REST: rests(); break;
    case WALK: walks_on(); break;
    case DOWN_LOW: case GET_UP: is_down(); break;
    case STEP_BACK: steps_back_on(); break;
    case SWING: case SWING_LOW: swings_on(); break;
    case JUMP: case FALL: case SWING_IN_AIR: flies_on(); break;
    case DIVE: dives_on(); break;
    case HIGH: case HIGH_ENDS: case BUMPED: high_on(); break;
    }
    if (sy_mine() && me.over && THEN[me.act]) shows(THEN[me.act]);
}

static void shown(void)
{
    if (swings_now()) sword_at(&SWINGS[which_swing], me.step);
}

/* ---- how he looks ---- */

/* The picture that stands for each of the game's Richter. There are none of him on stairs: he walks. */
static const u8 STANDS_FOR[0x7B] = {
    [0x01] = 1, 1, 1, 41, 43, 45, 47, 49, 51, 53, 55, 8, 12, 15, AL(95),
    [0x10] = AL(97), AL(101), AL(111), AL(107), AL(101),
    [0x15] = 51, 53, 55, 41, 43, 45, 47, 49,                 /* up stairs */
    [0x1D] = 55, 41, 43, 45, 47, 49, 51, 53,                 /* down stairs */
    [0x25] = AL(208), AL(208), AL(208), AL(209), AL(209), AL(210), AL(211),
    [0x2C] = AL(196), AL(196), AL(196), AL(197), AL(197), AL(199), 1, 1,
    [0x34] = AL(185), AL(185), AL(185), AL(186), AL(186), AL(187), AL(188),
    [0x3B] = AL(185), AL(185), AL(185), AL(186), AL(186), AL(187), AL(188),
    [0x42] = AL(122), AL(123), AL(185), AL(165), AL(159), AL(122), AL(199), 49, 41,
    [0x4B] = 1, 1, 1, 1, 1, 1,
    [0x51] = AL(166), AL(159), AL(161), AL(162), AL(208), AL(209), AL(122), AL(122), AL(122), 1, 1,
    [0x5C] = AL(210), AL(211), AL(187), AL(188), AL(187), AL(188),
    [0x62] = AL(181), AL(182), AL(183), AL(184), 1, 1,
    [0x68] = AL(159), AL(121), AL(149), AL(149), AL(121), AL(149), AL(149), AL(121), AL(149), AL(149),
    [0x72] = 15, AL(186), AL(186), AL(187), AL(188), AL(186), AL(187), AL(188),
};

/* He leaves shadows behind as he goes. */
static bool leaves_shadows(void)
{
    if (sy_mine()) return me.doing == WALK || me.doing == STEP_BACK || me.doing == JUMP || me.doing == FALL || me.doing == DIVE;
    return obj.state[HERO] == JUMPS && obj.step[HERO] > STRIKING;            /* an item crash */
}

const SymphonyMoves ALUCARD_MOVES = {
    .stands_for = STANDS_FOR, .stands_for_n = sizeof STANDS_FOR / sizeof *STANDS_FOR, .reads_pad = follows_commands,
    .takes_over = takes_over, .goes_on = goes_on, .shown = shown, .lands = lands, .leaves_shadows = leaves_shadows,
    .whips = whips, .without_whip = true,
};
