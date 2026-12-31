/* The skeletons of the burning town. They come through the village one after another, from the right, stooping. A wall
 * they jump over; near the hero they swipe with an arm, or jab an elbow back at one who is behind them. In the town
 * some break out through a window as the hero passes below it, and some stand with a barrel over their heads, pace up
 * and down, and throw it when the hero comes near or when they have waited long enough. A beaten one stands burning,
 * eight flames around it one after another. Also the barrel and the glass of the windows. */
#include "objects.h"

enum { SKELETON = 0x22, BARREL = 0x32, GLASS = 0x33 };       /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { DIES_OF_THE_ROSARY = 0x40 };                          /* obj.flags */
enum { ON_FLOOR = 1, AT_WALL = 2 };                          /* fall_to_floor, fall_and_probe */

/* ---- the skeleton ---- */

enum { JUMPS = 1, WALKS, STRIKES, BREAKS_IN, HAS_BARREL };   /* its states; 6: it dies */
enum { FALLS = 1 };                                          /* a step of JUMPS; 0: it crouches, 2: it straightens up */
enum { CROUCHING = 0xB37F };                                 /* animations: down and up again */
enum { WALK_LEFT = -0x0120 };

/* obj.param: 0 it walks; to 7F it has a barrel, and waits 16 times so many frames; from 80 on it is behind a window:
 * which one (bits 4 to 6), and how near the screen's left side it comes out (in 16 pixels) */
enum { BEHIND_WINDOW = 0x80 };
#define skeleton_frames obj.v2                               /* counts them all */
#define skeleton_way obj.v3                                  /* 1: right. Where the hero is, or where it paces to */
#define skeleton_flames obj.v4

static void animation_starts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* The village's: a new one every so often while the camera goes on to the right, three at a time. */
void skeletons_s1_come(u8 x)
{
    enum { FIRST = 0x30, END = 0x36 };                       /* slots, two for each */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
    } else {
        if ((s8)layers.moved_x[0] <= 0) return;
        if ((obj.timer[x] | obj.v1[x]) != 0) {
            add_pair(&obj.timer[x], &obj.v1[x], -1);
            return;
        }
    }
    u8 slot = FIRST;
    while ((obj.kind[slot] | obj.kind[slot + 1]) != 0) {
        slot += 2;
        if (slot >= END) return;
    }
    object_clear(slot);
    object_make(SKELETON, x, slot);
    random_next(NULL);
    set_pair(&obj.timer[x], &obj.v1[x], nth(0xB2DF, game.random & 3));
}

void skeleton_s1_works(u8 x)
{
    skeleton_frames[x]++;
    dies_when_beaten(x);
    /* 0 skeleton_s1_set_up, 1 skeleton_s1_jumps, 2 skeleton_s1_walks, 3 skeleton_s1_strikes, 4 skeleton_s1_breaks_in,
       5 skeleton_s1_has_barrel, 6 skeleton_s1_dies */
    run_nth(0xB2FF, obj.state[x], x);
}

void skeleton_s1_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.step[x] = FALLS;
    if (obj.param[x] == 0) return;
    obj.step[x] = 0;
    obj.state[x] = HAS_BARREL;
    if (!(obj.param[x] & BEHIND_WINDOW)) return;
    obj.side[x] = 0;
    obj.flags[x] &= ~DIES_OF_THE_ROSARY;
    obj.state[x] = BREAKS_IN;
}

/* Over a wall, or down where the floor ends; and how each of them appears. */
void skeleton_s1_jumps(u8 x)
{
    /* 0 skeleton_s1_crouches, 1 skeleton_s1_falls, 2 skeleton_s1_straightens */
    run_nth(0xB362, obj.step[x], x);
}

void skeleton_s1_crouches(u8 x)
{
    if (!animation_ended(x, CROUCHING)) return;
    animation_starts(x);
    obj.step[x]++;
}

void skeleton_s1_falls(u8 x)
{
    animate(x, 0xB3B8);
    if (!fall_and_probe(4, x, NULL)) return;
    set_speed_x(x, WALK_LEFT);
    animation_starts(x);
    obj.step[x]++;
}

void skeleton_s1_straightens(u8 x)
{
    if (SEEN_PAGE(x) == 0 && !animation_ended(x, CROUCHING)) return;
    animation_starts(x);
    obj.state[x]++;
    obj.step[x] = 0;
}

/* A step with each new picture. */
void skeleton_s1_walks(u8 x)
{
    u8 meets;

    if ((skeleton_frames[x] & 0x1F) == 0 && distance_x(x, NULL) < 0x24 && distance_y(x) < 0x1C) {
        skeleton_way[x] = way_to_hero(x) & 1;
        animation_starts(x);
        obj.state[x] = STRIKES;
        return;
    }
    if (!animate(x, 0xB45E)) return;
    if (fall_to_floor(4, x, &meets)) {
        set_speed_y(x, -0x0380);
        set_speed_x(x, -0x0100);
        obj.step[x] = 0;
    } else {
        if (meets & ON_FLOOR) return;
        set_speed_x(x, 0);
        obj.step[x] = FALLS;
    }
    animation_starts(x);
    obj.state[x] = JUMPS;
}

