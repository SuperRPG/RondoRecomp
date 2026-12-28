/* The minotaur, the boss of stage 3. The hero comes into the hall and finds a closed door; it bursts, two eyes glow in
 * the dark behind it, and a red bull as tall as two men with a long axe steps into the light and jumps out.
 *
 * It keeps at the axe's length from the hero, walking up and back, and after a while does one of these, by chance and
 * by how much life it has left: it swings the axe, leaps at them with it, breathes a yellow cloud, strikes the floor so
 * that stones fly up, or lowers its horns and charges, until they are stuck in the wall. A blow of a weapon throws it
 * back; three of them, and it strikes next.
 *
 * When its life has run out it throws the axe away, roars, runs up to the hero and leaps once more, with a burning
 * fist. It takes fire up there, falls, and is a heap of bones. What belongs to it is in minotaur_hall.c. */
#include "minotaur.h"

enum { FLOOR_Y = 0x98 };
enum { WALL = 2 };                                           /* probes.kind */
enum { FLOOR = 1, WALLS = 2, KEEP_OUT = 0x20 };              /* probe_level */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { HERO_IS_RIGHT = 1 };                                  /* way_to_hero */

#define attacks_in obj.timer                                 /* frames */
#define frames_left obj.v1                                   /* until it can move again */
#define walks_way obj.v2                                     /* 1 right; not always the way it faces */
#define attacks_done obj.v3
#define clock obj.v4                                         /* counts its frames */
#define light_step obj.v6
#define bounces obj.v7
#define blows_taken obj.v8                                   /* since it attacked last */

static void starts_animation(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void faces_hero(u8 x)
{
    obj.left[x] = way_to_hero(x) & HERO_IS_RIGHT;
}

/* It has done what it did, and walks again. */
static void walks_again(u8 x)
{
    starts_animation(x);
    obj.state[x] = WALKS_UP;
}

static void next_step_from_start(u8 x)
{
    starts_animation(x);
    obj.step[x]++;
}

static bool wall_is_ahead(u8 x)
{
    u8 side = (s8)obj.speed_x[x] < 0 ? 0 : 2;
    return (probes.kind[side] | probes.kind[side + 1]) & WALL;
}

/* A step of the animation: true when it has come to `picture`. */
static bool comes_to_picture(u8 x, u16 pictures, u8 picture, bool *ended)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, ended) && obj.picture[x] == picture;
}

void minotaur_works(u8 x)
{
    clock[x]++;
    minotaur_turns_to_hero(x);
    minotaur_is_struck(x);
    minotaur_is_beaten(x);
    minotaur_box(x);
    minotaur_does_its_state(x);
    if (minotaur_is_seen[x] != 0) tiles_put(obj.picture[x] + 0x82, 5);
}

/* Every eighth frame, in the states in which it can. */
void minotaur_turns_to_hero(u8 x)
{
    if ((clock[x] & 7) == 0 && rd(0xB596 + obj.state[x]) != 0) faces_hero(x);
}

/* A weapon throws it back in some states; obj.act says how much it hurts. */
void minotaur_is_struck(u8 x)
{
    u8 state = obj.state[x];
    obj.act[x] = rd(0xB5D2 + state);
    if (rd(0xB5E2 + state) == 0 || obj.hit_by[x] < HIT_BY_WEAPON) return;
    obj.state[x] = IS_THROWN_BACK;
    obj.step[x] = 0;
    starts_animation(x);
}

void minotaur_is_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] == DIES) return;
    play_sound(0xB7);
    starts_animation(x);
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

