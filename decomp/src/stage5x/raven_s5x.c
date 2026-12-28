/* The ravens of stage 5', on the posts of the docks and in one of the brick halls. One sits there until the hero is
 * near, and then flies: it backs off a little, dives at the hero, is drawn up again in a curve and towards them,
 * climbs to some height and hovers there until the next dive. Beaten, it cries, burns, and six feathers sway down
 * (enemies/raven.c and flyers.c have what the ravens of all stages share). */
#include "objects.h"

enum { SWOOPS = 4, DIES = 6 };                               /* its states */
enum { STEP_DIVES = 2 };                                     /* of SWOOPS */
enum { FEATHER = 0x24 };                                     /* a kind */
enum { SOUND_CRY = 0x8B };
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { ANIMATIONS = 0xB60A, SITTING = 0, FLYING = 4 };       /* the table of them, and where some are in it */

#define raven_ticks obj.v4
#define raven_climbs_to obj.v6                               /* its height at the end of a dive */

/* (The states get the processor's carry, which goes into their choice by chance.) */
static void run_with_carry(u16 routines, u8 n, u8 x)
{
    call_at_xc(go(nth(routines, n)), x, n >> 7);
}

static void raven_animates(u8 x, u8 which)
{
    faces_hero_and_animates(x, which, ANIMATIONS, NULL);
}

void raven_s5x_works(u8 x)
{
    raven_ticks[x]++;
    raven_s5x_dies_when_beaten(x);
    /* 0 object_set_up, 1 raven_s5x_sits, 2 raven_chooses, 3 raven_hovers_along, 4 raven_s5x_swoops, 5 raven_hovers,
     * 6 raven_dies */
    run_with_carry(0xB52D, obj.state[x], x);
}

void raven_s5x_sits(u8 x)
{
    raven_animates(x, SITTING);
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0 || distance_x(x, NULL) >= 0x78) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.layer[x] &= 0x80;                                    /* from the posts to the ground's layer */
    obj.speed_x[x] = rd(0xB5F3 + obj.left[x]);
    obj.speed_y[x] = 2;
    raven_climbs_to[x] = (chance_from_objects(x, false) & 0x1F) + 0x48;
    obj.state[x] = SWOOPS;
    obj.step[x] = STEP_DIVES;
}

/* ---- it flies ---- */

void raven_s5x_swoops(u8 x)
{
    /* 0 raven_backs_off, 1 raven_s5x_starts_dive, 2 raven_s5x_dives, 3 raven_climbs */
    run_with_carry(0xB685, obj.step[x], x);
}

/* Backwards until its time is over. */
void raven_s5x_starts_dive(u8 x)
{
    raven_animates(x, FLYING);
    object_moves(x);
    if (--obj.timer[x] != 0) return;
    play_sound(SOUND_CRY);
    bool c = raven_aims_dive(x, 0xB6E2);
    raven_climbs_to[x] = (chance_from_objects(x, c) & 0x3F) + 0x58;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

/* Always towards the hero's side, and less and less downwards. On the way down it holds its wings still while it
 * flies at the hero; on the way up it flaps. */
void raven_s5x_dives(u8 x)
{
    enum { GLIDES = 4 };                                     /* a picture */

    object_moves(x);
    u8 right = way_to_hero(x) & 1;
    add_speed_x(x, nth(0xB7C8, right));
    raven_flies_no_faster(x);
    add_speed_y(x, -0x0010);
    if ((s8)obj.speed_y[x] >= 0) {
        raven_animates(x, FLYING);
        bool goes_right = (s8)obj.speed_x[x] >= 0;
        if (goes_right == right) obj.picture[x] = GLIDES;
        return;
    }
    raven_climbs_no_faster(x);
    raven_animates(x, FLYING);
    raven_flaps(x);
    if (obj.y_page[x] == 0 && obj.y[x] < raven_climbs_to[x]) obj.step[x]++;
}

/* ---- it dies ---- */

void raven_s5x_dies_when_beaten(u8 x)
{
    if (obj.state[x] == DIES || !(obj.traits[x] & DEAD)) return;
    play_sound(SOUND_CRY);
    raven_s5x_loses_feathers(x);
    obj.side[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = DIES;
}

void raven_s5x_loses_feathers(u8 x)
{
    enum { FEATHERS = 6 };
    u8 feather;

    for (u8 n = 0; n < FEATHERS; n++) {
        game.other = n;
        if (!free_slot_from_30(&feather, NULL)) return;
        object_make(FEATHER, x, feather);
        game.self = x;
        u16 its = 0xB596 + (n << 2);
        obj.timer[feather] = rd(its);
        obj.v1[feather] = rd(its + 1);
        obj.speed_x[feather] = rd(its + 2);
        obj.speed_y[feather] = rd(its + 3);
    }
}
