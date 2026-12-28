/* The skeleton blaze of stage 5, which jumps down onto the landing stage at the foot of the ship: the parts of it that
 * aren't in enemies/skeleton_blaze.c, and the two halves it falls into. */
#include "objects.h"

enum { HALF_FIRE = 0x2E, FLAMES = 0x9B };                    /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { BREAKS_IN = 4, DIES = 0x0B };                         /* its states */

void blaze_s5_works(u8 x)
{
    obj.timer[x]++;
    blaze_s5_dies_when_beaten(x);
    /* 0 blaze_s5_set_up, 1 none, 2 blaze_s5_walks, 3 blaze_s5_slashes, 4 blaze_s5_breaks_in, 5 blaze_s5_stands_guard,
     * 6 blaze_s5_jumps, 7 blaze_s5_is_in_hop, 8 blaze_s5_slides, 9 blaze_s5_dashes, 10 blaze_s5_turns,
     * 11 blaze_s5_falls_apart */
    run_nth(0xB454, obj.state[x], x);
}

void blaze_s5_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

/* It hits nothing and nothing can kill it until it comes. */
void blaze_s5_set_up(u8 x)
{
    enum { DIES_OF_THE_ROSARY = 0x40 };                      /* obj.flags */

    object_set_up(x, NULL);
    obj.left[x] = 1;
    obj.side[x] = 0;
    obj.flags[x] &= ~DIES_OF_THE_ROSARY;
    obj.state[x] = BREAKS_IN;
    obj.step[x] = 0;
}

/* ---- a half of it: obj.param says which ---- */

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

/* One flies off and falls, the other goes up. It does this in every other frame only. */
static void half_flies(u8 x)
{
    enum { GOES_UP = 0x5E, FLICKERS = 0x10 };                /* pictures from this one on; obj.palette */

    if (--obj.timer[x] == 0) {
        obj.kind[x] = FLAMES;
        obj.state[x] = 0;
        return;
    }
    if (!(obj.timer[x] & 1)) return;
    if (animation_ended(x, nth(0xBA08, obj.param[x]))) {
        object_clear(x);
        return;
    }
    if (obj.picture[x] >= GOES_UP) {
        set_speed_y(x, -0x0100);
        object_moves_y(x);
        return;
    }
    gravity(x);
    if (!fall_and_probe(4, x, NULL)) return;
    obj.state[x]++;
    obj.palette[x] = FLICKERS;
    obj.y[x] += 0x10;
}

void blaze_s5_half_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        if (way_to_hero(x) & 1) turn_speed_x(x);
        return;
    case 1: half_flies(x); return;
    default: half_burns(x);
    }
}

/* What rises from the half on the floor. */
void blaze_s5_half_fire_works(u8 x)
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
    if (animation_ended(x, 0xBA70)) object_clear(x);
}
