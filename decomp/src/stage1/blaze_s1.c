/* The skeleton blaze of the burning town, as far as stage 1 has it for itself: how it is set up, and its end. What it
 * does is in enemies/skeleton_blaze.c. It falls in two halves: the legs drop and lie there, the upper half falls a
 * little and then rises as smoke. A half that lies on the ground goes up in one explosion after another. */
#include "objects.h"

enum { BLAZE_BREAKS_IN = 4, BLAZE_DIES = 0x0B };             /* states */
enum { HALF_FIRE = 0x50 };                                   /* a kind */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { DIES_OF_THE_ROSARY = 0x40 };                          /* obj.flags */

void blaze_works(u8 x)
{
    obj.timer[x]++;
    blaze_dies_when_beaten(x);
    /* 0 blaze_set_up, 2 blaze_walks, 3 blaze_slashes, 4 blaze_breaks_in, 5 blaze_stands_guard, 6 blaze_jumps,
       7 blaze_is_in_hop, 8 blaze_slides, 9 blaze_dashes, 10 blaze_turns, 11 blaze_falls_apart */
    run_nth(0xBDB6, obj.state[x], x);
}

void blaze_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= BLAZE_DIES || !(obj.traits[x] & DEAD)) return;
    obj.state[x] = BLAZE_DIES;
    obj.step[x] = 0;
}

/* It always waits behind a window: bit 7 of its parameter. Without that it would go to state 1, which doesn't exist. */
void blaze_set_up(u8 x)
{
    enum { BEHIND_WINDOW = 0x80 };

    object_set_up(x, NULL);
    obj.step[x] = 1;
    if (!(obj.param[x] & BEHIND_WINDOW)) return;
    obj.side[x] = 0;
    obj.flags[x] &= ~DIES_OF_THE_ROSARY;
    obj.state[x] = BLAZE_BREAKS_IN;
    obj.step[x] = 0;
}

/* ---- a half; its parameter: 0 the upper one, 1 the legs ---- */

/* In the air, a step in every other frame. */
static void half_falls(u8 x)
{
    enum { IS_SMOKE = 0x62 };                                /* obj.picture: from here on */

    if (--obj.timer[x] == 0) {
        becomes_flames(x);
        return;
    }
    if (!(obj.timer[x] & 1)) return;
    if (animation_ended(x, nth(0xC38C, obj.param[x]))) {
        object_clear(x);
        return;
    }
    if (obj.picture[x] >= IS_SMOKE) {
        set_speed_y(x, -0x0100);
        object_moves_y(x);
        return;
    }
    gravity(x);
    if (!fall_and_probe(4, x, NULL)) return;
    obj.state[x]++;
    obj.palette[x] = 0x10;
    obj.y[x] += 0x10;
}

static void half_burns(u8 x)
{
    u8 fire;

    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    if ((obj.timer[x] & 7) != 0 || !free_slot_from_30(&fire, NULL)) return;
    object_make(HALF_FIRE, x, fire);
    obj.left[fire] = obj.left[x];
}

void blaze_half_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:                                                  /* away from the hero */
        object_set_up(x, NULL);
        if (way_to_hero(x) & 1) turn_speed_x(x);
        return;
    case 1:
        half_falls(x);
        return;
    }
    half_burns(x);
}

/* Up from where it lies. */
void blaze_half_fire_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        play_sound(0x13);
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        set_speed_y(x, -0x0300);
        return;
    }
    object_moves_y(x);
    if (animation_ended(x, 0xC3F4)) object_clear(x);
}
