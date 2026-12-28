/* What follows the hero through the air in stage 5: over the water of the harbor the phantom skulls, large ones that
 * come up out of it; on the ship's deck the flea riders, fleamen on eagles, from above. An invisible object sends one
 * after another for as long as the hero is there, a few at a time.
 *
 * Both chase the hero in the same way: they choose one of eight places around them, keep to it for a second or so, and
 * turn toward it a little each frame, faster and faster while they fly straight at it and slower while they have to
 * turn. */
#include "objects.h"

enum { PHANTOM_SKULL = 0x28, FLEA_RIDER = 0x45, SMALL_FLAME = 0x9D };                  /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLICKERS = 0x10 };                                    /* obj.palette */

/* Who sends them waits this many frames: the high byte, and the low one. */
#define next_in_high obj.timer
#define next_in obj.v1

/* A step at its angle, then it turns a little toward the place, which is given from the hero, across and down. True
 * when it flies about straight there. */
static bool flies_to_hero(u8 x, u8 *angle, u8 speed, u8 speed_part, u16 place)
{
    tmp[0] = speed_part;
    tmp[1] = speed;
    set_speed_by_angle(*angle, x);
    object_moves(x);
    SET16(tmp[8], AT_X(HERO) + rd16(place));
    SET16(tmp[0xA], AT_Y(HERO) + rd16(place + 2));
    tmp[2] = angle_to_point(x);
    tmp[0] = 2;
    tmp[1] = *angle;
    *angle = turn_angle_towards() & 0xFE;
    return (u8)(*angle - tmp[2] + 4) < 8;
}

/* Every so often another of the eight places. */
static void chooses_place(u8 *wait, u8 *place)
{
    if (*wait == 0) {
        random_next(NULL);
        *wait = (game.random & 0x3F) + 0x30;
        random_next(NULL);
        *place = game.random & 7;
    }
    --*wait;
}

/* ---- the phantom skulls ---- */

/* As long as the hero hasn't come aboard. */
void phantom_skulls_come(u8 x)
{
    enum { FIRST = 0x18, END = 0x1C };                       /* slots */
    enum { SHIP = 4 };                                       /* the page of the room where it lies */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if ((u8)((AT_X(HERO) + (layers.x_page[0] << 8 | layers.x[0])) >> 8) < SHIP) return;
    if ((next_in_high[x] | next_in[x]) != 0) {
        add_pair(&next_in_high[x], &next_in[x], -1);
        return;
    }
    for (u8 skull = FIRST; skull < END; skull++) {
        if (obj.kind[skull] != 0) continue;
        object_clear(skull);
        object_make(PHANTOM_SKULL, x, skull);
        set_pair(&next_in_high[x], &next_in[x], 0x0120);
        return;
    }
}

#define skull_angle obj.timer
#define skull_speed obj.v1
#define skull_speed_part obj.v2
#define skull_place obj.v3
#define skull_chooses_in obj.v4
#define skull_is_out obj.v5                                  /* of the water */

void phantom_skull_works(u8 x)
{
    enum { PLACES = 0xB406 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.palette[x] |= FLICKERS;
        set_x(x, 0x0020);
        set_y(x, 0x0110);
        return;
    }
    animate(x, 0xB3E3);
    phantom_skull_leaves_water(x);
    obj.left[x] = way_to_hero(x) & 1;
    chooses_place(&skull_chooses_in[x], &skull_place[x]);
    if (flies_to_hero(x, &skull_angle[x], skull_speed[x], skull_speed_part[x], PLACES + (u8)(skull_place[x] << 2))) {
        if (skull_speed[x] != 0 && skull_speed_part[x] >= 0x10) {
            set_pair(&skull_speed[x], &skull_speed_part[x], 0x0110);
        } else {
            add_pair(&skull_speed[x], &skull_speed_part[x], 8);
        }
    } else if (skull_speed[x] != 0 || skull_speed_part[x] >= 0x50) {
        add_pair(&skull_speed[x], &skull_speed_part[x], -0x10);
    }
}

/* Under water it flickers. */
void phantom_skull_leaves_water(u8 x)
{
    if ((skull_is_out[x] | obj.y_page[x]) != 0 || obj.y[x] >= 0xD0) return;
    skull_is_out[x]++;
    obj.palette[x] = 0;
}

/* ---- the flea riders ---- */

