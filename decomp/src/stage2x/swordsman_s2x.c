/* The swordsman in black, as stage 2' has it, on the bridge (enemies/swordsman.c has what stage 5' shares). It
 * drops in, keeps the hero at a distance of 80 to 110 pixels, going to and fro, and every so often attacks:
 * slashing as it runs, or with a leap and a strike from the air. At an edge or a wall it jumps back. A strong hit
 * knocks it off its feet, but not as it slashes. Beaten, it flies to pieces.
 *
 * Its sword is an object of its own, in the slot behind it: nothing to be seen, only the box that hurts. */
#include "objects.h"

enum { SWORD = 0x2D, PIECE = 0x34, SHADOW, FLAMES = 0x9B, SMALL_FLAMES };                            /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, JUMPS_BACK, ATTACKS, IS_KNOCKED, FALLS_APART };                  /* its states */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { TO_THE_RIGHT = 1 };                                   /* way_to_hero */
enum { FLOOR = 1, WALLS = 2, STAND_ON_IT = 8, KEEP_OUT = 0x20 };                  /* for probe_level */
enum { ITS_SIZE = 6 };                                       /* which places it feels at */
enum { WALKS = 0xC356 };                                     /* a table: swordsman_steps */
enum { FIRST_PICTURE = 0x27, JUMPING = 0x36, LANDED = 0x39 };

#define attacks_in obj.timer                                 /* frames */
#define goes_right obj.v1
#define waits_for obj.v3
#define its_frames obj.v4                                    /* counts them; nobody asks */
#define can_be_knocked obj.v5
/* a piece of it */
#define which_piece obj.timer
#define piece_flies_for obj.v1

