/* What Death throws in the prologue (death_s0.c): the scythe, which flies at the hero, spins on the spot and goes
 * back to him, unless it is hit often enough: then it breaks, and its pieces burn on the ground. And later the big
 * green skull, which grows in front of him and falls on the carriage; a beaten one goes down in explosions. */
#include "ride.h"

enum { ENEMY = 2 };                                          /* obj.side */
enum { BROKEN = 0x80 };                                      /* obj.traits: its life has run out */

/* An animation, and gone at its end. */
static void moves_and_ends(u8 x, u16 pictures)
{
    if (animation_ended(x, pictures)) object_clear(x);
    else object_moves(x);
}

/* A piece on the ground: a small flame, which the ride leaves behind. */
static void burns(u8 x, int speed_y)
{
    obj.sheet[x] = 3;
    obj.picture[x] = 0;
    obj.speed_x[x] = -4;
    set_speed_y(x, speed_y);
    animation_restarts(x);
}

/* ---- the scythe ---- */

enum { SPINS = 0xBB69 };                                     /* an animation */
enum { SCYTHE_BREAKS = 4, SCYTHE_BLOWS_AWAY };               /* states */
#define scythe_for obj.v1                                    /* frames */

void scythe_s0_works(u8 x)
{
    scythe_s0_stopped(x);
    /* 0 scythe_s0_set_up, 1 scythe_s0_flies, 2 scythe_s0_spins, 3 scythe_s0_returns, 4 scythe_s0_breaks,
       5 scythe_s0_blows_away */
    run_nth(0xBADE, obj.state[x], x);
}

/* By the hero, or because Death has been beaten. */
void scythe_s0_stopped(u8 x)
{
    if (obj.state[x] == 0 || obj.state[x] >= SCYTHE_BREAKS) return;
    if (scythe_fate[x] == IT_BLOWS_AWAY) {
        play_sound(0x43);
        obj.state[x] = SCYTHE_BLOWS_AWAY;
    } else if (scythe_fate[x] == IT_BREAKS || (obj.traits[x] & BROKEN)) {
        play_sound(0x43);
        obj.state[x] = SCYTHE_BREAKS;
    }
}

/* At the hero's head. */
void scythe_s0_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = -0x20;
    object_moves_x(x);
    SET16(tmp[8], 0);
    SET16(tmp[0xA], -0x10);
    u8 angle = angle_to_hero_offset(x);
    SET16(tmp[0], 0x0280);
    set_speed_by_angle(angle, x);
    scythe_for[x] = 0x40;
}

void scythe_s0_flies(u8 x)
{
    animate(x, SPINS);
    obj.side[x] = ENEMY;
    object_moves(x);
    if (--scythe_for[x] != 0) return;
    scythe_for[x] = 0x40;
    obj.state[x]++;
}

void scythe_s0_spins(u8 x)
{
    animate(x, SPINS);
    if (--scythe_for[x] != 0) return;
    play_sound(0x43);
    obj.state[x]++;
}

/* Death catches it, and holds it for one of four times. */
void scythe_s0_returns(u8 x)
{
    animate(x, SPINS);
    SET16(tmp[8], obj.x[DEATH]);
    SET16(tmp[0xA], obj.y[DEATH]);
    u8 angle = angle_to_point(x);
    SET16(tmp[0], 0x0280);
    set_speed_by_angle(angle, x);
    object_moves(x);
    if (!scythe_s0_is_back(x)) return;
    obj.state[DEATH] = HOLDS_SCYTHE;
    death_pose[DEATH] = WITH_SCYTHE;
    obj.picture[FIGURE] = 1;
    animation_restarts(FIGURE);
    random_next(NULL);
    death_holds_for[DEATH] = rd(0xBBE5 + (game.random & 3));
    object_clear(x);
}

static u8 apart(u8 a, u8 b)
{
    return a < b ? b - a : a - b;
}

bool scythe_s0_is_back(u8 x)
{
    return apart(obj.x[x], obj.x[DEATH]) < 8 && apart(obj.y[x], obj.y[DEATH]) < 8;
}

void scythe_s0_breaks(u8 x)
{
    /* 0 scythe_s0_snaps, 1 scythe_s0_blade_falls, 2 scythe_s0_blade_burns */
    run_nth(0xBC1F, obj.step[x], x);
}

/* The object itself is the blade from now on. */
void scythe_s0_snaps(u8 x)
{
    scythe_s0_splinters(x);
    scythe_is_broken[DEATH] = 1;
    obj.side[x] = 0;
    animation_restarts(x);
    set_speed_x(x, 0);
    set_speed_y(x, -0x0400);
    obj.step[x]++;
}

void scythe_s0_splinters(u8 x)
{
    enum { FIRST = 0x20, PIECES = 7 };
    for (int n = 0; n < PIECES; n++) {
        object_clear(FIRST + n);
        object_make(SCYTHE_PIECE, x, FIRST + n);
        obj.timer[FIRST + n] = n;
    }
}

