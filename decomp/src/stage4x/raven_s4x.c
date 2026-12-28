/* The ravens of stage 4'. One sits until the hero is near, and then flies: it dives at the hero, is drawn up again
 * in a curve and towards them, climbs to some height, backs off a little and dives again. Beaten, it cries, burns,
 * and six feathers sway down (enemies/raven.c and flyers.c have what the ravens of all stages share). */
#include "objects.h"

enum { SWOOPS = 4, DIES = 6 };                               /* its states */
enum { STEP_DIVES = 2 };                                     /* of SWOOPS */
enum { FEATHER = 0x3E };                                     /* a kind */
enum { SOUND_CRY = 0xC7 };
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { ANIMATIONS = 0xD1B1, SITTING = 0, FLYING = 4 };       /* the table of them, and where some are in it */

#define raven_ticks obj.v4
#define raven_climbs_to obj.v6                               /* its height at the end of a dive */

/* (The states get what the jump leaves in the processor: its carry goes into their choice by chance.) */
static void run_with_carry(u16 routines, u8 n, u8 x)
{
    u16 at = go(nth(routines, n));
    call_regs(at, (Regs){.a = at >> 8, .x = x, .y = n << 1, .c = n >> 7});
}

static void raven_animates(u8 x, u8 which)
{
    faces_hero_and_animates(x, which, ANIMATIONS, NULL);
}

static u8 chance(void)
{
    random_next(NULL);
    return game.random & 0x7F;
}

void raven_s4x_works(u8 x)
{
    raven_ticks[x]++;
    raven_s4x_dies_when_beaten(x);
    /* 0 object_set_up, 1 raven_s4x_sits, 2 raven_chooses, 3 raven_hovers_along, 4 raven_s4x_swoops, 5 raven_hovers,
     * 6 raven_dies */
    run_with_carry(0xD0DD, obj.state[x], x);
}

void raven_s4x_sits(u8 x)
{
    raven_animates(x, SITTING);
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0 || distance_x(x, NULL) >= 0x60) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.layer[x] &= 0x80;                                    /* from what it sat on to the ground's layer */
    obj.speed_y[x] = 3;
    raven_climbs_to[x] = chance() + 0x44;
    obj.state[x] = SWOOPS;
    obj.step[x] = STEP_DIVES;
}

/* ---- it flies ---- */

void raven_s4x_swoops(u8 x)
{
    /* 0 raven_backs_off, 1 raven_s4x_starts_dive, 2 raven_s4x_dives, 3 raven_climbs */
    run_with_carry(0xD22C, obj.step[x], x);
}

/* Backwards until its time is over. */
void raven_s4x_starts_dive(u8 x)
{
    raven_animates(x, FLYING);
    object_moves(x);
    if (--obj.timer[x] != 0) return;
    play_sound(SOUND_CRY);
    raven_aims_dive(x, 0xD289);
    raven_climbs_to[x] = chance() + 0x18;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

/* Always towards the hero's side, and less and less downwards. On the way down it holds its wings still while it
 * flies at the hero; on the way up it flaps. */
void raven_s4x_dives(u8 x)
{
    enum { GLIDES = 0x4F };                                  /* a picture */

    object_moves(x);
    u8 right = way_to_hero(x) & 1;
    add_speed_x(x, nth(0xD36F, right));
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

void raven_s4x_dies_when_beaten(u8 x)
{
    if (obj.state[x] == DIES || !(obj.traits[x] & DEAD)) return;
    play_sound(SOUND_CRY);
    raven_s4x_loses_feathers(x);
    obj.side[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = DIES;
}

void raven_s4x_loses_feathers(u8 x)
{
    enum { FEATHERS = 6, SPEEDS = 0xD146 };
    u8 feather;

    for (u8 n = 0; n < FEATHERS; n++) {
        game.other = n;
        if (!free_slot_from_30(&feather, NULL)) return;
        object_make(FEATHER, x, feather);
        game.self = x;
        u16 its = SPEEDS + (n << 2);
        obj.timer[feather] = rd(its);
        obj.v1[feather] = rd(its + 1);
        obj.speed_x[feather] = rd(its + 2);
        obj.speed_y[feather] = rd(its + 3);
    }
}
