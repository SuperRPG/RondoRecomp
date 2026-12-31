/* The orbs that the bosses of stage 3 (stage3/minotaur.c), 3' (stage3x/giant_eye.c) and 4 (stage4/dullahan.c) leave,
 * and their sparks: the same three times, each with tables of its own. What the orbs of all bosses share is in
 * stage_orb.c. */
#include "../level/rooms.h"

enum { ORB = 0x21, ORB_S3X = 0x2E, SPARK_S3X };              /* kinds: stages 3 and 4 have the same */
enum { STARTS_OFF = 1 };                                     /* a spark's state */
enum { ON_THE_FLOOR = 0x0D };                                /* the picture with which the orb rings */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

static void orb_flickers(u8 x, u16 pictures)
{
    animate(x, pictures);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

static void orb_takes_shape(u8 x, u16 pictures)
{
    enum { SHADES = 6 };
    if (!animation_ended(x, pictures)) return;
    colors_animate(0x83 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_shade[x] = 0;
    obj.picture[x] = 1;
    obj.state[x]++;
}

static void orb_drops(u8 x, u16 pictures)
{
    animate(x, pictures);
    if (!fall_and_probe(0, x, NULL)) return;
    play_sound(0x2C);
    obj.state[x]++;
}

static void orb_lies(u8 x, u16 pictures)
{
    animate(x, pictures);
    if (obj.picture[x] == ON_THE_FLOOR) play_sound(0x51);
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

/* ---- stage 3 ---- */

void orb_s3_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_s3_set_up, 1 orb_s3_flickers, 2 orb_s3_takes_shape, 3 orb_appears, 4 orb_s3_drops, 5 orb_s3_lies,
       6 orb_dissolves */
    run_nth(0xB130, obj.state[x], x);
}

/* (orb_set_up, but that its pictures have another number here) */
void orb_s3_set_up(u8 x)
{
    enum { STAGE_CLEAR = 0x5C, DISC_FADES = 0x0C };
    object_set_up(x, NULL);
    obj.timer[x] = 0xC0;
    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    obj.x[x] = 0xC0 - layers.x[0];
    obj.y[x] = 0x30;
    tiles_put(0x82, 5);
    colors_animate(0x82, 5);
    card_15(DISC_FADES);
    game.flags |= CHIP_PLAYS;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

void orb_s3_flickers(u8 x)
{
    orb_flickers(x, 0xB1B7);
}

void orb_s3_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xB1B7);
}

void orb_s3_drops(u8 x)
{
    orb_drops(x, 0xB266);
}

void orb_s3_lies(u8 x)
{
    orb_lies(x, 0xB266);
}

void spark_s3_works(u8 x)
{
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s3_flies */
    works_with_orb(x, ORB, 0xB2D4);
}

void spark_s3_flies(u8 x)
{
    flies_from_orb(x, 0xB363);
}

/* ---- stage 3', in the middle of the room ---- */

void orb_s3x_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_set_up_in_middle, 1 orb_s3x_flickers, 2 orb_s3x_takes_shape, 3 orb_s3x_appears, 4 orb_s3x_drops,
       5 orb_s3x_lies, 6 orb_dissolves */
    run_nth(0xAEF1, obj.state[x], x);
}

void orb_s3x_flickers(u8 x)
{
    orb_flickers(x, 0xAF78);
}

void orb_s3x_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xAF78);
}

/* (orb_appears, but that the sparks are of another kind here) */
void orb_s3x_appears(u8 x)
{
    enum { SHADES = 8 };
    if ((game.frame & 3) != 0) return;
    colors_animate(0x89 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_s3x_sheds_sparks(x);
    obj.side[x] = 1;                                         /* it can be taken from now on */
    obj.state[x]++;
}

void orb_s3x_sheds_sparks(u8 x)
{
    enum { SPARKS = 8 };
    u8 spark;
    for (u8 n = 0; n < SPARKS && free_slot_from_20(&spark); n++) {
        object_make(SPARK_S3X, n, spark);                    /* (where slot n is: spark_starts_off puts it right) */
        spark_orb[spark] = x;
    }
}

void orb_s3x_drops(u8 x)
{
    orb_drops(x, 0xB027);
}

void orb_s3x_lies(u8 x)
{
    orb_lies(x, 0xB027);
}

void spark_s3x_works(u8 x)
{
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s3x_flies */
    works_with_orb(x, ORB_S3X, 0xB095);
}

void spark_s3x_flies(u8 x)
{
    flies_from_orb(x, 0xB124);
}

/* ---- stage 4 ---- */

void orb_s4_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_set_up, 1 orb_s4_flickers, 2 orb_s4_takes_shape, 3 orb_appears, 4 orb_s4_drops, 5 orb_s4_lies,
       6 orb_dissolves */
    run_nth(0xACB5, obj.state[x], x);
}

void orb_s4_flickers(u8 x)
{
    orb_flickers(x, 0xAD3C);
}

void orb_s4_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xAD3C);
}

void orb_s4_drops(u8 x)
{
    orb_drops(x, 0xADEB);
}

void orb_s4_lies(u8 x)
{
    orb_lies(x, 0xADEB);
}

void spark_s4_works(u8 x)
{
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s4_flies */
    works_with_orb(x, ORB, 0xAE59);
}

void spark_s4_flies(u8 x)
{
    flies_from_orb(x, 0xAEE8);
}
