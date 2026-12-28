/* The giant skull over the graveyard of stage 3' (most likely the one the series calls Man-Eater). When the hero
 * comes to its place it can be seen rising far away, very small; it comes nearer and nearer, until it fills half the
 * screen, and chases them. Nothing hurts it but the loss of its eyes: two in the sockets and one on its forehead, which
 * always look at the hero. A hit anywhere else only throws it back a little. Three little skulls circle around it.
 * When the last eye is out it sinks to the ground in explosions.
 *
 * The skull is in slot $4C, the eyes in the three before it, the little skulls in the three after it. */
#include "objects.h"

enum { SKULL_EYE = 0x2D, SMALL_FLAMES = 0x9C, EXPLOSION = 0x9E };            /* kinds */
enum { FIRST_EYE = 0x49, GIANT_SKULL = 0x4C, PARTS = 3 };                    /* slots; eyes, and little skulls */
enum { SKULL_CHASES = 4, SKULL_THROWN_BACK, SKULL_DIES };                    /* the skull's states */
enum { EYE_FALLS = 2 };                                                      /* an eye's */
enum { DEAD = 0x80 };                                                        /* obj.traits */
enum { SOUND_BURST = 0x18 };

#define skull_angle obj.v1                                   /* where it flies to, and how fast */
#define skull_speed obj.v2
#define skull_speed_part obj.v3
#define skull_waits obj.v4

/* ---- the skull ---- */

static bool skull_fights(u8 x)
{
    return obj.state[x] >= SKULL_CHASES && obj.state[x] < SKULL_DIES;
}

/* The eyes go where the skull goes. */
void giant_skull_works(u8 x)
{
    giant_skull_dies_when_blind(x);
    giant_skull_flinches(x);
    giant_skull_acts(x);
    if (!skull_fights(x)) return;
    for (u8 n = 0; n < PARTS; n++) {
        u8 eye = x - PARTS + n;
        if (obj.kind[eye] != SKULL_EYE || obj.state[eye] >= EYE_FALLS) continue;
        copy_place(x, eye);
        game.self = x;
        obj.speed_x[eye] = rd(0xB7FE + 2 * n);
        obj.speed_y[eye] = rd(0xB7FF + 2 * n);
        object_moves(eye);
    }
}

void giant_skull_acts(u8 x)
{
    /* 0 object_set_up_only, 1 giant_skull_waits, 2 giant_skull_rises, 3 giant_skull_comes_nearer, 4 giant_skull_chases,
       5 giant_skull_thrown_back, 6 giant_skull_dies */
    run_nth(0xB511, obj.state[x], x);
}

/* The little skulls fall with it. */
void giant_skull_dies_when_blind(u8 x)
{
    if (!skull_fights(x)) return;
    for (u8 eye = FIRST_EYE; eye < FIRST_EYE + PARTS; eye++) {
        if (obj.kind[eye] == SKULL_EYE && obj.state[eye] != EYE_FALLS) return;
    }
    obj.side[x] = 0;
    for (u8 n = 1; n <= PARTS; n++) obj.state[x + n]++;
    obj.state[x] = SKULL_DIES;
    obj.step[x] = 0;
}

void giant_skull_flinches(u8 x)
{
    if (obj.hit_by[x] < 2 || obj.state[x] != SKULL_CHASES) return;
    obj.state[x] = SKULL_THROWN_BACK;
    obj.step[x] = 0;
}

/* ---- it comes ---- */

/* The picture stays where it is from then on, until the skull is beaten. */
void giant_skull_waits(u8 x)
{
    enum { ITS_PAGE = 3 };

    if (layers.x_page[0] != ITS_PAGE) return;
    layers.first_page[0] = ITS_PAGE;
    layers.last_page = ITS_PAGE;
    set_speed_y(x, -0x0060);
    obj.state[x]++;
}

