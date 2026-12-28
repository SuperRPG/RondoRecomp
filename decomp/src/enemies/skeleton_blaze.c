/* The skeleton blaze: a quick one with a blade in each hand. It jumps in through a window (stage 1) or from outside the
 * screen (stage 5) and walks up to the hero, a step back for every two forward. What it does depends on them:
 *
 *   near it                                it slashes
 *   looking away                           it dashes at them, and leaps over them if they turn around
 *   jumping over it in that dash           it turns around and strikes
 *   coming nearer                          it stands on guard until they are near, and leaps over them
 *   striking with the whip meanwhile       it slides under the whip, or hops over it if they crouch
 *
 * Beaten, it falls in two halves. Stages 1 and 5 have a copy each, the same but for their tables. */
#include "objects.h"

enum { WALKS = 2, SLASHES, BREAKS_IN, GUARDS, LEAPS, HOPS, SLIDES, DASHES, TURNS };        /* its states; 11: it dies */
enum { HERO_JUMPS = 3, WHIP_TIP = 3, DOWN = 0x40 };          /* obj.state[HERO]; a slot; pads_held */

/* the speed: which of the pairs in `speeds`, for left and right. All go toward the hero, but odd ones away */
#define blaze_speed obj.v1
enum { WALK = 0, WALK_BACK, LEAP = 2, HOP = 4, SLIDE = 6, DASH = 8, TURN = 11 };
#define blaze_guards_for obj.v2

/* where the animations are in the table of them */
enum {
    ANIM_CLOSER = 0, ANIM_BACK = 2, ANIM_PAST = 4, ANIM_SLASH = 6, ANIM_SLIDE = 8, ANIM_LEAP = 10,
    ANIM_JUMPS_IN = 12, ANIM_LANDS = 14, ANIM_HOP = 16, ANIM_DASH = 18, ANIM_TURN = 20
};

/* what is different in the two stages */
typedef struct {
    u16 animations, boxes, speeds, jump_in_speeds, brakes, halves;
    u8 half;                                                 /* its kind */
    u8 first_picture;
} Stage;
static const Stage STAGE1 = {0xC213, 0xC1A1, 0xC0BD, 0xC14C, 0xBF03, 0xBE2A, 0x4F, 0x29};
static const Stage STAGE5 = {0xB88F, 0xB81D, 0xB755, 0xB7C8, 0xB59B, 0xB4C8, 0x2D, 0x25};

/* ---- what all of it uses ---- */

/* How large it is, and how much it hurts, by its picture: six of each, and before them which one. */
static void box_by_picture(u8 x, const Stage *stage)
{
    enum { KINDS = 6, WHICH = 6 * KINDS };
    u16 box = stage->boxes + rd(stage->boxes + WHICH + (u8)(obj.picture[x] - stage->first_picture));
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + KINDS);
    obj.box_w[x] = rd(box + 2 * KINDS);
    obj.box_h[x] = rd(box + 3 * KINDS);
    obj.harm[x] = rd(box + 4 * KINDS);
    obj.score[x] = rd(box + 5 * KINDS);
}

/* True when it has gone on to another picture. */
static bool animates(u8 x, u8 which, const Stage *stage, bool *ended)
{
    bool z;
    SET16(arg[0], rd16(stage->animations + which));
    bool moved = animate_step(x, NULL, &z);
    box_by_picture(x, stage);
    if (ended) *ended = z;
    return moved;
}

