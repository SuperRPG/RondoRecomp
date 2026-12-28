/* The ravens on the bridge of stage 2': enemies/raven.c and flyers.c with this stage's tables. They sit until the
 * hero is near; then they come down in a curve, climb, rest in the air, and dive again and again. */
#include "objects.h"

enum { FEATHER = 0x2B };                                     /* a kind */
enum { SWOOPS = 4, DIES = 6 };                               /* its states */
enum { STEP_DIVES = 2 };                                     /* of SWOOPS */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { ANIMATIONS = 0xBEFE, SITTING = 0, FLYING = 4 };       /* a table of them, and where in it they are */
enum { SOUND_CRY = 0x93 };

#define raven_ticks obj.v4
#define raven_climbs_to obj.v6                               /* its height at the end of a dive */

static void starts_over(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

void raven_s2x_works(u8 x)
{
    raven_ticks[x]++;
    raven_s2x_dies_when_beaten(x);
    /* 0 object_set_up, 1 raven_s2x_sits, 2 raven_chooses, 3 raven_hovers_along, 4 raven_s2x_swoops, 5 raven_hovers,
       6 raven_dies; they get the processor's carry, which goes into the choice */
    call_at_xc(go(nth(0xBE2A, obj.state[x])), x, obj.state[x] >> 7);
}

void raven_s2x_dies_when_beaten(u8 x)
{
    if (obj.state[x] == DIES || !(obj.traits[x] & DEAD)) return;
    play_sound(SOUND_CRY);
    raven_s2x_loses_feathers(x);
    obj.side[x] = 0;
    starts_over(x);
    obj.state[x] = DIES;
}

void raven_s2x_loses_feathers(u8 x)
{
    enum { FEATHERS = 6 };
    u8 feather;

    for (u8 n = 0; n < FEATHERS; n++) {
        game.other = n;
        if (!free_slot_from_30(&feather, NULL)) return;
        object_make(FEATHER, x, feather);
        game.self = x;
        u16 its = 0xBE93 + (n << 2);
        obj.timer[feather] = rd(its);
        obj.v1[feather] = rd(its + 1);
        obj.speed_x[feather] = rd(its + 2);
        obj.speed_y[feather] = rd(its + 3);
    }
}

void raven_s2x_sits(u8 x)
{
    faces_hero_and_animates(x, SITTING, ANIMATIONS, NULL);
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0 || distance_x(x, NULL) >= 0x78) return;
    starts_over(x);
    obj.layer[x] &= 0x80;                                    /* to the ground's layer */
    obj.speed_y[x] = 3;
    random_next(NULL);
    raven_climbs_to[x] = (game.random & 0x7F) + 0x44;
    obj.state[x] = SWOOPS;
    obj.step[x] = STEP_DIVES;
}

void raven_s2x_swoops(u8 x)
{
    /* 0 raven_backs_off, 1 raven_s2x_starts_dive, 2 raven_s2x_dives, 3 raven_climbs */
    call_at_xc(go(nth(0xBF79, obj.step[x])), x, obj.step[x] >> 7);
}

/* Backwards until its time is over. */
void raven_s2x_starts_dive(u8 x)
{
    faces_hero_and_animates(x, FLYING, ANIMATIONS, NULL);
    object_moves(x);
    if (--obj.timer[x] != 0) return;
    play_sound(SOUND_CRY);
    raven_aims_dive(x, 0xBFD6);
    random_next(NULL);
    raven_climbs_to[x] = (game.random & 0x7F) + 0x18;
    starts_over(x);
    obj.step[x]++;
}

/* Always towards the hero's side, and less and less downwards. On the way down it holds its wings still while it
 * flies at the hero; on the way up it flaps. */
void raven_s2x_dives(u8 x)
{
    enum { GLIDES = 0x20 };                                  /* a picture */

    object_moves(x);
    u8 right = way_to_hero(x) & 1;
    add_speed_x(x, nth(0xC0BC, right));
    raven_flies_no_faster(x);
    add_speed_y(x, -0x0010);
    if ((s8)obj.speed_y[x] >= 0) {
        faces_hero_and_animates(x, FLYING, ANIMATIONS, NULL);
        bool goes_right = (s8)obj.speed_x[x] >= 0;
        if (goes_right == right) obj.picture[x] = GLIDES;
        return;
    }
    raven_climbs_no_faster(x);
    faces_hero_and_animates(x, FLYING, ANIMATIONS, NULL);
    raven_flaps(x);
    if (obj.y_page[x] == 0 && obj.y[x] < raven_climbs_to[x]) obj.step[x]++;
}
