/* The orb that Dracula leaves, and its sparks: taking it ends the game. Like the other bosses' (objects/stage_orb.c),
 * with colors of its own, and higher up. */
#include "objects.h"

enum { ORB = 0x30, SPARK };                                  /* kinds */
enum { STARTS_OFF = 1 };                                     /* a spark's state */
enum { STAGE_CLEAR = 0x5C };                                 /* the tune */
enum { ORB_IS_THERE = 8 };                                   /* game.flags: the tune is the sound chip's */
enum { ON_THE_FLOOR = 0x0D };                                /* the picture with which the orb rings */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

void orb_final_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_final_set_up, 1 orb_final_flickers, 2 orb_final_takes_shape, 3 orb_final_appears, 4 orb_final_drops,
       5 orb_final_lies, 6 orb_dissolves */
    run_nth(0xAF19, obj.state[x], x);
}

void orb_final_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.timer[x] = 0xC0;
    set_x(x, 0x0080);
    set_y(x, 0x0018);
    tiles_put(0x90, 5);
    colors_animate(0x89, 8);
    card_15(0x0C);                                           /* the disc's music fades */
    game.flags |= ORB_IS_THERE;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

enum { FLICKERS = 0xAF9C, SHINES = 0xB04B };                 /* animations */

void orb_final_flickers(u8 x)
{
    animate(x, FLICKERS);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

void orb_final_takes_shape(u8 x)
{
    enum { SHADES = 6 };
    if (!animation_ended(x, FLICKERS)) return;
    colors_animate(0x8A + orb_shade[x], 8);
    if (++orb_shade[x] < SHADES) return;
    orb_shade[x] = 0;
    obj.picture[x] = 1;
    obj.state[x]++;
}

/* Brighter with every fourth frame; from then on it can be taken. */
void orb_final_appears(u8 x)
{
    enum { SHADES = 8 };
    if ((game.frame & 3) != 0) return;
    colors_animate(0x90 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_final_sheds_sparks(x);
    obj.side[x] = 1;
    obj.state[x]++;
}

/* (Put where slots 0 to 7 are, which means nothing: spark_starts_off puts them at the orb.) */
void orb_final_sheds_sparks(u8 x)
{
    enum { SPARKS = 8 };
    u8 spark;
    for (u8 n = 0; n < SPARKS && free_slot_from_20(&spark); n++) {
        object_make(SPARK, n, spark);
        spark_orb[spark] = x;
    }
}

/* takes tmp[2], tmp[3] */
void orb_final_drops(u8 x)
{
    animate(x, SHINES);
    if (!fall_and_probe(0, x, NULL)) return;
    play_sound(0x2C);
    obj.state[x]++;
}

void orb_final_lies(u8 x)
{
    animate(x, SHINES);
    if (obj.picture[x] == ON_THE_FLOOR) play_sound(0x51);
}

/* ---- its sparks ---- */

void spark_final_works(u8 x)
{
    if (obj.kind[spark_orb[x]] != ORB) {
        object_clear(x);
        return;
    }
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_final_flies */
    run_nth(0xB0B9, obj.state[x], x);
}

void spark_final_flies(u8 x)
{
    object_moves(x);
    if (animation_ended(x, 0xB148)) obj.state[x] = STARTS_OFF;
}
