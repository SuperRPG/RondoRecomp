/* The orb that Shaft's ghost leaves (shaft_ghost.c), and its sparks. What all bosses' orbs share is in
 * objects/stage_orb.c; this one has tables of its own, and more colors, as the one of Stage 6 has (stage6/orb_s6.c).
 * */
#include "../hero/hero.h"
#include "../level/rooms.h"

enum { ORB_S7 = 0x29 };                                      /* a kind */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

/* ---- the orb ---- */

void orb_s7_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_s7_set_up, 1 orb_s7_glimmers, 2 orb_s7_fades_in, 3 orb_s7_appears, 4 orb_s7_falls, 5 orb_s7_lies,
     * 6 orb_dissolves */
    run_nth(0xAF11, obj.state[x], x);
}

/* High up in the middle of the screen, wherever the ghost was. */
void orb_s7_set_up(u8 x)
{
    enum { STAGE_CLEAR = 0x5C, DISC_FADES = 0x0C };

    object_set_up(x, NULL);
    obj.timer[x] = 0xC0;
    set_x(x, 0x0080);
    set_y(x, 0x0018);
    tiles_put(0x81, 5);
    colors_animate(0x87, 5);
    card_15(DISC_FADES);
    game.flags |= CHIP_PLAYS;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

void orb_s7_glimmers(u8 x)
{
    animate(x, 0xAF94);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

/* Six shades, one after another. */
void orb_s7_fades_in(u8 x)
{
    enum { SHADES = 6, WHOLE_ORB = 1 };

    if (!animation_ended(x, 0xAF94)) return;
    colors_animate(0x88 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_shade[x] = 0;
    obj.picture[x] = WHOLE_ORB;
    obj.state[x]++;
}

/* Eight more, in every fourth frame; from then on it can be taken. */
void orb_s7_appears(u8 x)
{
    enum { SHADES = 8 };

    if ((game.frame & 3) != 0) return;
    colors_animate(0x8E + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_sheds_sparks_2a(x);
    obj.side[x] = 1;
    obj.state[x]++;
}

void orb_s7_falls(u8 x)
{
    animate(x, 0xB043);
    if (!fall_and_probe(0, x, NULL)) return;
    play_sound(0x2C);
    obj.state[x]++;
}

void orb_s7_lies(u8 x)
{
    enum { RINGS = 0x0D };                                   /* a picture */

    animate(x, 0xB043);
    if (obj.picture[x] == RINGS) play_sound(0x51);
}

/* ---- a spark: it is there only as long as its orb, and starts off again and again ---- */

void orb_s7_spark_works(u8 x)
{
    if (obj.kind[spark_orb[x]] != ORB_S7) {
        object_clear(x);
        return;
    }
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 orb_s7_spark_flies */
    run_nth(0xB0B1, obj.state[x], x);
}

void orb_s7_spark_flies(u8 x)
{
    enum { STARTS_OFF = 1 };                                 /* a state */

    object_moves(x);
    if (animation_ended(x, 0xB140)) obj.state[x] = STARTS_OFF;
}