static void goes_over_to(u8 x, u8 state)
{
    obj.state[x] = state;
    obj.step[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void sets_off(u8 x, u8 speed, u8 state, const Stage *stage)
{
    blaze_speed[x] = speed;
    blaze_faces_hero(x, stage->speeds);
    goes_over_to(x, state);
}

static void leaps_over(u8 x, const Stage *stage)
{
    sets_off(x, LEAP, LEAPS, stage);
    obj.speed_y[x] = -6;
}

static void hops(u8 x, const Stage *stage)
{
    sets_off(x, HOP, HOPS, stage);
    obj.speed_y[x] = -4;
}

/* Turns to the hero and sets its speed. */
void blaze_faces_hero(u8 x, u16 speeds)
{
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_x(x, nth(speeds, obj.left[x] ^ blaze_speed[x]));
}

void blaze_walks_on(u8 x, u16 speeds)
{
    blaze_speed[x] = WALK;
    blaze_faces_hero(x, speeds);
    goes_over_to(x, WALKS);
}

void blaze_slows_down(u8 x, u16 brakes)
{
    add_speed_x(x, -nth(brakes, obj.left[x] & 1));
}

/* True when the hero is moving across; *r_z: toward it. */
bool blaze_hero_comes_nearer(u8 x, bool *r_z)
{
    bool moves = (obj.speed_x[HERO] | obj.speed_x_part[HERO]) != 0;
    if (r_z) *r_z = !moves || (obj.speed_x[HERO] >> 7) == (obj.left[x] & 1);
    return moves;
}

void blaze_box_by_picture(u8 x)
{
    box_by_picture(x, &STAGE1);
}
void blaze_s5_box_by_picture(u8 x)
{
    box_by_picture(x, &STAGE5);
}

bool blaze_animates(u8 x, u8 which, bool *r_z)
{
    return animates(x, which, &STAGE1, r_z);
}
bool blaze_s5_animates(u8 x, u8 which, bool *r_z)
{
    return animates(x, which, &STAGE5, r_z);
}

/* ---- it comes in ---- */

static void jumps_in(u8 x, const Stage *stage)
{
    enum { DIES_OF_THE_ROSARY = 0x40 };                      /* obj.flags */

    mark_gone(x);
    obj.side[x] = 2;
    obj.flags[x] |= DIES_OF_THE_ROSARY;
    set_speed_x(x, nth(stage->jump_in_speeds, way_to_hero(x) & 1));
    obj.speed_y[x] = -4;
    obj.step[x]++;
}

static void lands(u8 x, const Stage *stage)
{
    animates(x, ANIM_JUMPS_IN, stage, NULL);
    if (fall_and_probe(4, x, NULL)) blaze_walks_on(x, stage->speeds);
}

void blaze_breaks_in(u8 x)
{
    /* 0 the window is drawn (window_s1_is_drawn), 1 blaze_waits_outside, 2 blaze_lands */
    run_nth(0xC0E7, obj.step[x], x);
}
void blaze_s5_breaks_in(u8 x)
{
    /* 0 blaze_s5_waits_outside, 1 blaze_s5_lands */
    run_nth(0xB77F, obj.step[x], x);
}

/* Behind a window: its parameter says which window, and how near the left edge of the screen it has to be. */
void blaze_waits_outside(u8 x)
{
    if (SEEN_PAGE(x) != 0) return;
    if (SEEN_LOW(x) >> 4 >= (obj.param[x] & 0x0F)) return;
    draw_picture((obj.param[x] >> 4 & 7) + 1, 0);            /* the window, broken */
    object_clear(x + 1);
    window_s1_glass_flies(x);                                       /* four pieces of glass */
    play_sound(0x81);
    jumps_in(x, &STAGE1);
}

/* Until the hero has come to a certain place of the room. */
void blaze_s5_waits_outside(u8 x)
{
    u16 at = AT_X(HERO) + (layers.x_page[0] << 8 | layers.x[0]);
    if (at >> 8 != 2 || (u8)at >= 0xEE) return;
    jumps_in(x, &STAGE5);
}

void blaze_lands(u8 x)
{
    lands(x, &STAGE1);
}
void blaze_s5_lands(u8 x)
{
    lands(x, &STAGE5);
}

/* ---- it walks ---- */

/* The hero is not near: a dash at their back; or on guard, as they come. */
static void reacts_from_afar(u8 x, const Stage *stage)
{
    enum { ON_GUARD = 9 };                                   /* the picture, from the first */
    bool nearer;

    if (obj.state[x] < SLASHES && obj.left[HERO] != obj.left[x]) {
        sets_off(x, DASH, DASHES, stage);
        return;
    }
    if (!blaze_hero_comes_nearer(x, &nearer) || !nearer) return;
    blaze_speed[x] = WALK;
    set_speed_x(x, 0);
    blaze_guards_for[x] = 0x40;
    obj.picture[x] = stage->first_picture + ON_GUARD;
    box_by_picture(x, stage);
    obj.state[x] = GUARDS;                                   /* (the step stays what it was) */
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void reacts(u8 x, const Stage *stage)
{
    if (distance_x(x, NULL) >= 0x28) {
        reacts_from_afar(x, stage);
        return;
    }
    blaze_speed[x] = WALK;
    set_speed_x(x, 0);
    goes_over_to(x, SLASHES);
}

/* With each new picture. At the end of the floor it hops. */
static void steps(u8 x, const Stage *stage)
{
    enum { ON_FLOOR = 1 };
    u8 meets;

    fall_to_floor(4, x, &meets);
    if (meets & ON_FLOOR) {
        reacts(x, stage);
    } else {
        hops(x, stage);
    }
}

static void comes_closer(u8 x, const Stage *stage)
{
    bool ended;
    bool moved = animates(x, ANIM_CLOSER, stage, &ended);
    if (ended && ++obj.step[x] == 2) {
        blaze_speed[x]++;                                    /* WALK_BACK */
        blaze_faces_hero(x, stage->speeds);
    }
    if (ended || moved) {
        steps(x, stage);
    } else {
        reacts(x, stage);
    }
}

static void draws_back(u8 x, const Stage *stage)
{
    bool ended;
    bool moved = animates(x, ANIM_BACK, stage, &ended);
    if (ended) {
        obj.step[x] = 0;
        blaze_speed[x] = WALK;
        blaze_faces_hero(x, stage->speeds);
    }
    if (ended || moved) {
        steps(x, stage);
    } else {
        reacts(x, stage);
    }
}

void blaze_walks(u8 x)
{
    /* 0 blaze_comes_closer, 1 blaze_comes_closer, 2 blaze_draws_back */
    run_nth(0xBFDC, obj.step[x], x);
}
void blaze_s5_walks(u8 x)
{
    /* 0 blaze_s5_comes_closer, 1 blaze_s5_comes_closer, 2 blaze_s5_draws_back */
    run_nth(0xB674, obj.step[x], x);
}

void blaze_comes_closer(u8 x)
{
    comes_closer(x, &STAGE1);
}
void blaze_s5_comes_closer(u8 x)
{
    comes_closer(x, &STAGE5);
}

void blaze_draws_back(u8 x)
{
    draws_back(x, &STAGE1);
}
void blaze_s5_draws_back(u8 x)
{
    draws_back(x, &STAGE5);
}

void blaze_steps(u8 x)
{
    steps(x, &STAGE1);
}
void blaze_steps_entry(u8 x)
{
    steps(x, &STAGE1);
}
void blaze_s5_steps(u8 x)
{
    steps(x, &STAGE5);
}

void blaze_reacts(u8 x)
{
    reacts(x, &STAGE1);
}
void blaze_reacts_from_afar(u8 x)
{
    reacts_from_afar(x, &STAGE1);
}
void blaze_s5_reacts(u8 x)
{
    reacts(x, &STAGE5);
}

/* ---- it attacks ---- */

/* At the end of an attack's animation it walks on. */
static bool attack_ends(u8 x, u8 which, const Stage *stage)
{
    bool ended;
    animates(x, which, stage, &ended);
    if (ended) blaze_walks_on(x, stage->speeds);
    return ended;
}

void blaze_slashes(u8 x)
{
    attack_ends(x, ANIM_SLASH, &STAGE1);
}

void blaze_s5_slashes(u8 x)
{
    attack_ends(x, ANIM_SLASH, &STAGE5);
}

static void slides(u8 x, const Stage *stage)
{
    fall_to_floor(4, x, NULL);
    blaze_slows_down(x, stage->brakes);
    attack_ends(x, ANIM_SLIDE, stage);
}
void blaze_slides(u8 x)
{
    slides(x, &STAGE1);
}
void blaze_s5_slides(u8 x)
{
    slides(x, &STAGE5);
}

/* The strike at a hero who jumps over it. */
static void turns(u8 x, const Stage *stage)
{
    blaze_slows_down(x, stage->brakes);
    if (!attack_ends(x, ANIM_TURN, stage)) fall_to_floor(4, x, NULL);
}
void blaze_turns(u8 x)
{
    turns(x, &STAGE1);
}
void blaze_s5_turns(u8 x)
{
    turns(x, &STAGE5);
}

/* A leap or a hop. */
static void jumps(u8 x, u8 which, const Stage *stage)
{
    if (obj.step[x] != 0) {
        attack_ends(x, ANIM_LANDS, stage);
        return;
    }
    animates(x, which, stage, NULL);
    if (!fall_and_probe(4, x, NULL)) return;
    obj.step[x]++;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

void blaze_jumps(u8 x)
{
    jumps(x, ANIM_LEAP, &STAGE1);
}
void blaze_s5_jumps(u8 x)
{
    jumps(x, ANIM_LEAP, &STAGE5);
}
void blaze_is_in_hop(u8 x)
{
    jumps(x, ANIM_HOP, &STAGE1);
}
void blaze_s5_is_in_hop(u8 x)
{
    jumps(x, ANIM_HOP, &STAGE5);
}

/* (the carry they are given is one that blaze_faces_hero has no use for) */
void blaze_leaps_over(u8 x, bool c)
{
    leaps_over(x, &STAGE1);
}
void blaze_leaps_over_entry(u8 x, bool c)
{
    leaps_over(x, &STAGE1);
}
void blaze_hops(u8 x, bool c)
{
    hops(x, &STAGE1);
}

/* First it runs up to the hero, and then slashes past them, slower and slower. */
static void runs_up(u8 x, const Stage *stage)
{
    animates(x, ANIM_DASH, stage, NULL);
    if (distance_x(x, NULL) < 0x40) {
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.step[x]++;
    }
    fall_to_floor(4, x, NULL);
}

static void swings_past(u8 x, const Stage *stage)
{
    if (!attack_ends(x, ANIM_PAST, stage)) fall_to_floor(4, x, NULL);
}

static void dashes(u8 x, const Stage *stage)
{
    if (obj.left[HERO] == obj.left[x]) {                     /* the hero has turned around: they are face to face */
        leaps_over(x, stage);
        return;
    }
    if (obj.step[x] == 0) {
        runs_up(x, stage);
        return;
    }
    blaze_slows_down(x, stage->brakes);
    bool past = (way_to_hero(x) & 1) != obj.left[x];
    if (past && obj.state[HERO] == HERO_JUMPS) {
        sets_off(x, TURN, TURNS, stage);
        obj.left[x] ^= 1;
        return;
    }
    swings_past(x, stage);
}

void blaze_dashes(u8 x, bool c)
{
    dashes(x, &STAGE1);
}
void blaze_s5_dashes(u8 x)
{
    dashes(x, &STAGE5);
}

void blaze_runs_up(u8 x)
{
    runs_up(x, &STAGE1);
}
void blaze_swings_past(u8 x)
{
    swings_past(x, &STAGE1);
}
void blaze_stays_on_floor(u8 x)
{
    fall_to_floor(4, x, NULL);
}

/* ---- on guard ---- */

static void stands_guard(u8 x, const Stage *stage)
{
    bool nearer;
    u8 distance = distance_x(x, NULL);

    if (distance < 0x40) {
        leaps_over(x, stage);
        return;
    }
    if (obj.kind[WHIP_TIP] != 0 && distance < 0x58) {
        if (pads_held[0] & DOWN) {
            hops(x, stage);
        } else {
            sets_off(x, SLIDE, SLIDES, stage);
        }
        return;
    }
    if (obj.step[x] != 0) {                                  /* the hero has stopped: it waits, and then walks on */
        if (--blaze_guards_for[x] == 0) blaze_walks_on(x, stage->speeds);
        return;
    }
    if (!blaze_hero_comes_nearer(x, &nearer) || !nearer) {
        blaze_guards_for[x] = 0x50;
        obj.step[x]++;
        return;
    }
    if (--blaze_guards_for[x] == 0) leaps_over(x, stage);
}
void blaze_stands_guard(u8 x)
{
    stands_guard(x, &STAGE1);
}
void blaze_s5_stands_guard(u8 x)
{
    stands_guard(x, &STAGE5);
}

/* ---- it dies ---- */

/* Two halves fly apart. `halves`: for both the parameter, the timer and the speeds. */
static void falls_apart(u8 x, const Stage *stage)
{
    for (int n = 0; n < 2; n++) {
        u8 half;
        game.other = n;
        if (!free_slot_from_30(&half, NULL)) break;
        object_make(stage->half, x, half);
        obj.left[half] = obj.left[x];
        obj.param[half] = rd(stage->halves + n);
        obj.timer[half] = rd(stage->halves + 2 + n);
        obj.speed_x[half] = rd(stage->halves + 4 + n);
        obj.speed_x_part[half] = rd(stage->halves + 6 + n);
        obj.speed_y[half] = rd(stage->halves + 8 + n);
        obj.speed_y_part[half] = rd(stage->halves + 10 + n);
    }
    object_clear(x);
}

void blaze_falls_apart(u8 x)
{
    falls_apart(x, &STAGE1);
}
void blaze_s5_falls_apart(u8 x)
{
    falls_apart(x, &STAGE5);
}
