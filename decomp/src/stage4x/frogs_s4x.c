/* The green frogs of stage 4'. On the ground one sits and croaks until the hero is near; then it hops at them, low,
 * or, when they are very near, high, and in between it croaks or shoots out its long tongue. Others swim in the
 * pool of the first cave, in strokes: they are sent by flyer_sender_s4x_works (eagles.c). */
#include "objects.h"

enum { TO_THE_RIGHT = 1 };                                   /* way_to_hero */

/* The tongue counts, and stretched out in the air or in the water a frog is long and flat: a box for each picture. */
void frog_s4x_box_by_picture(u8 x)
{
    enum { FIRST_PICTURE = 0x45, BOXES = 0xCE8F };
    u16 box = BOXES + (u8)((obj.picture[x] - FIRST_PICTURE) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* ---- on the ground ---- */

enum { CHOOSES = 0 };                                        /* its first step; the others: frog_s4x_acts */

#define frog_choices obj.timer                               /* it has made so many */
#define frog_rests_for obj.v1                                /* frames */
#define frog_jumps_high obj.v2

void frog_s4x_works(u8 x)
{
    frog_s4x_box_by_picture(x);
    /* 0 object_set_up, 1 frog_s4x_sits, 2 frog_s4x_acts */
    run_nth(0xCE67, obj.state[x], x);
}

void frog_s4x_sits(u8 x)
{
    animate(x, 0xCECF);
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
    if (distance_x(x, NULL) >= 0x60) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

void frog_s4x_acts(u8 x)
{
    /* 0 frog_s4x_chooses, 1 frog_s4x_jumps, 2 frog_s4x_is_in_the_air, 3 frog_s4x_rests, 4 frog_s4x_croaks,
     * 5 frog_s4x_licks */
    run_nth(0xCEEA, obj.step[x], x);
}

/* Always the same sixteen things, one after another. */
void frog_s4x_chooses(u8 x)
{
    enum { STEPS = 0xCF0E };
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
    obj.step[x] = rd(STEPS + (frog_choices[x] & 0x0F));
    frog_choices[x]++;
}

void frog_s4x_jumps(u8 x)
{
    if (distance_x(x, NULL) < 0x40) {
        play_sound(0xC6);
        frog_jumps_high[x] = 1;
        set_speed_x(x, -0x00E0);
        set_speed_y(x, -0x0400);
    } else {
        frog_jumps_high[x] = 0;
        set_speed_x(x, -0x01C0);
        set_speed_y(x, -0x00C0);
    }
    obj.step[x]++;
    if (obj.left[x]) turn_speed_x(x);
}

void frog_s4x_is_in_the_air(u8 x)
{
    enum { ANIMATIONS = 0xCFA7, SITTING = 0x45 };            /* a table for low and high; a picture */
    animate(x, nth(ANIMATIONS, frog_jumps_high[x]));
    if (!fall_and_probe(8, x, NULL)) {
        add_speed_y(x, -0x0014);                             /* it falls more slowly than other things */
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.picture[x] = SITTING;
    frog_rests_for[x] = 8;
    obj.step[x]++;
}

void frog_s4x_rests(u8 x)
{
    if (--frog_rests_for[x] == 0) obj.step[x] = CHOOSES;
}

void frog_s4x_croaks(u8 x)
{
    if (animation_ended(x, 0xCFD3)) obj.step[x] = CHOOSES;
}

void frog_s4x_licks(u8 x)
{
    if (animation_ended(x, 0xCFED)) obj.step[x] = CHOOSES;
}

/* ---- in the water ---- */

static void swims_a_stroke(u8 x)
{
    set_speed_x(x, -0x0170);
    set_speed_y(x, -0x0020);
    if (obj.left[x]) turn_speed_x(x);
}

/* It comes in from one side, by chance, deep in the water. Each stroke drives it on and up, until it has slowed
 * down; then it sinks for a moment. */
#define frog_sinks_for obj.timer
void swimming_frog_s4x_works(u8 x)
{
    enum { SET_UP, SWIMS, SINKS };
    enum { SIDES = 0xD0BD, SLOWS_BY = 0xD0C1 };              /* where it comes in, by the way it faces */

    frog_s4x_box_by_picture(x);
    if (obj.state[x] == SET_UP) {
        object_set_up(x, NULL);
        random_next(NULL);
        obj.left[x] = game.random & 1;
        set_x(x, nth(SIDES, obj.left[x]));
        from_the_edge(x);
        random_next(NULL);
        obj.y[x] = (game.random & 0x1F) + 0xCC;
        swims_a_stroke(x);
        return;
    }
    if (obj.state[x] == SWIMS) {
        animate(x, 0xD0B8);
        object_moves_y(x);
        object_moves_x(x);
        u8 before = obj.speed_x[x];
        add_speed_x(x, nth(SLOWS_BY, obj.left[x]));
        if (((obj.speed_x[x] ^ before) & 0x80) == 0) return;
        set_speed_x(x, 0);
        set_speed_y(x, 0x00C0);
        frog_sinks_for[x] = 0x10;
        obj.state[x]++;
        return;
    }
    if (--frog_sinks_for[x] != 0) {
        object_moves_y(x);
        return;
    }
    obj.state[x] = SWIMS;
    obj.anim_wait[x] = 0;
    obj.anim_at[x] = 0;
    swims_a_stroke(x);
}