static void starts_over(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void goes_over_to(u8 x, u8 state)
{
    starts_over(x);
    obj.state[x] = state;
    obj.step[x] = 0;
}

static void takes_box(u8 x, u16 boxes, u8 which)
{
    u16 box = boxes + (u8)(which << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* What the level has where it goes, by its feet or by its sides. */
static bool has_floor_ahead(u8 x)
{
    return probes.kind[(s8)obj.speed_x[x] >= 0 ? 2 : 1] & 1;
}

static bool has_wall_at(bool right)
{
    u8 n = right ? 2 : 0;
    return (probes.kind[n] | probes.kind[n + 1]) & 2;
}

void swordsman_s2x_works(u8 x)
{
    its_frames[x]++;
    face_hero_in_states(x, 0xC293);
    swordsman_s2x_minds_hits(x);
    swordsman_s2x_dies_when_beaten(x);
    swordsman_s2x_box_by_picture(x);
    /* 0 swordsman_s2x_set_up, 1 swordsman_s2x_lands, 2 swordsman_s2x_comes_closer, 3 swordsman_s2x_backs_off,
       4 swordsman_s2x_jumps_back, 5 swordsman_s2x_attacks, 6 swordsman_s2x_is_knocked, 7 swordsman_s2x_falls_apart */
    run_nth(0xC272, obj.state[x], x);
}

void swordsman_s2x_minds_hits(u8 x)
{
    if (can_be_knocked[x] == 0 || obj.state[x] >= IS_KNOCKED) return;
    object_harm_by_hit(x, 0xABCD);
    if (tmp[0] == 0) return;
    obj.state[x] = IS_KNOCKED;
    obj.step[x] = 0;
}

/* It also dies half a screen above or below the picture. */
void swordsman_s2x_dies_when_beaten(u8 x)
{
    bool far_out = obj.y_page[x] != 0 && ((s8)obj.y_page[x] < 0) == ((s8)obj.y[x] >= 0);
    if (obj.traits[x] & DEAD || far_out) obj.state[x] = FALLS_APART;
}

void swordsman_s2x_box_by_picture(u8 x)
{
    takes_box(x, 0xC6FF, rd(0xC6E6 + (u8)(obj.picture[x] - FIRST_PICTURE)));
}

void swordsman_s2x_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(x + 1);
    object_make(SWORD, x, x + 1);
    can_be_knocked[x] = 1;
    attacks_in[x] = 0x50;
}

void swordsman_s2x_lands(u8 x)
{
    if (fall_and_probe_middle(ITS_SIZE, x)) obj.state[x]++;
}

/* ---- on its feet ---- */

void swordsman_s2x_comes_closer(u8 x)
{
    swordsman_steps(x, 0, WALKS);
    goes_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    swordsman_s2x_walks_until(x);
}

void swordsman_s2x_backs_off(u8 x)
{
    swordsman_steps(x, 2, WALKS);
    goes_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    swordsman_s2x_walks_until(x);
}

/* Until it is time to attack, or there is no more floor, or a wall. */
void swordsman_s2x_walks_until(u8 x)
{
    arg[4] = ITS_SIZE;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (probes.kind[0] & probes.kind[1] & probes.kind[2] & 1) {
        arg[4] = ITS_SIZE;
        probe_level(WALLS | KEEP_OUT, x);
        if (!has_wall_at(goes_right[x])) {
            if (--attacks_in[x] == 0) goes_over_to(x, ATTACKS);
            return;
        }
    }
    goes_over_to(x, JUMPS_BACK);
}

/* A step of its run; where it can't go on it turns round. True when it can. */
bool swordsman_s2x_minds_edge(u8 x)
{
    object_moves_x(x);
    arg[4] = ITS_SIZE;
    probe_level(FLOOR, x);
    if (has_floor_ahead(x)) {
        arg[4] = ITS_SIZE;
        probe_level(WALLS, x);
        if (!has_wall_at((s8)obj.speed_x[x] >= 0)) return true;
    }
    turn_speed_x(x);
    object_moves_x(x);
    return false;
}

void swordsman_s2x_jumps_back(u8 x)
{
    /* 0 swordsman_s2x_jumps, 1 swordsman_crouches, 2 swordsman_s2x_lands_from_jump, 3 swordsman_comes_on */
    run_nth(0xC432, obj.step[x], x);
}

void swordsman_s2x_jumps(u8 x)
{
    set_speed_x(x, rd(0xC45C + goes_right[x]) << 8);
    set_speed_y(x, -0x0300);
    obj.picture[x] = JUMPING;
    waits_for[x] = 8;
    obj.step[x]++;
}

void swordsman_s2x_lands_from_jump(u8 x)
{
    if (!fall_and_probe_middle(ITS_SIZE, x)) return;
    waits_for[x] = 0x0C;
    obj.picture[x] = LANDED;
    obj.step[x]++;
}

/* ---- its attacks ---- */

void swordsman_s2x_attacks(u8 x)
{
    /* 0 swordsman_chooses_attack, 1 swordsman_s2x_slashes,
       2 swordsman_leaps, 3 swordsman_s2x_prepares_leap, 4 swordsman_s2x_strikes_from_air, 5 swordsman_backs_off */
    run_nth(0xC49F, obj.step[x], x);
}

/* Eight pixels with each picture; from the stroke itself on it leaves shadows behind. */
void swordsman_s2x_slashes(u8 x)
{
    enum { SLASH_BEGINS = 0x2B };                            /* a picture */
    bool ended;
    u8 shadow;

    can_be_knocked[x] = 0;
    SET16(arg[0], 0xC50C);
    bool changed = animate_step(x, NULL, &ended);
    if (ended) {
        can_be_knocked[x] = 1;
        obj.state[x] = BACKS_OFF;
        return;
    }
    if (!changed) return;
    if (obj.picture[x] == SLASH_BEGINS) play_sound(0x46);
    obj.speed_x[x] = rd(0xC50A + goes_right[x]);
    if (!swordsman_s2x_minds_edge(x) || obj.picture[x] < SLASH_BEGINS) return;
    if (!free_slot_from_30(&shadow, NULL)) return;
    object_make(SHADOW, x, shadow);
    obj.left[shadow] = obj.left[x];
    obj.timer[shadow] = obj.picture[x];
}

/* Still on the ground, the sword over its head. */
void swordsman_s2x_prepares_leap(u8 x)
{
    if (!animation_ended(x, 0xC590)) return;
    starts_over(x);
    obj.step[x]++;
}

void swordsman_s2x_strikes_from_air(u8 x)
{
    animate(x, 0xC5BA);
    if (!fall_and_probe_middle(ITS_SIZE, x)) return;
    play_sound(2);
    waits_for[x] = 0x18;
    obj.picture[x] = LANDED;
    obj.step[x]++;
}

/* ---- hit, and beaten ---- */

/* Away from the hero in an arc. */
void swordsman_s2x_is_knocked(u8 x)
{
    if (obj.step[x] == 0) {
        set_speed_x(x, nth(0xC602, way_to_hero(x) & TO_THE_RIGHT));
        set_speed_y(x, -0x0300);
        obj.picture[x] = JUMPING;
        obj.step[x]++;
        return;
    }
    if (!fall_and_probe_middle(ITS_SIZE, x)) return;
    starts_over(x);
    obj.state[x] = BACKS_OFF;
}

void swordsman_s2x_falls_apart(u8 x)
{
    enum { PIECES = 8 };
    u8 piece;

    object_clear(x + 1);
    for (u8 n = 0; n < PIECES; n++) {
        game.other = n;
        if (!free_slot_from_30(&piece, NULL)) break;
        object_make(PIECE, x, piece);
        obj.left[piece] = obj.left[x];
        game.self = x;
        /* six bytes for each: which picture, how long, and its speed */
        u16 its = 0xC674 + 6 * n;
        which_piece[piece] = rd(its);
        piece_flies_for[piece] = rd(its + 1);
        set_speed_x(piece, rd16_high_first(its + 2));
        set_speed_y(piece, rd16_high_first(its + 4));
    }
    obj.kind[x] = SMALL_FLAMES;
    obj.state[x] = 0;
}

/* Its speed is for a hero on the left. */
void swordsman_s2x_piece_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = rd(0xC787 + which_piece[x]);
        if (way_to_hero(x) & TO_THE_RIGHT) turn_speed_x(x);
        return;
    }
    if (--piece_flies_for[x] == 0) {
        obj.kind[x] = FLAMES;
        obj.state[x] = 0;
        return;
    }
    gravity(x);
    object_moves(x);
}

/* ---- the sword ---- */

void swordsman_s2x_sword_works(u8 x)
{
    enum { LAST_BOX = 0x13 };
    u8 swordsman = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place_from(x, swordsman);
    obj.side[x] = obj.side[swordsman];
    u8 box = obj.picture[swordsman] - FIRST_PICTURE;
    takes_box(x, 0xC71B, box < LAST_BOX ? box : LAST_BOX);
    obj.left[x] = obj.left[swordsman];
}