/* Where it can be hit, by its picture. */
void minotaur_box(u8 x)
{
    if (obj.side[x] == 0) return;
    obj.side[x] = 2;
    u16 box = 0xC207 + (u8)((obj.picture[x] - 1) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

void minotaur_does_its_state(u8 x)
{
    /* 0 minotaur_set_up, 1 minotaur_breaks_door, 2 minotaur_waits_in_dark, 3 minotaur_comes_to_light,
       4 minotaur_jumps_out, 5 minotaur_walks_up, 6 minotaur_walks_back, 7 minotaur_chooses, 8 minotaur_swings_axe,
       9 minotaur_holds_back, 10 minotaur_leap, 11 minotaur_breathes, 12 minotaur_charge, 13 minotaur_hits_floor,
       14 minotaur_recoil, 15 minotaur_dies */
    run_nth(0xB65E, obj.state[x], x);
}

/* ---- it comes ---- */

void minotaur_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.timer[x] = 0x60;
    object_clear(AXE_SLOT);
    object_make(AXE, x, AXE_SLOT);
}

/* When the hall is in the picture; the camera stays there from then on. */
void minotaur_breaks_door(u8 x)
{
    if (layers.x_page[0] != HALL_PAGE || --obj.timer[x] != 0) return;
    draw_picture(OPEN_DOOR, 0);
    minotaur_makes_splinters(x);
    play_sound(0x56);
    layers.last_page = HALL_PAGE;
    layers.last_x = 0x80;
    obj.timer[x] = 0x60;
    obj.state[x]++;
}

/* The pieces of the door: picture, place and speed of each are in a table. */
void minotaur_makes_splinters(u8 x)
{
    enum { SPLINTERS = 0x18 };
    u8 splinter;

    for (u8 n = 0; n < SPLINTERS; n++) {
        game.other = n;
        if (!free_slot_from_20(&splinter)) return;
        object_make(SPLINTER, x, splinter);
        game.self = x;
        u16 its = 0xABE8 + (n << 3);
        obj.timer[splinter] = rd(its);
        obj.speed_x[splinter] = rd(its + 1);
        obj.speed_y[splinter] = rd(its + 2);
        obj.v2[splinter] = rd(its + 3);
        obj.v3[splinter] = rd(its + 4);
        obj.v4[splinter] = rd(its + 5);
        obj.v5[splinter] = rd(its + 6);
    }
}

void minotaur_waits_in_dark(u8 x)
{
    if (--obj.timer[x] != 0) return;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    minotaur_is_seen[x] = 1;
    obj.timer[x] = 1;
    obj.state[x]++;
}

/* First its eyes, then more and more of it, by a list of pictures, colors and times. */
void minotaur_comes_to_light(u8 x)
{
    enum { LIGHT_STEPS = 0xB729, LIST_ENDS = 0xFF };
    if (--obj.timer[x] == 0) {
        light_step[x]++;
        obj.timer[x] = rd(LIGHT_STEPS + 2 + (u8)(light_step[x] << 2));
    }
    u16 its = LIGHT_STEPS + (u8)(light_step[x] << 2);
    u8 picture = rd(its);
    if (picture != LIST_ENDS) {
        obj.picture[x] = picture;
        colors_animate(rd(its + 1), 5);
        return;
    }
    game.flags |= BOSS_BAR_SHOWN;
    obj.picture[x] = 0x2D;
    obj.speed_x[x] = 1;
    obj.speed_y[x] = -6;
    obj.side[x] = 2;
    attacks_in[x] = 0x30;
    obj.state[x]++;
}

void minotaur_jumps_out(u8 x)
{
    if (!minotaur_flies(x)) return;
    play_sound(0x4A);
    obj.state[x]++;
}

/* True when it is down on the floor. */
bool minotaur_flies(u8 x)
{
    arg[4] = 4;
    probe_level(WALLS | KEEP_OUT, x);
    object_moves(x);
    gravity_to_limit(x);
    if (obj.y[x] < FLOOR_Y) return false;
    obj.y[x] = FLOOR_Y;
    return true;
}

/* ---- it walks ---- */

void minotaur_walks_up(u8 x)
{
    if (minotaur_wants_attack(x)) return;
    minotaur_steps(x);
    walks_way[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x28) obj.state[x] = WALKS_BACK;
}

void minotaur_walks_back(u8 x)
{
    if (minotaur_wants_attack(x)) return;
    minotaur_steps(x);
    walks_way[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x40) obj.state[x] = WALKS_UP;
}

/* It moves with each new picture, not in between. */
void minotaur_steps(u8 x)
{
    if (!animate(x, 0xB7F8)) return;
    obj.speed_x[x] = rd(0xB805 + walks_way[x]);
    minotaur_moves_or_turns(x);
}

/* True when it was at a wall. */
bool minotaur_moves_or_turns(u8 x)
{
    object_moves_x(x);
    arg[4] = 4;
    probe_level(WALLS, x);
    if (!wall_is_ahead(x)) return false;
    turn_speed_x(x);
    object_moves_x(x);
    return true;
}

bool minotaur_wants_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return false;
    }
    starts_animation(x);
    obj.state[x] = CHOOSES;
    blows_taken[x] = 0;
    attacks_done[x]++;
    attacks_in[x] = rd(0xB830 + (attacks_done[x] & 3));
    return true;
}