void scythe_s0_blade_falls(u8 x)
{
    animate(x, 0xBC98);
    gravity(x);
    object_moves_y(x);
    if (obj.y[x] < 0xB8) return;
    burns(x, -0x0200);
    obj.step[x]++;
}

void scythe_s0_blade_burns(u8 x)
{
    moves_and_ends(x, 0xBCCC);
}

/* Off to the left with the wind. */
void scythe_s0_blows_away(u8 x)
{
    animate(x, SPINS);
    add_speed_x(x, -0x0030);
    object_moves(x);
}

/* ---- the pieces of its handle; obj.timer: which ---- */

void scythe_piece_works(u8 x)
{
    /* 0 scythe_piece_set_up, 1 scythe_piece_falls, 2 scythe_piece_burns */
    run_nth(0xBD2E, obj.state[x], x);
}

void scythe_piece_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 piece = obj.timer[x], its = piece << 2;
    set_speed_x(x, rd16(0xBD66 + its));
    set_speed_y(x, rd16(0xBD68 + its));
    scythe_for[x] = rd(0xBD86 + piece);
    obj.picture[x] = 0x28 + piece;
}

void scythe_piece_falls(u8 x)
{
    gravity(x);
    object_moves(x);
    if (--scythe_for[x] != 0) return;
    burns(x, -0x0100);
    obj.state[x]++;
}

void scythe_piece_burns(u8 x)
{
    moves_and_ends(x, 0xBDCB);
}

/* ---- the skull ---- */

enum { DOWN_TO_THE_LEFT = 0x68 };                            /* an angle */

void green_skull_works(u8 x)
{
    green_skull_glows();
    /* 0 green_skull_set_up, 1 green_skull_grows, 2 green_skull_flies, 3 green_skull_bursts */
    call_at_xy(go(nth(0xBECE, obj.state[x])), x, obj.state[x] << 1);
}

/* Its colors change with every frame. */
void green_skull_glows(void)
{
    colors_animate(0x8F + (game.frame & 1), 4);
}

void green_skull_set_up(u8 x)
{
    object_set_up(x, NULL);
    play_sound(0x1C);
}

/* A ball in Death's hands at first. */
void green_skull_grows(u8 x)
{
    copy_place(DEATH, x);
    if (!animation_ended(x, 0xBF16)) return;
    SET16(tmp[0], 0x0400);
    set_speed_by_angle(DOWN_TO_THE_LEFT, x);
    obj.side[x] = ENEMY;
    obj.state[x]++;
}

void green_skull_flies(u8 x)
{
    animate(x, 0xBF8E);
    object_moves(x);
    green_skull_leaves_trail(x);
    if (!(obj.traits[x] & BROKEN)) return;
    set_speed_x(x, 0x00C0);
    set_speed_y(x, -0x0300);
    obj.side[x] = 0;
    animation_restarts(x);
    obj.state[x]++;
}

void green_skull_leaves_trail(u8 x)
{
    u8 ball;
    if ((game.frame & 3) == 0 && free_slot_from_20(&ball)) object_make(GREEN_TRAIL, x, ball);
}

/* Down behind the carriage, until it is out of the picture. */
void green_skull_bursts(u8 x)
{
    animate(x, 0xBFDC);
    add_speed_x(x, -0x0008);
    add_speed_y(x, 0x0020);
    object_moves(x);
    green_skull_blast_if_due(x);
}

/* Explosions: eight in every 64 frames, each at its own time and place. */
void green_skull_blast_if_due(u8 x)
{
    enum { WHEN = 0xC028, WHERE = 0xC030, BLASTS = 8 };
    u8 flame, n = 0;

    while ((game.frame & 0x3F) != rd(WHEN + n)) {
        if (++n >= BLASTS) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_20(&flame)) return;
    object_make(RIDE_FLAME, x, flame);
    play_sound(0x18);
    obj.speed_x[flame] = rd(WHERE + n * 2);                  /* a step of that many pixels; it gets its speed later */
    obj.speed_y[flame] = rd(WHERE + 1 + n * 2);
    object_moves(flame);
}

/* ---- flames ---- */

/* The skull's explosions, and the sparks that the whip strikes from Death: obj.timer says which colors. */
void ride_flame_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        set_speed_y(x, -0x0180);
        obj.speed_x[x] = -4;
        obj.palette[x] = rd(0xC061 + obj.timer[x]);
        return;
    }
    moves_and_ends(x, 0xC076);
}

/* Green balls behind the skull, which get smaller. */
void green_trail_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        random_next(NULL);
        obj.speed_y[x] = (game.random & 0x1F) - 0x10;
        obj.speed_x[x] = 0x18;
        object_moves(x);
        SET16(tmp[0], 0x0100);
        set_speed_by_angle(DOWN_TO_THE_LEFT, x);
        return;
    }
    moves_and_ends(x, 0xC0FC);
}
