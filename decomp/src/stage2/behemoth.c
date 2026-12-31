/* The behemoth (stage 2): a horned beast as tall as the hall. At the end of the hall the ground shakes, the wall behind
 * the hero bursts, and it comes in through the hole and after them. It can't be driven back, only outrun: it stops
 * where the hero leaves by the door, breaks that door down in the next room, and comes on until it is at the rocks
 * there, where it goes to pieces by itself. (Enough hits end it before that.) Candles and enemies it gets to are gone.
 *
 * It is three objects, one behind the other in the slots: the head, a paw, and the body. The body goes to the right,
 * the other two are put where it is; when the head dies the paw follows, and then the body. Here are also what
 * announces it, and the pieces of the wall and the door. */
#include "../hero/hero.h"

enum { WALL_PIECE = 0x3F, HEAD = 0xAA, PAW, BODY };          /* kinds */
enum { FLAMES = 0x9D, BIG_FLAMES };
enum { HEAD_SLOT = 0x4B, BODY_SLOT = 0x4D };
enum { STAYS_AWAY = 1 };                                     /* game.stage_flag: it is dead, or won't come */
enum { KILL_ALL = 2 };                                       /* game.wiped_out */
enum { NOT_REMOVED_OUTSIDE = 2 };                            /* obj.flags */
enum { SEES_THE_END = 0x20, DEAD = 0x80 };                   /* obj.traits: the room is over; its life has run out */
enum { WORKS_AT_ANY_SPEED = 0x87 };                          /* what stays of obj.class: never slowed */

static void picture_shakes(u16 heights, u8 n)
{
    set_pair(&layers.shake_y_high, &layers.shake_y, nth(heights, n & 7));
}

static void picture_stands_still(void)
{
    layers.shake_y = 0;
    layers.shake_y_high = 0;
}

/* ---- it comes: an invisible object ---- */

void behemoth_arrival_works(u8 x)
{
    /* 0 behemoth_arrival_set_up, 1 behemoth_arrival_waits, 2 behemoth_arrival_shakes_hall, 3 behemoth_arrival_ends */
    run_nth(0xABEF, obj.state[x], x);
}

/* The hero can only stand there, and what else is in the hall dies. */
void behemoth_arrival_set_up(u8 x)
{
    object_set_up(x, NULL);
    mark_gone(x);
    game.stage_flag = 0;
    obj.timer[x] = 0x40;
    scripted_for[HERO] = 0x10;
    hero.in_scene = 2;
    scripted_pad[HERO] = 0;
    game.wiped_out = KILL_ALL;
}

/* Until a stopwatch or an item crash is over. */
void behemoth_arrival_waits(u8 x)
{
    scripted_for[HERO] = 0x10;
    if (game.slowed != 0) return;
    scripted_for[HERO] = 0xC0;
    sounds_stop();
    play_sound(0x56);
    game.wiped_out = 0;
    obj.state[x]++;
}

void behemoth_arrival_shakes_hall(u8 x)
{
    enum { HALL_WITH_HOLE = 3 };                             /* a picture of the background */
    if (--obj.timer[x] != 0) {
        picture_shakes(0xAC60, obj.timer[x]);
        return;
    }
    draw_picture(HALL_WITH_HOLE, 0);
    behemoth_breaks_wall(x);
    obj.timer[x] = 0x80;
    obj.state[x]++;
}

void behemoth_arrival_ends(u8 x)
{
    if (--obj.timer[x] != 0) {
        picture_shakes(0xAC9F, obj.timer[x]);
        return;
    }
    picture_stands_still();
    game.slowed = 0;
    object_clear(HEAD_SLOT);
    object_make(HEAD, x, HEAD_SLOT);
    object_clear(x);
}

/* ---- the wall ---- */

#define piece_look obj.timer
#define piece_waits obj.v1                                   /* frames */

/* Pieces of the window, of stone and of ornaments, as many as there are slots free for. */
void behemoth_breaks_wall(u8 x)
{
    enum { PIECES = 0x18 };
    u8 piece;

    for (u8 n = 0; n < PIECES; n++) {
        game.other = n;
        if (!free_slot_from_20(&piece)) return;
        obj.kind[piece] = WALL_PIECE;
        game.self = x;
        u16 its = 0xACFE + (n << 3);
        piece_look[piece] = rd(its);
        obj.x[piece] = rd(its + 1);
        obj.y[piece] = rd(its + 2);
        set_speed_x(piece, rd16_high_first(its + 3));
        set_speed_y(piece, rd16_high_first(its + 5));
        piece_waits[piece] = rd(its + 7);
    }
}

void broken_wall_piece_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (piece_waits[x] != 0) {
        piece_waits[x]--;
        return;
    }
    animate(x, nth(0xADE7, piece_look[x]));
    gravity(x);
    object_moves(x);
}