void giant_skull_rises(u8 x)
{
    object_moves_y(x);
    if (!animation_ended(x, 0xB5BE)) return;
    set_speed_y(x, -0x0100);
    obj.sheet[x] = 4;
    obj.picture[x] = 0;
    obj.y[x] = 0x4C;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

/* Bigger with each picture; at the end it is above the screen, and its parts are made. */
void giant_skull_comes_nearer(u8 x)
{
    enum { SLOWED_WITH_GAME = 0x50 };                        /* obj.class */

    object_moves_y(x);
    if (!animation_ended(x, 0xB5F8)) return;
    play_sound(0x57);
    giant_skull_makes_parts(x);
    obj.side[x] = 2;
    obj.class[x] |= SLOWED_WITH_GAME;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

void giant_skull_makes_parts(u8 x)
{
    enum { LIST = 0xB62D, LIST_ENDS = 0xFF };                /* entries of four: slot, kind, parameter, and a 0 */

    for (u16 part = LIST; rd(part) != LIST_ENDS; part += 4) {
        u8 slot = rd(part);
        object_clear(slot);
        object_make(rd(part + 1), x, slot);
        obj.param[slot] = rd(part + 2);
    }
}

/* ---- it fights ---- */

static void skull_flies(u8 x)
{
    tmp[0] = skull_speed_part[x];
    tmp[1] = skull_speed[x];
    set_speed_by_angle(skull_angle[x], x);
    object_moves(x);
}

/* To a place a little above the hero, turning slowly, faster and faster up to half a pixel in a frame. */
void giant_skull_chases(u8 x)
{
    animate(x, 0xB6A6);
    SET16(tmp[8], 0);
    SET16(tmp[0xA], -0x20);
    u8 angle = angle_to_hero_offset(x);
    tmp[0] = 1;
    tmp[1] = skull_angle[x];
    tmp[2] = angle;
    skull_angle[x] = turn_angle_towards();
    if (skull_speed_part[x] < 0x80) skull_speed_part[x] += 2;
    skull_flies(x);
}

void giant_skull_thrown_back(u8 x)
{
    if (obj.step[x] == 0) {
        skull_angle[x] = angle_to_hero(x) + 0x80;
        skull_speed[x] = 0;
        skull_speed_part[x] = 0x80;
        skull_waits[x] = 0x14;
        obj.step[x]++;
        return;
    }
    skull_flies(x);
    if (--skull_waits[x] != 0) return;
    obj.state[x] = SKULL_CHASES;
    skull_speed[x] = 0;
    skull_speed_part[x] = 0;
}

/* ---- it dies ---- */

void giant_skull_dies(u8 x)
{
    /* 0 giant_skull_stops, 1 giant_skull_hangs, 2 giant_skull_sinks */
    run_nth(0xB70E, obj.step[x], x);
}

void giant_skull_stops(u8 x)
{
    enum { ALL_SOUNDS_OFF = 0xFF };
    enum { WORKS_AT_ANY_SPEED = 0x87 };                      /* what stays of obj.class: never slowed */

    play_sound(ALL_SOUNDS_OFF);
    play_sound(0xB2);
    mark_gone(x);
    obj.class[x] &= WORKS_AT_ANY_SPEED;
    skull_waits[x] = 0x40;
    obj.step[x]++;
}

void giant_skull_hangs(u8 x)
{
    if (--skull_waits[x] != 0) return;
    set_speed_y(x, 0x0100);
    obj.step[x]++;
}

/* Down below the picture; then the hero can go on. */
void giant_skull_sinks(u8 x)
{
    enum { VIEW_CENTERS = 0x80 };                            /* game.flags */

    object_moves_y(x);
    skull_waits[x]--;
    giant_skull_explodes(x);
    if (obj.y_page[x] != 1 || obj.y[x] >= 0xC0) return;
    game.flags |= VIEW_CENTERS;
    layers.first_page[0] = 1;
    layers.last_page = 5;
    object_clear(x);
}

/* Eight times in 64 frames, each at another place. */
void giant_skull_explodes(u8 x)
{
    enum { TIMES = 0xB7A6, PLACES = 0xB7AE, MOMENTS = 8 };
    u8 explosion;

    u8 n = 0;
    while (n < MOMENTS && rd(TIMES + n) != (skull_waits[x] & 0x3F)) n++;
    if (n == MOMENTS) return;
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&explosion, NULL)) return;
    object_make(EXPLOSION, x, explosion);
    play_sound(SOUND_BURST);
    obj.speed_x[explosion] = rd(PLACES + 2 * n);
    obj.speed_y[explosion] = rd(PLACES + 1 + 2 * n);
    object_moves(explosion);
}

/* ---- its eyes ---- */

void skull_eye_works(u8 x)
{
    /* 0 object_set_up, 1 skull_eye_looks, 2 skull_eye_falls */
    run_nth(0xB7D0, obj.state[x], x);
}

void skull_eye_looks(u8 x)
{
    obj.picture[x] = 0x0E + (angle_to_hero(x) >> 4);
    if (!(obj.traits[x] & DEAD)) return;
    play_sound(0xB1);
    set_speed_y(x, 0);
    obj.timer[x] = 0x40;
    obj.state[x]++;
}

/* It falls out of its socket, and catches fire at eight moments. */
void skull_eye_falls(u8 x)
{
    enum { TIMES = 0xB831, MOMENTS = 8 };
    u8 flames;

    gravity(x);
    object_moves_y(x);
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    u8 n = 0;
    while (n < MOMENTS && rd(TIMES + n) != obj.timer[x]) n++;
    if (n == MOMENTS || !free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    play_sound(SOUND_BURST);
}

/* ---- the little skulls ---- */

#define circle_angle obj.timer
#define circle_grows obj.v1                                  /* an angle: how far out it is goes with its sine */

void little_skull_works(u8 x)
{
    /* 0 little_skull_set_up, 1 little_skull_circles, 2 little_skull_falls */
    run_nth(0xB84B, obj.state[x], x);
}

void little_skull_set_up(u8 x)
{
    object_set_up(x, NULL);
    circle_angle[x] = rd(0xB85E + obj.param[x]);
}

/* Nearer and farther by turns. It hurts only when it is far out. */
void little_skull_circles(u8 x)
{
    enum { MIDDLE = 0x24, HURTS_FROM = 0x30 };               /* pixels */

    animate(x, 0xB8AA);
    copy_place(GIANT_SKULL, x);
    SET16(tmp[0], 0x2000);
    sine_times(circle_grows[x]);
    circle_grows[x]++;
    u8 away = arg[5] + MIDDLE;
    tmp[0] = arg[4];
    tmp[1] = away;
    obj.side[x] = away >= HURTS_FROM ? 2 : 0;
    set_speed_by_angle(circle_angle[x], x);
    object_moves(x);
    circle_angle[x] += 2;
}

void little_skull_falls(u8 x)
{
    enum { STAYS_WHEN_FAR_AWAY = 2 };                        /* obj.flags */

    if (obj.step[x] != 0) {
        gravity(x);
        object_moves_y(x);
        return;
    }
    set_speed_y(x, 0);
    obj.side[x] = 0;
    obj.flags[x] &= ~STAYS_WHEN_FAR_AWAY;
    obj.step[x]++;
}
