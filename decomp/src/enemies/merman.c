/* The merman: it swims about under water, leaps out high onto the ground, walks towards the hero, spits fire, or
 * throws itself forward on its belly; after a time it leaps back into the water. Three stages have it (2, 4', 5');
 * this is what they share. */
#include "objects.h"

/* its states; 6: it spits fire, 8: it leaps back */
enum { MERMAN_IN_THE_AIR = 3, MERMAN_WALKS = 5, MERMAN_LEAVES = 8, MERMAN_DIES };
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { ON_FLOOR = 1 };                                       /* probe_level, fall_to_floor */

#define merman_stays_high obj.v2                             /* for so many frames of walking it stays on the ground */
#define merman_stays_low obj.v3                              /* (in the water: frames until it may leap out) */
#define merman_sways obj.v6                                  /* the angle of its swaying under water */
#define merman_hops obj.v7

void merman_walks_so_long(u8 x)
{
    if (obj.state[x] != MERMAN_WALKS) return;
    add_pair(&merman_stays_high[x], &merman_stays_low[x], -1);
    if ((merman_stays_high[x] | merman_stays_low[x]) == 0) obj.state[x] = MERMAN_LEAVES;
}

void merman_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= MERMAN_DIES) return;
    obj.side[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.sheet[x] = 3;
    obj.picture[x] = 0;
    set_speed_y(x, -0x0102);
    obj.state[x] = MERMAN_DIES;
}

/* ---- in the water ---- */

void merman_set_up(u8 x, u16 table)
{
    enum { PLACES = 0x2A };                                  /* in the same table */

    object_set_up(x, NULL);
    obj.palette[x] = 0x8F;
    merman_put_anywhere(x, table + PLACES);
    random_next(NULL);
    merman_sways[x] = game.random;
    random_next(NULL);
    merman_stays_low[x] = rd(table + (game.random & 3));
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_y(x, -0x00C0);
}

/* One of eight places across the screen, a little ahead when the camera moves, and one of four depths. */
void merman_put_anywhere(u8 x, u16 places)
{
    enum { DEPTHS = 8, AHEAD = 0x2B };

    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    random_next(NULL);
    obj.x[x] = rd(places + (game.random & 7));
    drifts_with_camera(x, places + AHEAD);
    random_next(NULL);
    obj.y[x] = rd(places + DEPTHS + (game.random & 3));
}

/* Up until it can be seen, swaying from side to side. */
void merman_swims_up(u8 x)
{
    SET16(tmp[0], 0x00A0);
    cosine_times(merman_sways[x]);
    set_speed_x(x, PTR(arg[4]));
    object_moves_x(x);
    merman_sways[x]++;
    object_moves(x);
    if (obj.y_page[x] == 0 && obj.y[x] < 0xE0) obj.state[x]++;
}

/* ---- on the ground ---- */

/* Past an edge: it falls. */
void merman_leaves_floor(u8 x)
{
    arg[4] = 8;
    probe_level(0x2B, x);
    if (arg[3] & ON_FLOOR) return;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.state[x] = MERMAN_IN_THE_AIR;
}

void merman_speed_by_side(u8 x, u16 speeds)
{
    set_speed_x(x, nth(speeds, obj.left[x]));
}

/* On its belly: it bounces twice, slides until it has lost its speed or is at a wall, and jumps up again. */
void merman_slides(u8 x, u16 table)
{
    enum { HOPS = 0x68, BRAKES = 0xCE };                     /* in the same table */
    u8 meets;

    if (obj.step[x] == 0) {
        if (!fall_and_probe(0x0A, x, NULL)) return;
        merman_speed_by_side(x, table);
        if (merman_hops[x] >= 2) {
            obj.step[x]++;
            return;
        }
        set_speed_y(x, nth(table + HOPS, merman_hops[x]));
        merman_hops[x]++;
        return;
    }
    add_speed_x(x, nth(table + BRAKES, obj.left[x]));
    if ((obj.speed_x[x] | obj.speed_x_part[x]) != 0 && !fall_to_floor(0x0A, x, &meets)) {
        if (meets & ON_FLOOR) return;
        set_speed_x(x, 0);
        set_speed_y(x, 0);
        obj.state[x] = MERMAN_IN_THE_AIR;
        obj.step[x] = 0;
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, -0x0300);
    obj.box_w[x] = 0x0C;
    obj.box_h[x] = 0x10;
    obj.state[x] = MERMAN_IN_THE_AIR;
}
