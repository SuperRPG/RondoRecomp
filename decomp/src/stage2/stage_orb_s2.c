/* The orbs that the werewolf leaves (stage 2, werewolf.c) and the heap of skulls (stage 2', stage2x/skull_heap.c), and
 * their sparks: the same twice, each with tables of its own. What all bosses' orbs share is in objects/stage_orb.c. */
#include "../level/rooms.h"

enum { ORB_S2 = 0x2D, SPARK_S2, ORB_S2X = 0x31, SPARK_S2X };                         /* kinds */
enum { STARTS_OFF = 1 };                                     /* a spark's state */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

static void orb_flickers(u8 x, u16 pictures)
{
    animate(x, pictures);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

/* `first`: the number of the first of the six shades, one after another. */
static void orb_takes_shape(u8 x, u16 pictures, u8 first, u8 whole)
{
    enum { SHADES = 6 };
    if (!animation_ended(x, pictures)) return;
    colors_animate(first + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_shade[x] = 0;
    obj.picture[x] = whole;
    obj.state[x]++;
}

static bool orb_has_all_colors(u8 x, u8 first)
{
    enum { SHADES = 8 };
    if ((game.frame & 3) != 0) return false;
    colors_animate(first + orb_shade[x], 5);
    return ++orb_shade[x] >= SHADES;
}

static void may_be_taken_now(u8 x)
{
    obj.side[x] = 1;
    obj.state[x]++;
}

/* (They are put where slots 0 to 7 are, which means nothing: the spark puts itself at the orb.) */
static void sparks_come(u8 orb, u8 kind)
{
    enum { SPARKS = 8 };
    u8 spark;
    for (u8 n = 0; n < SPARKS && free_slot_from_20(&spark); n++) {
        object_make(kind, n, spark);
        spark_orb[spark] = orb;
    }
}

static void orb_drops(u8 x, u16 pictures)
{
    animate(x, pictures);
    if (!fall_and_probe(0, x, NULL)) return;
    play_sound(0x2C);
    obj.state[x]++;
}

static void orb_lies(u8 x, u16 pictures, u8 ringing)
{
    animate(x, pictures);
    if (obj.picture[x] == ringing) play_sound(0x51);
}

/* It is there only as long as its orb. */
static void works_with_orb(u8 x, u8 orb, u16 states)
{
    if (obj.kind[spark_orb[x]] != orb) {
        object_clear(x);
        return;
    }
    run_nth(states, obj.state[x], x);
}

static void flies_from_orb(u8 x, u16 pictures)
{
    object_moves(x);
    if (animation_ended(x, pictures)) obj.state[x] = STARTS_OFF;
}

/* ---- stage 2 ---- */

void orb_s2_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_s2_set_up, 1 orb_s2_flickers, 2 orb_s2_takes_shape, 3 orb_s2_appears, 4 orb_s2_drops, 5 orb_s2_lies,
       6 orb_dissolves */
    run_nth(0xBFE0, obj.state[x], x);
}

/* (orb_set_up_in_middle, but that its pictures are elsewhere here) */
void orb_s2_set_up(u8 x)
{
    enum { STAGE_CLEAR = 0x5C, DISC_FADES = 0x0C };
    object_set_up(x, NULL);
    obj.sheet[x] = 7;
    obj.timer[x] = 0xC0;
    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    obj.x[x] = 0x80;
    obj.y[x] = 0x30;
    tiles_put(0x84, 5);
    colors_animate(0x83, 5);
    card_15(DISC_FADES);
    game.flags |= CHIP_PLAYS;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

void orb_s2_flickers(u8 x)
{
    orb_flickers(x, 0xC068);
}

void orb_s2_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xC068, 0x84, 0x4C);
}

void orb_s2_appears(u8 x)
{
    if (!orb_has_all_colors(x, 0x8A)) return;
    orb_s2_sheds_sparks(x);
    may_be_taken_now(x);
}

void orb_s2_sheds_sparks(u8 x)
{
    sparks_come(x, SPARK_S2);
}

void orb_s2_drops(u8 x)
{
    orb_drops(x, 0xC117);
}

void orb_s2_lies(u8 x)
{
    orb_lies(x, 0xC117, 0x58);
}

void spark_s2_works(u8 x)
{
    /* 0 object_set_up, 1 spark_s2_starts_off, 2 next_state_after_v1, 3 spark_s2_flies */
    works_with_orb(x, ORB_S2, 0xC185);
}

static u8 chance(u8 of)
{
    random_next(NULL);
    return game.random & (of - 1);
}

/* (spark_starts_off, with speeds of its own) */
void spark_s2_starts_off(u8 x)
{
    enum { SPEEDS_X = 0xC1E7, SPEEDS_Y = 0xC1EF };
    copy_place(spark_orb[x], x);
    obj.speed_x[x] = chance(32) - 16;
    obj.speed_y[x] = chance(32) - 24;
    object_moves(x);
    obj.v1[x] = chance(4) + 1;
    set_speed_x(x, nth(SPEEDS_X, chance(4)));
    set_speed_y(x, nth(SPEEDS_Y, chance(4)));
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

void spark_s2_flies(u8 x)
{
    flies_from_orb(x, 0xC216);
}

/* ---- stage 2' ---- */

void orb_s2x_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_set_up, 1 orb_s2x_flickers, 2 orb_s2x_takes_shape, 3 orb_s2x_appears, 4 orb_s2x_drops, 5 orb_s2x_lies,
       6 orb_dissolves */
    run_nth(0xBD26, obj.state[x], x);
}

void orb_s2x_flickers(u8 x)
{
    orb_flickers(x, 0xBDAD);
}

void orb_s2x_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xBDAD, 0x83, 1);
}

/* The heap's rumbling is over now, too. */
void orb_s2x_appears(u8 x)
{
    if (!orb_has_all_colors(x, 0x89)) return;
    orb_s2x_sheds_sparks(x);
    game.raster = 0;
    game.raster_line = 0;
    may_be_taken_now(x);
}

void orb_s2x_sheds_sparks(u8 x)
{
    sparks_come(x, SPARK_S2X);
}

void orb_s2x_drops(u8 x)
{
    orb_drops(x, 0xBE60);
}

void orb_s2x_lies(u8 x)
{
    orb_lies(x, 0xBE60, 0x0D);
}

void spark_s2x_works(u8 x)
{
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s2x_flies */
    works_with_orb(x, ORB_S2X, 0xBECE);
}

void spark_s2x_flies(u8 x)
{
    flies_from_orb(x, 0xBF5D);
}
