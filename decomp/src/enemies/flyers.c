/* What flying enemies have in common in the stages that have them: the raven's way up and its rests between two dives,
 * its feathers, the bat's flutter, and how the flying eye (peeping_eye.c) dies. */
#include "objects.h"

enum { DEAD = 0x80 };                                        /* obj.traits */
enum { SMALL_FLAMES = 0x9C };

/* ---- the raven: it flies at the hero in curves and rests in the air in between ---- */

#define raven_counts obj.v4                                  /* its frames */
enum { RAVEN_CHOOSES = 2, RAVEN_HOVERS = 5 };                /* its states */
enum { HOVERS = 2, CLIMBS = 4, DIES = 8 };                   /* where its animations are in the stage's table of them */

/* Up from a dive: half as fast in every other frame, until it stands still or is near the top of the screen. */
void raven_climbs(u8 x, u16 table)
{
    faces_hero_and_animates(x, CLIMBS, table, NULL);
    raven_flaps(x);
    object_moves(x);
    if (obj.y_page[x] != 0) return;
    if (obj.y[x] >= 0x10) {
        if (raven_counts[x] & 1) return;
        menu_flame_half_speed(x);
        s16 speed_y = obj.speed_y[x] << 8 | obj.speed_y_part[x];
        if (speed_y != 0 && speed_y != -1) return;
    }
    obj.state[x] = RAVEN_HOVERS;
    obj.step[x] = 0;
}

/* From outside the screen towards the hero, for a time that differs. */
void raven_hovers_along(u8 x, u16 table)
{
    enum { SPEEDS = 0x271, TIMES = 0x275 };                  /* in the same table */

    if (obj.step[x] == 0) {
        u8 right = way_to_hero(x) & 1;
        set_speed_x(x, rd16_high_first(table + SPEEDS + right * 2));
        random_next(NULL);
        obj.timer[x] = rd(table + TIMES + (game.random & 7));
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.v1[x]++;
        obj.step[x]++;
        return;
    }
    faces_hero_and_animates(x, HOVERS, table, NULL);
    if (--obj.timer[x] != 0) {
        object_moves_x(x);
        return;
    }
    obj.state[x] = RAVEN_HOVERS;
    obj.step[x] = 0;
}

void raven_hovers(u8 x, u16 table)
{
    if (obj.step[x] == 0) {
        obj.timer[x] = 0x1C;
        obj.step[x]++;
        return;
    }
    faces_hero_and_animates(x, HOVERS, table, NULL);
    if (--obj.timer[x] == 0) obj.state[x] = RAVEN_CHOOSES;
}

void raven_dies(u8 x, u16 table)
{
    bool ended;
    faces_hero_and_animates(x, DIES, table, &ended);
    if (!ended) return;
    obj.kind[x] = SMALL_FLAMES;
    obj.state[x] = 0;
}

/* One of the six feathers it loses as it dies: they fly apart, sway down, and burn. */
void feather_works(u8 x, u16 states)
{
    feather_lasts_v1(x);
    run_nth(states, obj.state[x], x);
}

/* ---- the bat ---- */

/* Up and down on its way; obj.timer is the angle of that. */
void bat_flutters(u8 x)
{
    SET16(tmp[0], 0x0100);
    cosine_times(obj.timer[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves(x);
    obj.timer[x] += 2;
}

/* ---- the flying eye ---- */

/* The pupil burns at once and the orbs one after another; `times`: when each of them does. */
void eye_dies_when_beaten(u8 x, u16 times)
{
    enum { ORBS = 6, EYE_GONE = 4 };

    if (!(obj.traits[x] & DEAD) || obj.state[x] == EYE_GONE) return;
    u8 pupil = x + 1;
    obj.kind[pupil] = SMALL_FLAMES;
    obj.state[pupil] = 0;
    for (int n = 0; n < ORBS; n++) {
        u8 orb = x + 2 + n;
        obj.weapon[orb] = rd(times + n);
        obj.side[orb] = 0;
        obj.class[orb] &= 0x87;
    }
    obj.side[x] = 0;
    obj.picture[x] = 0;
    obj.state[x] = EYE_GONE;
}
