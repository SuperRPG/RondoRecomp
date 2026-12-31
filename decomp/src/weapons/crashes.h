/* What the item crashes and the weapons that fly in circles share, besides weapons.h. */
#pragma once

#include "weapons.h"

/* more of what a weapon is to what it hits: the bible, the rains, most of the crashes, the strongest of them */
enum { AS_BIBLE = 0x0A, AS_RAIN, AS_CRASH = 0x0D, AS_STRONG_CRASH };

/* hero.crash_sign: what the phoenix or the tiger and Maria tell each other (hero/maria_crash.c has her part) */
enum { HERE_I_AM = 1, SHE_IS_ON = 2 };
/* her pictures as she calls: what she has in her hand goes up with it */
enum { MARIA_LIFTS_HAND = 0x50, MARIA_HAND_UP, MARIA_HAS_CALLED };

#define course obj.timer                                     /* the angle it flies at, */
#define pace obj.v3                                          /* and how fast: pixels, */
#define pace_part obj.v2                                     /* 256ths */
#define set_pace(x, v) set_pair(&pace[x], &pace_part[x], v)
#define add_pace(x, v) add_pair(&pace[x], &pace_part[x], v)
#define set_pull(x, v) set_pair(&weapon_pull[x], &weapon_pull_part[x], v)

static inline void strikes_as(u8 x, u8 what)
{
    obj.side[x] = 1;
    obj.weapon[x] = what;
}
/* half of its width and height; and where its middle is, from its place */
static inline void set_box(u8 x, u8 w, u8 h)
{
    obj.box_w[x] = w;
    obj.box_h[x] = h;
}
static inline void set_box_middle(u8 x, s8 across, s8 down)
{
    obj.box_x[x] = across;
    obj.box_y[x] = down;
}
/* so far from the hero, on the side the weapon faces */
static inline void put_at_hero(u8 x, s8 across, s8 down)
{
    tmp[4] = across;
    tmp[6] = down;
    weapon_from_hero(x);
}
static inline void set_speed_at(u8 x, u8 angle, u16 speed)
{
    SET16(tmp[0], speed);
    set_speed_by_angle(angle, x);
}
static inline void set_speed_on_course(u8 x)
{
    set_speed_at(x, course[x], pace[x] << 8 | pace_part[x]);
}
/* the angle from it to a place on the screen */
static inline u8 angle_to_place(u8 x, int to_x, int to_y)
{
    SET16(tmp[0], to_x - AT_X(x));
    SET16(tmp[2], to_y - AT_Y(x));
    return angle_of_way();
}

/* what the slot at work does in its state, by a table of routines; gives back the slot, as many of them do */
static inline u8 run_state(u16 table)
{
    call_at(nth(table, obj.state[game.self]));
    return game.self;
}

/* beside the screen, and more than so many pixels past its edge */
static inline bool outside_by(u8 x, u8 margin)
{
    return SEEN_PAGE(x) != 0 && SEEN_LOW(x) >= margin && SEEN_LOW(x) < 0x100 - margin;
}
/* more than so many pixels past the side of the screen it goes to */
static inline bool gone_past(u8 x, bool to_the_left, u8 margin)
{
    return SEEN_PAGE(x) != 0 && (to_the_left ? SEEN_LOW(x) < 0x100 - margin : SEEN_LOW(x) >= margin);
}