void skeleton_s1_strikes(u8 x)
{
    skeleton_s1_box_by_picture(x);
    /* the hero in front of it, or behind */
    if (!animation_ended(x, nth(0xB498, skeleton_way[x] ^ obj.left[x]))) return;
    skeleton_s1_box_as_usual(x);
    obj.state[x] = WALKS;
}

void skeleton_s1_box_by_picture(u8 x)
{
    enum { ARM_COMES = 0x0A, ARM_IS_OUT, ELBOW_IS_BACK = 0x0D };

    switch (obj.picture[x]) {
    case ARM_COMES:
    case ARM_IS_OUT:
        obj.box_x[x] = -8;
        obj.box_y[x] = 4;
        obj.box_w[x] = 0x14;
        obj.box_h[x] = 0x14;
        return;
    case ELBOW_IS_BACK:
        obj.box_x[x] = 9;
        obj.box_y[x] = 2;
        obj.box_w[x] = 0x0C;
        obj.box_h[x] = 0x17;
        return;
    }
    skeleton_s1_box_as_usual(x);
}

/* (box_y stays what the strike had) */
void skeleton_s1_box_as_usual(u8 x)
{
    obj.box_x[x] = 0;
    obj.box_w[x] = 0x0C;
    obj.box_h[x] = 0x18;
}

/* ---- it dies ---- */

void skeleton_s1_dies(u8 x)
{
    fall_and_probe(4, x, NULL);
    /* 0 skeleton_s1_is_beaten, 1 skeleton_s1_stands_still, 2 skeleton_s1_burns */
    run_nth(0xB50E, obj.step[x], x);
}

void skeleton_s1_is_beaten(u8 x)
{
    obj.side[x] = 0;
    animation_starts(x);
    obj.timer[x] = 4;
    obj.step[x]++;
}

void skeleton_s1_stands_still(u8 x)
{
    if (--obj.timer[x] == 0) obj.step[x]++;
}

/* It trembles, and then with each new picture there is a flame at the next place around it. */
void skeleton_s1_burns(u8 x)
{
    enum { GOES_TO_PIECES = 0x1D, KINDS = 0xB59D, PLACES = 0xB5A5 };
    bool ended;
    u8 flame;

    SET16(arg[0], 0xB57A);
    bool next_picture = animate_step(x, NULL, &ended);
    if (ended) {
        object_clear(x);
        return;
    }
    if (!next_picture || obj.picture[x] < GOES_TO_PIECES) return;
    if (!free_slot_from_30(&flame, NULL)) return;
    play_sound(0x15);
    object_make(rd(KINDS + skeleton_flames[x]), x, flame);
    u8 place = skeleton_flames[x] << 1;
    obj.speed_x[flame] = rd(PLACES + place);
    obj.speed_y[flame] = rd(PLACES + 1 + place);
    object_moves(flame);
    skeleton_flames[x]++;
}

/* ---- with a barrel ---- */

void skeleton_s1_has_barrel(u8 x)
{
    /* 0 skeleton_s1_gets_barrel, 1 skeleton_s1_waits_to_throw, 2 skeleton_s1_throws_barrel */
    run_nth(0xB5C7, obj.step[x], x);
}

void skeleton_s1_gets_barrel(u8 x)
{
    object_clear(x + 1);
    object_make(BARREL, x, x + 1);
    obj.step[x]++;
}

void skeleton_s1_waits_to_throw(u8 x)
{
    bool hero_is_near = distance_x(x, NULL) < 0x60 && distance_y(x) < 0x20;
    if (hero_is_near || ((skeleton_frames[x] & 0x0F) == 0 && --obj.param[x] == 0)) skeleton_s1_is_to_throw(x);
    else skeleton_s1_paces(x);
}

void skeleton_s1_is_to_throw(u8 x)
{
    animation_starts(x);
    obj.step[x]++;
}

void skeleton_s1_paces(u8 x)
{
    if (skeleton_frames[x] == 0) skeleton_way[x] ^= 1;
    if (!animate(x, 0xB62F)) return;
    set_speed_x(x, nth(0xB644, skeleton_way[x]));
    object_moves_x(x);
}

/* (the barrel leaves its hands with one of the pictures: barrel_is_held) */
void skeleton_s1_throws_barrel(u8 x)
{
    if (!animation_ended(x, 0xB66B)) return;
    set_speed_x(x, WALK_LEFT);
    skeleton_way[x] = 0;
    skeleton_s1_walks_on(x);
}

void skeleton_s1_walks_on(u8 x)
{
    obj.state[x] = WALKS;
    obj.step[x] = 0;
}

/* ---- the barrel, in the slot after the skeleton's: it bounces along until it is hit or meets a wall ---- */

enum { BARREL_IN_THE_AIR = 3, BARREL_BREAKS };               /* its states; 1: it is held, 2: it is thrown */
#define barrel_bounce obj.timer                              /* how many there have been */
#define barrel_breaks_for obj.v1