/* By chance, from another list for each quarter of its life. */
void minotaur_chooses(u8 x)
{
    /* (the game asks for the state, which is never 0 here; perhaps the step was meant) */
    if (obj.state[x] != 0) {
        if (!animation_ended(x, 0xB8D2)) return;
    } else if (obj.picture[x] == 4) {
        obj.step[x]++;
        return;
    }
    obj.picture[x] = 2;
    faces_hero(x);
    obj.anim_wait[x] = 0;
    u8 list = (obj.life[x] >> 1) & 0xF0;
    random_next(NULL);
    obj.state[x] = rd(0xB89D + rd(0xB8A2 + (u8)((game.random & 0x0F) + list)));
    obj.step[x] = 0;
}

/* ---- the axe ---- */

void minotaur_swings_axe(u8 x)
{
    bool ended;

    if (obj.step[x] == 0) {
        if (distance_x(x, NULL) >= 0x58) obj.state[x] = HOLDS_BACK;
        obj.step[x]++;
        return;
    }
    if (comes_to_picture(x, 0xBC00, 0x12, &ended)) {
        play_sound(0x2C);
        obj.speed_x[x] = rd(0xBC07 + obj.left[x]);
        minotaur_moves_or_turns(x);
    }
    if (ended) walks_again(x);
}

/* The hero is too far away for the axe: it only stands there for a moment. */
void minotaur_holds_back(u8 x)
{
    if (animation_ended(x, 0xBC22)) walks_again(x);
}

/* ---- it leaps at the hero with the axe ---- */

void minotaur_leap(u8 x)
{
    /* 0 minotaur_crouches, 1 minotaur_leaps, 2 minotaur_lands */
    run_nth(0xB8E9, obj.step[x], x);
}

void minotaur_crouches(u8 x)
{
    if (!animation_ended(x, 0xB936)) return;
    play_sound(0xB5);
    starts_animation(x);
    u16 speeds = 0xB93F + (distance_x(x, NULL) >> 5 << 2);           /* the further, the faster */
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    obj.step[x]++;
    if (obj.left[x] != 0) turn_speed_x(x);
}

void minotaur_leaps(u8 x)
{
    animate(x, 0xB97D);
    if (!minotaur_flies(x)) return;
    play_sound(0x4A);
    frames_left[x] = 0x28;
    obj.step[x]++;
}

void minotaur_lands(u8 x)
{
    if (--frames_left[x] == 0) walks_again(x);
}

/* ---- its breath ---- */

void minotaur_breathes(u8 x)
{
    bool ended;

    if (comes_to_picture(x, 0xB9D5, 0x15, &ended)) {
        play_sound(0x20);
        object_make(BREATH, x, BREATH_SLOT);
        obj.left[BREATH_SLOT] = obj.left[x];
    }
    if (!ended) return;
    object_clear(BREATH_SLOT);
    walks_again(x);
}

/* ---- horns first ---- */

void minotaur_charge(u8 x)
{
    /* 0 minotaur_lowers_horns, 1 minotaur_charges, 2 minotaur_is_stuck, 3 minotaur_jumps_free */
    run_nth(0xB9EE, obj.step[x], x);
}

