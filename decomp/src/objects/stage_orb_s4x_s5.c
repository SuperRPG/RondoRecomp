/* The orbs that Carmilla (stage 4', stage4x/carmilla.c and laura.c) and Death (stage 5, stage5/death.c) leave, and
 * their sparks: the same twice, each with tables of its own. What all bosses' orbs share is in stage_orb.c; stages 3
 * and 4 are in stage_orb_s3_s4.c. */
#include "../level/rooms.h"

enum { ORB_S4X = 0x22, ORB_S5 = 0x29 };                      /* kinds */
enum { TAKEN = 6 };                                          /* a state of an orb */
enum { STARTS_OFF = 1 };                                     /* and one of a spark */
enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 5 };             /* obj.hit_by */
enum { ON_THE_FLOOR = 0x0D };                                /* the picture with which the orb rings */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

static void orb_flickers(u8 x, u16 pictures)
{
    animate(x, pictures);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

/* `shades`: the first of its six, all of them for `slot`. */
static void orb_takes_shape(u8 x, u16 pictures, u8 shades, u8 slot)
{
    enum { SHADES = 6 };
    if (!animation_ended(x, pictures)) return;
    colors_animate(shades + orb_shade[x], slot);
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
static void spark_of_orb_works(u8 x, u8 orb, u16 states)
{
    if (obj.kind[spark_orb[x]] != orb) {
        object_clear(x);
        return;
    }
    run_nth(states, obj.state[x], x);
}

static void spark_flies(u8 x, u16 pictures)
{
    object_moves(x);
    if (animation_ended(x, pictures)) obj.state[x] = STARTS_OFF;
}

/* ---- stage 4', in the middle of the room ---- */

void orb_s4x_works(u8 x)
{
    orb_may_be_taken(x);
    /* 0 orb_set_up, 1 orb_s4x_flickers, 2 orb_s4x_takes_shape, 3 orb_appears_in_middle, 4 orb_s4x_drops,
       5 orb_s4x_lies, 6 orb_dissolves */
    run_nth(0xADE1, obj.state[x], x);
}

void orb_s4x_flickers(u8 x)
{
    orb_flickers(x, 0xAE68);
}

void orb_s4x_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xAE68, 0x83, 5);
}

void orb_s4x_drops(u8 x)
{
    orb_drops(x, 0xAF17);
}

void orb_s4x_lies(u8 x)
{
    orb_lies(x, 0xAF17);
}

void spark_s4x_works(u8 x)
{
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s4x_flies */
    spark_of_orb_works(x, ORB_S4X, 0xAF85);
}

void spark_s4x_flies(u8 x)
{
    spark_flies(x, 0xB014);
}

/* ---- stage 5: its place is one in the level, over the mast where Death was beaten ---- */

void orb_s5_works(u8 x)
{
    orb_s5_may_be_taken(x);
    /* 0 orb_s5_set_up, 1 orb_s5_flickers, 2 orb_s5_takes_shape, 3 orb_s5_appears, 4 orb_s5_drops, 5 orb_s5_lies,
       6 orb_s5_dissolves */
    run_nth(0xAF38, obj.state[x], x);
}

/* (orb_may_be_taken again) */
void orb_s5_may_be_taken(u8 x)
{
    if (obj.state[x] >= TAKEN || obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    play_sound(0x0B);
    obj.timer[x] = 0x10;
    obj.state[x] = TAKEN;
}

void orb_s5_set_up(u8 x)
{
    enum { PLACE = 0x0470, STAGE_CLEAR = 0x5C, DISC_FADES = 0x0C };
    object_set_up(x, NULL);
    obj.timer[x] = 0xC0;
    set_x(x, PLACE - (layers.x_page[0] << 8 | layers.x[0]));
    set_y(x, 0x0028);
    tiles_put(0x81, 5);
    colors_animate(0xA0, 8);
    card_15(DISC_FADES);
    game.flags |= CHIP_PLAYS;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

void orb_s5_flickers(u8 x)
{
    orb_flickers(x, 0xAFC4);
}

void orb_s5_takes_shape(u8 x)
{
    orb_takes_shape(x, 0xAFC4, 0xA1, 8);
}

/* It gets brighter every fourth frame. */
void orb_s5_appears(u8 x)
{
    enum { SHADES = 8 };
    if ((game.frame & 3) != 0) return;
    colors_animate(0xA7 + orb_shade[x], 5);
    if (++orb_shade[x] < SHADES) return;
    orb_sheds_sparks_2a(x);
    obj.side[x] = 1;                                         /* it can be taken from now on */
    obj.state[x]++;
}

void orb_s5_drops(u8 x)
{
    orb_drops(x, 0xB073);
}

void orb_s5_lies(u8 x)
{
    orb_lies(x, 0xB073);
}

void orb_s5_dissolves(u8 x)
{
    enum { POINTS_ARE_COUNTED = 6 };                         /* game.leaving */
    orb_picture_dissolves(0xAB04);
    if (--obj.timer[x] != 0) return;
    game.leaving = POINTS_ARE_COUNTED;
    object_clear(x);
}

void spark_s5_works(u8 x)
{
    /* 0 object_set_up, 1 spark_starts_off, 2 next_state_after_v1, 3 spark_s5_flies */
    spark_of_orb_works(x, ORB_S5, 0xB0E1);
}

void spark_s5_flies(u8 x)
{
    spark_flies(x, 0xB170);
}