void barrel_works(u8 x)
{
    if (obj.state[x] < BARREL_BREAKS && (obj.traits[x] & DEAD)) {
        animation_starts(x);
        barrel_breaks_for[x] = 0x20;
        obj.state[x] = BARREL_BREAKS;
    }
    /* 0 object_set_up_only, 1 barrel_is_held, 2 barrel_is_thrown, 3 barrel_rolls, 4 barrel_breaks */
    run_nth(0xB760, obj.state[x], x);
}

void barrel_is_held(u8 x)
{
    enum { ARMS_FORWARD = 0x15 };                            /* the skeleton's picture */
    u8 skeleton = x - 1;

    if (obj.state[skeleton] != HAS_BARREL) {                 /* beaten before it could throw */
        obj.traits[x] |= DEAD;
        return;
    }
    copy_place_from(x, skeleton);
    if (obj.picture[skeleton] == ARMS_FORWARD) {
        obj.speed_x[x] = -10;
        obj.speed_y[x] = -36;
        obj.state[x]++;
    } else {
        obj.speed_x[x] = 12;
        obj.speed_y[x] = -28;
    }
    object_moves(x);
    obj.speed_x[x] = 0;
    obj.speed_y[x] = 0;
}

void barrel_is_thrown(u8 x)
{
    set_speed_x(x, -0x0180);
    set_speed_y(x, -0x0380);
    obj.state[x]++;
}

void barrel_rolls(u8 x)
{
    animate(x, 0xB819);
    barrel_bounces(x);
}

/* Lower each time, and from the sixth on it only rolls. */
void barrel_bounces(u8 x)
{
    enum { SPEEDS = 0xB83A, LAST = 5 };                      /* across and up, for each */
    u8 meets;

    bool lands = fall_and_probe(6, x, &meets);
    if (meets & AT_WALL) {
        obj.traits[x] |= DEAD;
        return;
    }
    if (!lands) return;
    u8 speeds = barrel_bounce[x] << 2;
    set_speed_x(x, rd16(SPEEDS + speeds));
    set_speed_y(x, rd16(SPEEDS + 2 + speeds));
    if (barrel_bounce[x] >= LAST) return;
    if (barrel_bounce[x] == 0) play_sound(0x2C);
    barrel_bounce[x]++;
}

void barrel_breaks(u8 x)
{
    obj.side[x] = 0;
    animate(x, 0xB86C);
    if (--barrel_breaks_for[x] != 0) barrel_bounces(x);
    else object_clear(x);
}

/* ---- out through a window ---- */

void skeleton_s1_breaks_in(u8 x)
{
    /* 0 window_s1_is_drawn, 1 skeleton_s1_waits_outside, 2 skeleton_s1_lands */
    run_nth(0xB68A, obj.step[x], x);
}

static u8 window_whole(u8 x)                                 /* its picture; the one after it: broken */
{
    return obj.param[x] >> 4 & 7;
}

/* (the skeleton blaze's too) */
void window_s1_is_drawn(u8 x)
{
    draw_picture(window_whole(x), 0);
    obj.step[x]++;
}

void skeleton_s1_waits_outside(u8 x)
{
    enum { IN_THE_WINDOW = 0x0E };                           /* its picture */

    if (SEEN_PAGE(x) != 0) return;
    if (SEEN_LOW(x) >> 4 >= (obj.param[x] & 0x0F)) return;
    draw_picture(window_whole(x) + 1, 0);
    object_clear(x + 1);                                     /* the fire that was seen in it (town_fires.c) */
    window_s1_glass_flies(x);
    mark_gone(x);
    play_sound(0x81);
    obj.side[x] = 2;
    obj.flags[x] |= DIES_OF_THE_ROSARY;
    obj.picture[x] = IN_THE_WINDOW;
    obj.step[x]++;
}

/* Down to the street, and from there toward the hero. */
void skeleton_s1_lands(u8 x)
{
    if (!fall_and_probe(4, x, NULL)) return;
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_x(x, nth(0xB3BF, obj.left[x]));
    skeleton_way[x] = 0;
    skeleton_s1_walks_on(x);
}

/* ---- the glass ---- */

#define glass_piece obj.timer

void window_s1_glass_flies(u8 x)
{
    u8 glass;

    for (int piece = 0; piece < 4; piece++) {
        if (!free_slot_from_30(&glass, NULL)) return;
        object_make(GLASS, x, glass);
        glass_piece[glass] = piece;
    }
}

void window_s1_glass_works(u8 x)
{
    enum { ANIMATIONS = 0xB14D, SPEEDS = 0xB125 };           /* for each piece */

    if (obj.state[x] != 0) {
        animate(x, nth(ANIMATIONS, glass_piece[x]));
        falls_freely(x);
        return;
    }
    object_set_up(x, NULL);
    u8 speeds = glass_piece[x] << 2;
    set_speed_x(x, rd16(SPEEDS + speeds));
    set_speed_y(x, rd16(SPEEDS + 2 + speeds));
}
