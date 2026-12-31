/* The orb that the wyvern leaves at the castle's gate (wyvern_s1.c), and its sparks. What all bosses' orbs share is
 * in objects/stage_orb.c. */
#include "objects.h"

enum { ORB = 0x22 };                                         /* a kind */
enum { STARTS_OFF = 1 };                                     /* a spark's state */
enum { ON_THE_FLOOR = 0x0D };                                /* the picture with which the orb rings */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

void orb_s1_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_set_up_in_middle, 1 orb_s1_flickers, 2 orb_s1_takes_shape, 3 orb_appears_in_middle, 4 orb_s1_drops,
       5 orb_s1_lies, 6 orb_dissolves */
    run_nth(0xAEA5, obj.state[x], x);
}

enum { FLICKERS = 0xAF2C, SHINES = 0xAFDB };                 /* animations */

void orb_s1_flickers(u8 x)
{
    animate(x, FLICKERS);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

void orb_s1_takes_shape(u8 x)
{
    enum { SHADES = 6 };
    if (!animation_ended(x, FLICKERS)) return;
    colors_animate(0x83 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_shade[x] = 0;
    obj.picture[x] = 1;
    obj.state[x]++;
}

/* takes tmp[2], tmp[3] */
void orb_s1_drops(u8 x)
{
    animate(x, SHINES);
    if (!fall_and_probe(0, x, NULL)) return;
    play_sound(0x2C);
    obj.state[x]++;
}

void orb_s1_lies(u8 x)
{
    animate(x, SHINES);
    if (obj.picture[x] == ON_THE_FLOOR) play_sound(0x51);
}

/* ---- its sparks ---- */

void spark_s1_works(u8 x)
{
    if (obj.kind[spark_orb[x]] != ORB) {
        object_clear(x);
        return;
    }
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s1_flies */
    run_nth(0xB049, obj.state[x], x);
}

void spark_s1_flies(u8 x)
{
    object_moves(x);
    if (animation_ended(x, 0xB0D8)) obj.state[x] = STARTS_OFF;
}