/* Once the hero has gone a little way along the deck. There are three at most; while there are, it keeps trying. */
void flea_riders_come(u8 x)
{
    enum { FIRST = 0x20, END = 0x23 };                       /* slots */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (layers.x_page[0] == 0 && layers.x[0] < 0xC0) return;
    if ((next_in_high[x] | next_in[x]) != 0) {
        add_pair(&next_in_high[x], &next_in[x], -1);
        return;
    }
    for (u8 rider = FIRST; rider < END; rider++) {
        if (obj.kind[rider] != 0) continue;
        object_make(FLEA_RIDER, x, rider);
        random_next(NULL);
        next_in[x] = game.random & 0x3F;
        next_in_high[x] = 1;
        return;
    }
    random_next(NULL);
    next_in[x] = (game.random & 0x3F) + 0x40;
}

enum { RIDER_FALLS = 2 };                                    /* its last state */
#define rider_frames obj.v1                                  /* counts them */
#define rider_angle obj.v2
#define rider_speed obj.v3
#define rider_speed_part obj.v4
#define rider_place obj.v5
#define rider_chooses_in obj.v6

void flea_rider_works(u8 x)
{
    rider_frames[x]++;
    flea_rider_dies_when_beaten(x);
    /* 0 flea_rider_set_up, 1 flea_rider_chases_hero, 2 flea_rider_falls. What is passed on beside x is for
     * flea_rider_misread. */
    u8 state = obj.state[x];
    u16 routine = go(nth(0xCE89, state));
    call_at_axyc(routine, routine >> 8, x, state << 1, state >> 7);
}

void flea_rider_dies_when_beaten(u8 x)
{
    enum { RIDERLESS = 0x21 };                               /* a picture */

    if (obj.state[x] >= RIDER_FALLS || !(obj.traits[x] & DEAD)) return;
    obj.picture[x] = RIDERLESS;
    set_speed_y(x, 0);
    obj.state[x] = RIDER_FALLS;
    obj.step[x] = 0;
    obj.side[x] = 0;
}

/* From above, somewhere on the right. */
void flea_rider_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.x_page[x] = 0;
    random_next(NULL);
    obj.x[x] = (game.random & 0x7F) + 0xC0;
    set_y(x, -0x0010);
}

void flea_rider_chases_hero(u8 x)
{
    enum { PLACES = 0xCFA8, SLOWEST = 0xE0 };

    obj.left[x] = way_to_hero(x) & 1;
    animate(x, 0xCFC8);
    chooses_place(&rider_chooses_in[x], &rider_place[x]);
    if (flies_to_hero(x, &rider_angle[x], rider_speed[x], rider_speed_part[x], PLACES + (u8)(rider_place[x] << 2))) {
        if (rider_speed[x] != 0 && rider_speed_part[x] >= 0xC0) {
            set_pair(&rider_speed[x], &rider_speed_part[x], 0x01C0);
        } else {
            add_pair(&rider_speed[x], &rider_speed_part[x], 0x18);
        }
    } else if (rider_speed[x] == 0 && rider_speed_part[x] < SLOWEST) {
        rider_speed_part[x] = SLOWEST;
    } else {
        add_pair(&rider_speed[x], &rider_speed_part[x], -0x10);
    }
}

/* Out of the picture, with a trail of flames. */
void flea_rider_falls(u8 x)
{
    u8 flame;

    gravity_to_limit(x);
    object_moves_y(x);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    if ((rider_frames[x] & 7) == 0 && free_slot_from_30(&flame, NULL)) object_make(SMALL_FLAME, x, flame);
}

/* ---- what the riders' table would lead to ----
 *
 * Not a routine of the game: bytes in the middle of one, where a state past the end of the riders' table would go, with
 * the place in the table in Y. No rider gets into such a state. */
void flea_rider_misread(u8 x, u8 y, bool c)
{
    if (!c) {
        call_at_axyc(0xB004, LEFTOVER(a), x, y, c);
        return;
    }
    call_at_x(go(rd16(0xAF96 + y)), x);
}

/* These three belong to it, and nothing in stage 5 uses them: what the hero has to do at a secret place, and for how
 * long, until something comes up there. They crouch, or hold UP (Richter raises his fist), or just stand. */
#define hero_does_it_for obj.v3

static void counts(u8 x, bool does_it, u8 frames)
{
    if (!does_it) {
        hero_does_it_for[x] = 0;
        return;
    }
    if (++hero_does_it_for[x] < frames) answers_no();
}

void secret_s5_wants_crouching(u8 x)
{
    counts(x, obj.state[HERO] == 2, 0x60);
}

void secret_s5_wants_raised_fist(u8 x)
{
    counts(x, obj.picture[HERO] == 0x47, 0x60);
}

void secret_s5_wants_standing(u8 x)
{
    counts(x, obj.state[HERO] == 0, 0xC0);
}