void minotaur_lowers_horns(u8 x)
{
    bool ended;

    SET16(arg[0], 0xBA3C);
    if (animate_step(x, NULL, &ended)) {
        obj.speed_x[x] = rd(0xBA38 + obj.left[x]);
        minotaur_moves_or_turns(x);
        minotaur_moves_or_turns(x);
    }
    if (!ended) return;
    play_sound(0xB6);
    walks_way[x] = obj.left[x];
    set_speed_x(x, rd(0xBA3A + obj.left[x]) << 8);
    set_speed_y(x, 0);
    obj.picture[x] = 0x19;
    obj.step[x]++;
}

void minotaur_charges(u8 x)
{
    object_moves_x(x);
    arg[4] = 6;
    probe_level(WALLS | KEEP_OUT, x);
    if (!wall_is_ahead(x)) return;
    frames_left[x] = 0x60;
    next_step_from_start(x);
}

void minotaur_is_stuck(u8 x)
{
    minotaur_sheds_chips(x);
    animate(x, nth(0xBAA5, obj.left[x]));
    if (--frames_left[x] != 0) return;
    obj.speed_x[x] = rd(0xBABB + obj.left[x]);
    obj.speed_y[x] = -7;
    next_step_from_start(x);
}

/* Out of the wall, as it pulls. */
void minotaur_sheds_chips(u8 x)
{
    u8 chip;

    if ((clock[x] & 3) != 0) return;
    play_sound(0x19);
    if (!free_slot_from_20(&chip)) return;
    object_make(CHIP, x, chip);
    obj.timer[chip] = 1;
    random_next(NULL);
    obj.v1[chip] = game.random & 7;
}

void minotaur_jumps_free(u8 x)
{
    animate(x, 0xBAFD);
    if (minotaur_flies(x)) walks_again(x);
}

/* ---- it strikes the floor ---- */

void minotaur_hits_floor(u8 x)
{
    enum { STONES = 5 };
    bool ended;
    u8 stone;

    SET16(arg[0], 0xBB1F);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) obj.state[x] = WALKS_UP;
    if (!changes) return;
    minotaur_cracks_floor(x);
    if (obj.picture[x] != 0x27) return;
    play_sound(0xB5);
    for (u8 n = 0; n < STONES && free_slot_from_20(&stone); n++) {
        object_make(STONE, x, stone);
        obj.left[stone] = obj.left[x];
        obj.timer[stone] = n;
    }
}

/* Two cells of the floor below it are drawn cracked. */
void minotaur_cracks_floor(u8 x)
{
    enum { FLOOR_CELLS = 0x0600, CRACKED = 0x518F };
    if (obj.picture[x] != 0x24) return;
    play_sound(0x19);
    vdc_select_write();
    u8 column = (obj.x_page[x] << 8 | obj.x[x]) + (layers.x_page[0] << 8 | layers.x[0]) >> 3 & 0x3F;
    chip_put(FLOOR_CELLS + column);
    vdc_step_1();
    vdc_select_data();
    chip_put(CRACKED);
    chip_put(CRACKED);
}

/* ---- a weapon throws it back ---- */

void minotaur_recoil(u8 x)
{
    /* 0 minotaur_is_thrown_back, 1 minotaur_flies_back, 2 minotaur_parries (nothing goes on to that) */
    run_nth(0xBC41, obj.step[x], x);
}

void minotaur_is_thrown_back(u8 x)
{
    play_sound(0xB8);
    set_speed_x(x, nth(0xBC6B, obj.left[x]));
    set_speed_y(x, -0x0340);
    obj.step[x]++;
}

/* Each blow makes it attack sooner. */
void minotaur_flies_back(u8 x)
{
    animate(x, 0xBC9B);
    if (!minotaur_flies(x)) return;
    starts_animation(x);
    obj.state[x] = WALKS_BACK;
    attacks_in[x] >>= 1;
    if (++blows_taken[x] >= 3) attacks_in[x] = 0;
}

