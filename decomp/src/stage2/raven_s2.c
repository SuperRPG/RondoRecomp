/* The ravens of stage 2's garden. They sit on walls and statues until the hero is near. Then a raven flies: it backs
 * off a little, dives at the hero, is drawn up again in a curve and towards them, climbs to some height and hovers
 * there until the next dive. Outside the picture it comes back in. Beaten, it cries, burns, and six feathers sway down
 * (enemies/raven.c has what the ravens of all stages share). Some only sit there and never fly. */
#include "objects.h"

enum { SITS = 1, CHOOSES, HOVERS_ALONG, SWOOPS, HOVERS, DIES };        /* its states */
enum { STEP_DIVES = 2 };                                     /* of SWOOPS */
enum { FEATHER = 0x21, SMALL_FLAMES = 0x9C };                /* kinds */
enum { SOUND_CRY = 0x8B, SOUND_FLAPS = 0x22 };
enum { DEAD = 0x80 };                                        /* obj.traits */
/* where its animations are in the table of them */
enum { ANIMATIONS = 0xB409, SITTING = 0, HOVERING = 2, FLYING = 4, DYING = 8 };

#define raven_param obj.param                                /* bit 0: faces right; the next: takes off faster */
enum { NEVER_FLIES = 0x80 };                                 /* in it */
#define raven_climbs_to obj.v6                               /* its height at the end of a dive */
#define raven_ticks obj.v4
#define raven_flights obj.v1                                 /* counts them; nobody reads it */

/* (The states get the processor's carry, which goes into their choice by chance.) */
static void run_with_carry(u16 routines, u8 n, u8 x)
{
    call_at_xc(go(nth(routines, n)), x, n >> 7);
}

void raven_s2_works(u8 x)
{
    raven_ticks[x]++;
    raven_s2_dies_when_beaten(x);
    /* 0 raven_s2_set_up, 1 raven_s2_sits, 2 raven_s2_chooses, 3 raven_s2_hovers_along, 4 raven_s2_swoops, 5
     * raven_s2_hovers, 6 raven_s2_dies */
    run_with_carry(0xB303, obj.state[x], x);
}

/* One of its animations; once it flies it faces the hero. True at the end.
 * gives tmp[0] */
bool raven_s2_animates(u8 x, u8 which)
{
    if (obj.state[x] > SITS) obj.left[x] = way_to_hero(x) & 1;
    return animation_ended(x, rd16(ANIMATIONS + which));
}

/* ---- it sits ---- */

void raven_s2_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = raven_param[x] & 1;
    random_next(NULL);
    obj.anim_at[x] = game.random & 0x0F;
}

void raven_s2_sits(u8 x)
{
    raven_s2_animates(x, SITTING);
    if (raven_param[x] & NEVER_FLIES || distance_x(x, NULL) >= 0x68) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.layer[x] &= 0x80;                                    /* from the statues to the ground's layer */
    obj.speed_x[x] = rd(0xB3E7 + obj.left[x]);
    set_speed_y(x, nth(0xB3E9, raven_param[x] >> 1));
    raven_climbs_to[x] = (chance_from_objects(x, false) & 0x1F) + 0x48;
    obj.state[x] = SWOOPS;
    obj.step[x] = STEP_DIVES;
}

/* ---- it flies ---- */

void raven_s2_chooses(u8 x, bool c)
{
    raven_chooses(x, c, 0xB494);
}

void raven_s2_swoops(u8 x)
{
    /* 0 raven_backs_off, 1 raven_s2_starts_dive, 2 raven_s2_dives, 3 raven_s2_climbs */
    run_with_carry(0xB4B6, obj.step[x], x);
}