/* ---- the door of the next room, in four pieces: they stand there for a moment, and then fly off ---- */

#define door_piece obj.param

void broken_door_works(u8 x)
{
    /* 0 broken_door_set_up, 1 broken_door_waits, 2 broken_door_flies */
    run_nth(0xAF6F, obj.state[x], x);
}

void broken_door_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = rd(0xAFD7 + door_piece[x]);
    obj.timer[x] = 0x28;
    u8 speeds = door_piece[x] << 2;
    set_speed_x(x, rd16(0xAFDB + speeds));
    set_speed_y(x, rd16(0xAFDD + speeds));
}

void broken_door_waits(u8 x)
{
    if (game.stage_flag != 0) return;                         /* it isn't coming */
    if (--obj.timer[x] != 0) return;
    mark_gone(x);
    obj.state[x]++;
    if (door_piece[x] == 0) play_sound(0x4E);
}

void broken_door_flies(u8 x)
{
    animate(x, nth(0xAFEB, door_piece[x]));
    gravity(x);
    object_moves(x);
}

/* ---- the head ---- */

/* states */
enum { HEAD_COMES = 1, HEAD_DROPS, HEAD_STOPS };
enum { PAW_DROPS = 3, PAW_STOPS };
enum { BODY_WAITS = 2, BODY_STOPS = 4 };
#define bursts_for obj.v1                                    /* so many frames */

static int halved(u8 high, u8 low)
{
    return (s16)(high << 8 | low) >> 1;
}

void behemoth_head_works(u8 x)
{
    behemoth_meets_its_end(x);
    /* 0 behemoth_head_set_up, 1 behemoth_head_sways, 2 behemoth_part_drops, 3 does_nothing */
    run_nth(0xC029, obj.state[x], x);
}

/* In the second room it comes no farther than the rocks. */
static bool is_at_the_rocks(u8 x)
{
    enum { ROOM_OF_ROCKS = 2 };
    if (game.room != ROOM_OF_ROCKS) return false;
    u16 in_level = AT_X(x) + (layers.x_page[0] << 8 | layers.x[0]);
    return in_level >= 0xD0 && in_level < 0x100;
}

void behemoth_meets_its_end(u8 x)
{
    if (obj.state[x] > HEAD_COMES) return;
    if (!is_at_the_rocks(x)) {
        if (obj.traits[x] & SEES_THE_END) {                  /* the hero goes out by the door */
            picture_stands_still();
            obj.state[x] = HEAD_STOPS;
            obj.state[x + 1] = PAW_STOPS;
            obj.state[x + 2] = BODY_STOPS;
            return;
        }
        if (!(obj.traits[x] & DEAD)) return;
    }
    mark_gone(x);
    play_sound(0x8D);
    game.stage_flag = STAYS_AWAY;
    for (int part = 0; part < 3; part++) obj.side[x + part] = 0;
    obj.state[x] = HEAD_DROPS;
    set_speed_y(x, 0);
    obj.flags[x] &= ~NOT_REMOVED_OUTSIDE;
    bursts_for[x] = 0x50;
}

