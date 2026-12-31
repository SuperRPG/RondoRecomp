/* The bone serpent of stage 4: a skull with seven bones behind it that comes in from above and flies round the hero,
 * through walls and all. It always goes for some place close to them, another one every second or so, but turns only
 * slowly, so it flies in wide bows. The bones go exactly where the skull went. When the skull is beaten they burst one
 * after another. As long as the hero stays, more of them come, in some rooms two at a time. */
#include "objects.h"

enum { SERPENT = 0x4F, SERPENT_TAIL, FLAME = 0x9B };         /* kinds */
enum { FIRST_SERPENT = 0x20, SECOND_SERPENT = 0x28, TAIL_BONES = 7 };        /* slots */

/* The skull's last 64 speeds, the newest first, for two serpents. They lie over the code of the bone dragon, which
 * isn't in the same rooms. */
enum { SPEEDS_KEPT = 0x40 };
enum { SPEEDS_X = 0xB2F4, SPEEDS_X_PART = 0xB374, SPEEDS_Y = 0xB3F4, SPEEDS_Y_PART = 0xB474, LISTS_END = 0xB4F4 };
enum { LIST_AFTER_LIST = SPEEDS_X_PART - SPEEDS_X };

static u8 last_speed_of(u8 serpent)
{
    return rd(0xCF7C + obj.param[serpent]);
}

static u8 first_speed_of(u8 serpent)
{
    return last_speed_of(serpent) - (SPEEDS_KEPT - 1);
}

/* ---- the skull ---- */

#define serpent_angle obj.timer                              /* 0 right, 40 down */
#define serpent_goes_for obj.v3                              /* one of eight places around the hero */
#define serpent_goes_for_time obj.v4                         /* frames */

void bone_serpent_works(u8 x)
{
    bone_serpent_flies(x);
    for (u8 n = 0; n < SPEEDS_KEPT - 1; n++) {
        u8 at = last_speed_of(x) - n;
        for (u16 list = SPEEDS_X; list < LISTS_END; list += LIST_AFTER_LIST) wr(list + at, rd(list - 1 + at));
    }
    u8 newest = first_speed_of(x);
    wr(SPEEDS_X + newest, obj.speed_x[x]);
    wr(SPEEDS_X_PART + newest, obj.speed_x_part[x]);
    wr(SPEEDS_Y + newest, obj.speed_y[x]);
    wr(SPEEDS_Y_PART + newest, obj.speed_y_part[x]);
}

/* With bit 7 of its parameter it starts where it is: one is there from the beginning. */
static void serpent_appears(u8 x)
{
    object_set_up(x, NULL);
    if ((s8)obj.param[x] >= 0) {
        set_x(x, 0x0080);
        set_y(x, -0x0040);
    }
    obj.param[x] &= 0x7F;
    serpent_angle[x] = 0x40;
    for (u8 n = 0; n < SPEEDS_KEPT; n++) {
        u8 at = first_speed_of(x) + n;
        for (u16 list = SPEEDS_X; list < LISTS_END; list += LIST_AFTER_LIST) wr(list + at, 0);
    }
    for (u8 n = 0; n < TAIL_BONES; n++) {
        u8 bone = x + 1 + n;
        object_clear(bone);
        object_make(SERPENT_TAIL, x, bone);
        obj.timer[bone] = n;
        obj.v1[bone] = x;
    }
}

void bone_serpent_flies(u8 x)
{
    enum { PLACES = 0xD063 };                                /* for each: how far from the hero, across and down */

    if (obj.state[x] == 0) {
        serpent_appears(x);
        return;
    }
    obj.picture[x] = 0x80 + (serpent_angle[x] >> 5);
    if (serpent_goes_for_time[x] == 0) {
        random_next(NULL);
        serpent_goes_for_time[x] = (game.random & 0x1F) + 0x40;
        random_next(NULL);
        serpent_goes_for[x] = game.random & 7;
    }
    serpent_goes_for_time[x]--;
    SET16(tmp[0], 0x0100);
    set_speed_by_angle(serpent_angle[x], x);
    object_moves(x);
    u16 place = PLACES + (u8)(serpent_goes_for[x] << 2);
    SET16(tmp[8], AT_X(HERO) + rd16(place));
    SET16(tmp[0xA], AT_Y(HERO) + rd16(place + 2));
    tmp[2] = angle_to_point(x);
    tmp[0] = 1;
    tmp[1] = serpent_angle[x];
    serpent_angle[x] = turn_angle_towards();
}

/* ---- the bones behind it ---- */

#define tail_place obj.timer                                 /* 0: next to the skull */
#define tail_skull obj.v1                                    /* its slot */
#define tail_bursts_in obj.v2                                /* frames */

void bone_serpent_tail_works(u8 x)
{
    /* 0 object_set_up, 1 bone_serpent_tail_follows, 2 bone_serpent_tail_bursts */
    run_nth(0xD095, obj.state[x], x);
}

/* It moves as the skull did, some frames later for each bone. */
void bone_serpent_tail_follows(u8 x)
{
    enum { LATER_BY = 0xD0E8 };

    u8 skull = tail_skull[x];
    if (obj.kind[skull] != SERPENT) {
        tail_bursts_in[x] = (tail_place[x] << 2) + 0x10;
        obj.side[x] = 0;
        obj.state[x]++;
        return;
    }
    u8 at = first_speed_of(skull) + rd(LATER_BY + tail_place[x]);
    obj.speed_x[x] = rd(SPEEDS_X + at);
    obj.speed_x_part[x] = rd(SPEEDS_X_PART + at);
    obj.speed_y[x] = rd(SPEEDS_Y + at);
    obj.speed_y_part[x] = rd(SPEEDS_Y_PART + at);
    object_moves(x);
}

void bone_serpent_tail_bursts(u8 x)
{
    if (--tail_bursts_in[x] != 0) return;
    play_sound(0x11);
    obj.kind[x] = FLAME;
    obj.state[x] = 0;
}

/* ---- where they come from ---- */

#define next_in_high obj.timer                               /* frames until the next one */
#define next_in_low obj.v1
enum { ONLY_ONE = 1 };                                       /* obj.param; 0: two at a time */
enum { AFTER_ONE = 0xD172, WHEN_ALL_ARE_THERE = 0xD176 };    /* times, for each of the two */

/* Neither the skull nor the last of the bones is left. */
static bool serpent_is_gone(u8 slot)
{
    return (obj.kind[slot] | obj.kind[slot + TAIL_BONES]) == 0;
}

static void wait_for_next(u8 x, u16 times)
{
    set_pair(&next_in_high[x], &next_in_low[x], nth(times, obj.param[x]));
}

void bone_serpents_come(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if ((next_in_high[x] | next_in_low[x]) != 0) {
        add_pair(&next_in_high[x], &next_in_low[x], -1);
        return;
    }
    u8 serpent = FIRST_SERPENT;
    if (!serpent_is_gone(serpent)) {
        serpent = SECOND_SERPENT;
        if (obj.param[x] >= ONLY_ONE || !serpent_is_gone(serpent)) {
            wait_for_next(x, WHEN_ALL_ARE_THERE);
            return;
        }
    }
    object_clear(serpent);
    object_make(SERPENT, x, serpent);
    obj.param[serpent] = serpent == SECOND_SERPENT;          /* which list of speeds is its own */
    wait_for_next(x, AFTER_ONE);
}