void minotaur_parries(u8 x)
{
    obj.act[x] = 4;
    minotaur_hit_glances_off(4, x);                          /* (which does nothing with a 4) */
    if (animation_ended(x, 0xBCC3)) walks_again(x);
}

void minotaur_hit_glances_off(u8 hit_by, u8 x)
{
    if (hit_by < HIT_BY_WEAPON) return;
    play_sound(0x11);
    obj.v11[x] = 6;
}

/* ---- its end ---- */

void minotaur_dies(u8 x)
{
    hero.cannot_die = 1;
    /* 0 minotaur_drops_axe, 1 minotaur_roars, 2 minotaur_runs_up, 3 minotaur_strikes_upward,
       4 minotaur_burns_and_falls */
    run_nth(0xBCF2, obj.step[x], x);
}

void minotaur_drops_axe(u8 x)
{
    faces_hero(x);
    object_clear(BREATH_SLOT);
    object_make(DROPPED_AXE, x, BREATH_SLOT);
    obj.left[BREATH_SLOT] = obj.left[x];
    object_clear(LIGHT_SLOT);
    object_make(LIGHT, x, LIGHT_SLOT);
    obj.step[x]++;
}

void minotaur_roars(u8 x)
{
    bool ended;

    minotaur_flies(x);
    if (comes_to_picture(x, 0xBD57, 0x3E, &ended)) play_sound(0x19);
    if (!ended) return;
    faces_hero(x);
    set_speed_x(x, rd(0xBDB7 + obj.left[x]) << 8);
    obj.step[x]++;
}

/* To the wall, wherever the hero is. */
void minotaur_runs_up(u8 x)
{
    animate(x, 0xBDB2);
    floor_chip_flies(clock[x], x);
    if (!minotaur_moves_or_turns(x)) return;
    obj.speed_x[x] = rd(0xBDB9 + obj.left[x]);
    obj.speed_y[x] = -6;
    next_step_from_start(x);
}

/* The leap with the burning fist, from here on four times as slow. */
void minotaur_strikes_upward(u8 x)
{
    if ((clock[x] & 3) != 0) return;
    animate(x, 0xBE1A);
    gravity(x);
    object_moves_y(x);
    if ((s8)obj.speed_y[x] < 0) return;
    obj.timer[x] = 0x40;
    starts_animation(x);
    set_speed_x(x, 0);
    obj.side[x] = 0;
    obj.step[x]++;
}

void minotaur_burns_and_falls(u8 x)
{
    if ((clock[x] & 3) != 0) return;
    if (animation_ended(x, 0xBE76)) {
        minotaur_is_seen[x] = 0;
        object_clear(AXE_SLOT);
        obj.kind[x] = REMAINS;
        obj.state[x] = 0;
        return;
    }
    obj.timer[x]--;
    minotaur_bursts(x);
    minotaur_chars(x);
    if (!minotaur_flies(x)) return;
    set_speed_y(x, nth(0xBE83, bounces[x]));
    if (bounces[x] != 2) bounces[x]++;
}

/* Flames come out of it, at the times and places of a table. */
void minotaur_bursts(u8 x)
{
    enum { BURSTS = 0x10, BURST_TIMES = 0xBEC3, BURST_PLACES = 0xBED3 };
    u8 flames;

    u8 n = 0;
    while (obj.timer[x] != rd(BURST_TIMES + n)) {
        if (++n >= BURSTS) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(BIG_FLAMES, x, flames);
    play_sound(0x18);
    obj.speed_x[flames] = rd(BURST_PLACES + (n << 1));
    obj.speed_y[flames] = rd(BURST_PLACES + 1 + (n << 1));
    object_moves(flames);
}

/* In its last three pictures it gets darker. */
void minotaur_chars(u8 x)
{
    u8 last = obj.picture[x] - 0x48;
    if (last < 3) colors_animate(rd(0xBF09 + last), 5);
}