/* From the left of the screen, with the two others in the slots behind. */
void behemoth_head_set_up(u8 x)
{
    if (game.stage_flag != 0) {
        object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    set_x(x, nth(0xC0D7, game.room - 1));
    from_the_edge(x);
    object_clear(x + 1);
    object_make(PAW, x, x + 1);
    object_clear(x + 2);
    object_make(BODY, x, x + 2);
}

/* In front of the body, going round in an ellipse. */
void behemoth_head_sways(u8 x)
{
    animate(x, 0xC11A);
    copy_place_from(x, x + 2);
    obj.speed_x[x] = 0x34;
    object_moves_x(x);
    SET16(tmp[0], 0x0600);
    set_speed_by_angle(obj.timer[x], x);
    set_speed_x(x, halved(obj.speed_x[x], obj.speed_x_part[x]));
    object_moves(x);
    obj.timer[x] += 2;
}

/* ---- the head and the paw, dead: they drop out of the picture, and flames burst out of them ---- */

void behemoth_part_drops(u8 x)
{
    behemoth_part_bursts(x);
    gravity(x);
    object_moves_y(x);
}

void behemoth_part_bursts(u8 x)
{
    enum { BURSTS = 0x10 };
    u8 flames, n = 0;

    if (bursts_for[x] == 0) return;
    bursts_for[x]--;
    while (rd(0xC166 + n) != bursts_for[x]) {
        if (++n >= BURSTS) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(FLAMES, x, flames);
    play_sound(0x4E);
    obj.speed_x[flames] = rd(0xC176 + n);
    object_moves(flames);
}

/* ---- the paw: it is lifted and set down, and the ground shakes ---- */

void behemoth_paw_works(u8 x)
{
    behemoth_paw_dies_with_head(x);
    /* 0 behemoth_paw_set_up, 1 behemoth_paw_shakes_ground, 2 behemoth_paw_steps, 3 behemoth_part_drops, 4
     * does_nothing */
    run_nth(0xC19B, obj.state[x], x);
}

void behemoth_paw_dies_with_head(u8 x)
{
    if (obj.kind[x - 1] == HEAD || obj.state[x] == PAW_DROPS) return;
    obj.state[x] = PAW_DROPS;
    set_speed_y(x, 0);
    obj.class[x] &= WORKS_AT_ANY_SPEED;
    obj.flags[x] &= ~NOT_REMOVED_OUTSIDE;
    bursts_for[x] = 0x50;
}

void behemoth_paw_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.v1[x] = 0x20;
}

/* The more the nearer the hero is: a row of eight heights for each 64 pixels. */
void behemoth_paw_shakes_ground(u8 x)
{
    animate(x, 0xC21A);
    picture_shakes(0xC21F + (distance_x(x, NULL) >> 6 << 4), obj.v1[x]);
    if (--obj.v1[x] != 0) return;
    obj.state[x]++;
    obj.v1[x] = 0x20;
    obj.timer[x] = 0x80;
}

void behemoth_paw_steps(u8 x)
{
    animate(x, 0xC21A);
    copy_place_from(x, x + 1);
    obj.speed_y[x] = 0x23;
    object_moves_y(x);
    SET16(tmp[0], 0x1000);
    set_speed_by_angle(obj.timer[x], x);
    set_speed_y(x, halved(obj.speed_y[x], obj.speed_y_part[x]));
    object_moves(x);
    obj.timer[x] += 8;
    if (obj.timer[x] >= 8) return;
    play_sound(0x4A);
    obj.state[x]--;
}

/* ---- the body ---- */

void behemoth_body_works(u8 x)
{
    obj.timer[x]++;
    behemoth_body_is_hit(x);
    behemoth_body_dies_with_paw(x);
    /* 0 object_set_up, 1 behemoth_body_comes_on, 2 next_state_with_v1_30, 3 behemoth_body_bursts, 4 does_nothing */
    run_nth(0xC2C6, obj.state[x], x);
}

/* Hits only stop it for a moment. */
void behemoth_body_is_hit(u8 x)
{
    if (obj.hit_by[x] == 0) return;
    obj.wait[x] = rd(0xA27D + obj.hit_by[x]);
    obj.v11[x] = 0x18;
}

void behemoth_body_dies_with_paw(u8 x)
{
    if (obj.state[x] >= BODY_WAITS || obj.kind[x - 1] == PAW) return;
    obj.state[x] = BODY_WAITS;
    obj.class[x] &= WORKS_AT_ANY_SPEED;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.side[x] = 0;
    obj.v1[x] = 0x30;
}

/* On to the right, trembling, while the paw is on the ground; faster where it is still to the left of the screen. */
void behemoth_body_comes_on(u8 x)
{
    enum { WITHOUT_HEAD = 0x59, PAW_ON_GROUND = 1 };         /* a picture; the paw's state */
    u8 paw = x - 1, head = x - 2;
    animate(x, 0xC366);
    if (obj.kind[head] != HEAD || obj.state[head] > HEAD_COMES) obj.picture[x] = WITHOUT_HEAD;
    if (obj.state[paw] != PAW_ON_GROUND) {
        obj.y[x] = 0x8E;
        return;
    }
    obj.y[x] += rd(0xC360 + (obj.timer[x] >> 2 & 1));
    set_speed_x(x, nth(0xC362, obj.x_page[x] & 1));
    object_moves_x(x);
}

void behemoth_body_bursts(u8 x)
{
    enum { BURSTS = 8 };
    u8 flames, n = 0;

    if (animation_ended(x, 0xC3B4)) {
        picture_stands_still();
        object_clear(x);
        return;
    }
    picture_shakes(0xC3C1, obj.v1[x]);
    obj.v1[x]--;
    while (rd(0xC3F5 + n) != obj.v1[x]) {
        if (++n >= BURSTS) return;
    }
    game.other = n << 1;
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(BIG_FLAMES, x, flames);
    obj.speed_x[flames] = rd(0xC3FD + game.other);
    obj.speed_y[flames] = rd(0xC3FE + game.other);
    object_moves(flames);
}

/* Has it got to this candle or enemy? `within`: so many pixels in front of its body's middle. */
bool behemoth_is_near(u8 within, u8 x)
{
    return obj.kind[BODY_SLOT] == BODY && (u16)(AT_X(x) - AT_X(BODY_SLOT)) < within;
}
