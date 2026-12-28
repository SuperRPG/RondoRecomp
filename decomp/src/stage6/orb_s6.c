/* The orb that Shaft leaves (shaft.c), and its sparks. What all bosses' orbs share is in objects/stage_orb.c; this one has
 * tables of its own, and more colors. */
#include "stage6.h"
#include "../level/rooms.h"

enum { ORB_S6 = 0x43, SPARK_S6 };                            /* kinds */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

/* ---- the orb ---- */

void orb_s6_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_s6_set_up, 1 orb_s6_glimmers, 2 orb_s6_fades_in, 3 orb_s6_appears, 4 orb_s6_falls, 5 orb_s6_lies,
       6 orb_dissolves */
    run_nth(0xAEFB, obj.state[x], x);
}

/* (orb_set_up, but that its pictures and colors have other numbers here) */
void orb_s6_set_up(u8 x)
{
    enum { STAGE_CLEAR = 0x5C, DISC_FADES = 0x0C };
    object_set_up(x, NULL);
    obj.timer[x] = 0xC0;
    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    obj.x[x] = 0xC0 - layers.x[0];
    obj.y[x] = 0x30;
    tiles_put(0x85, 5);
    colors_animate(0x91, 5);
    card_15(DISC_FADES);
    game.flags |= CHIP_PLAYS;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

void orb_s6_glimmers(u8 x)
{
    animate(x, 0xAF82);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

/* Six shades, one after another. */
void orb_s6_fades_in(u8 x)
{
    enum { SHADES = 6, WHOLE_ORB = 2 };
    if (!animation_ended(x, 0xAF82)) return;
    colors_animate(0x92 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_shade[x] = 0;
    obj.picture[x] = WHOLE_ORB;
    obj.state[x]++;
}

/* Eight more, in every fourth frame; from then on it can be taken. */
void orb_s6_appears(u8 x)
{
    enum { SHADES = 8 };
    if ((game.frame & 3) != 0) return;
    colors_animate(0x98 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_s6_sheds_sparks(x);
    floor_hides_nothing();
    obj.side[x] = 1;
    obj.state[x]++;
}

/* (They are put where slots 0 to 7 are, which means nothing: spark_starts_off puts them at the orb.) */
void orb_s6_sheds_sparks(u8 x)
{
    enum { SPARKS = 8 };
    u8 spark;
    for (u8 n = 0; n < SPARKS && free_slot_from_20(&spark); n++) {
        object_make(SPARK_S6, n, spark);
        spark_orb[spark] = x;
    }
}

void orb_s6_falls(u8 x)
{
    animate(x, 0xB035);
    if (!fall_and_probe(0, x, NULL)) return;
    play_sound(0x2C);
    obj.state[x]++;
}

void orb_s6_lies(u8 x)
{
    enum { RINGS = 0x0E };                                   /* a picture */
    animate(x, 0xB035);
    if (obj.picture[x] == RINGS) play_sound(0x51);
}

/* ---- a spark: it is there only as long as its orb, and starts off again and again ---- */

void orb_s6_spark_works(u8 x)
{
    if (obj.kind[spark_orb[x]] != ORB_S6) {
        object_clear(x);
        return;
    }
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 orb_s6_spark_flies */
    run_nth(0xB0A3, obj.state[x], x);
}

void orb_s6_spark_flies(u8 x)
{
    enum { STARTS_OFF = 1 };                                 /* a state */
    object_moves(x);
    if (animation_ended(x, 0xB132)) obj.state[x] = STARTS_OFF;
}