/* Backwards until its time is over. */
void raven_s2_starts_dive(u8 x)
{
    raven_s2_animates(x, FLYING);
    object_moves(x);
    if (--obj.timer[x] != 0) return;
    play_sound_if_seen(SOUND_CRY, x);
    bool c = raven_aims_dive(x, 0xB513);
    raven_climbs_to[x] = (chance_from_objects(x, c) & 0x3F) + 0x58;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

/* Always towards the hero's side, and less and less downwards. On the way down it holds its wings still while it flies
 * at the hero; on the way up it flaps. */
void raven_s2_dives(u8 x)
{
    enum { GLIDES = 0x4A };                                  /* a picture */
    object_moves(x);
    u8 right = way_to_hero(x) & 1;
    add_speed_x(x, nth(0xB5F9, right));
    raven_s2_flies_no_faster(x);
    add_speed_y(x, -0x0010);
    if ((s8)obj.speed_y[x] >= 0) {
        raven_s2_animates(x, FLYING);
        bool goes_right = (s8)obj.speed_x[x] >= 0;
        if (goes_right == right) obj.picture[x] = GLIDES;
        return;
    }
    raven_climbs_no_faster(x);
    raven_s2_animates(x, FLYING);
    raven_s2_flaps(x);
    if (obj.y_page[x] == 0 && obj.y[x] < raven_climbs_to[x]) obj.step[x]++;
}

void raven_s2_flies_no_faster(u8 x)
{
    raven_flies_no_faster(x);
}

void raven_s2_flaps(u8 x)
{
    if ((raven_ticks[x] & 3) == 0) play_sound_if_seen(SOUND_FLAPS, x);
}

/* Half as fast in every other frame, until it stands still or is near the top of the screen. */
void raven_s2_climbs(u8 x)
{
    raven_s2_animates(x, FLYING);
    raven_s2_flaps(x);
    object_moves(x);
    if (obj.y_page[x] != 0) return;
    if (obj.y[x] >= 0x10) {
        if (raven_ticks[x] & 1) return;
        object_half_as_fast(x);
        s16 speed_y = obj.speed_y[x] << 8 | obj.speed_y_part[x];
        if (speed_y != 0 && speed_y != -1) return;
    }
    obj.state[x] = HOVERS;
    obj.step[x] = 0;
}

/* From outside the picture towards the hero, for a time that differs. */
void raven_s2_hovers_along(u8 x)
{
    if (obj.step[x] == 0) {
        set_speed_x(x, rd16_high_first(0xB6AC + (way_to_hero(x) & 1) * 2));
        random_next(NULL);
        obj.timer[x] = rd(0xB6B0 + (game.random & 7));
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        raven_flights[x]++;
        obj.step[x]++;
        return;
    }
    raven_s2_animates(x, HOVERING);
    if (--obj.timer[x] != 0) {
        object_moves_x(x);
        return;
    }
    obj.state[x] = HOVERS;
    obj.step[x] = 0;
}

void raven_s2_hovers(u8 x)
{
    if (obj.step[x] == 0) {
        obj.timer[x] = 0x1C;
        obj.step[x]++;
        return;
    }
    raven_s2_animates(x, HOVERING);
    if (--obj.timer[x] == 0) obj.state[x] = CHOOSES;
}

/* ---- it dies ---- */

void raven_s2_dies_when_beaten(u8 x)
{
    if (obj.state[x] == DIES || !(obj.traits[x] & DEAD)) return;
    play_sound_if_seen(SOUND_CRY, x);
    raven_s2_loses_feathers(x);
    obj.side[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = DIES;
}

void raven_s2_loses_feathers(u8 x)
{
    enum { FEATHERS = 6 };
    u8 feather;

    for (u8 n = 0; n < FEATHERS; n++) {
        game.other = n;
        if (!free_slot_from_30(&feather, NULL)) return;
        object_make(FEATHER, x, feather);
        game.self = x;
        u16 its = 0xB36C + (n << 2);
        obj.timer[feather] = rd(its);
        obj.v1[feather] = rd(its + 1);
        obj.speed_x[feather] = rd(its + 2);
        obj.speed_y[feather] = rd(its + 3);
    }
}

void raven_s2_dies(u8 x)
{
    if (!raven_s2_animates(x, DYING)) return;
    obj.kind[x] = SMALL_FLAMES;
    obj.state[x] = 0;
}

void feather_s2_works(u8 x)
{
    /* 0 feather_set_up, 1 next_state_after_timer, 2 feather_swings, 3 feather_swings_back, 4 feather_s2_burns */
    feather_works(x, 0xB711);
}

void feather_s2_burns(u8 x)
{
    becomes_flames(x);
}
