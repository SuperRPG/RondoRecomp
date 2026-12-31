/* The scenery of stage 5' that is an object: the rafts on the water of the docks and the ruins, the rollers over the
 * gaps in the floor, the water and where it ends, the wall that passes behind at half the speed, and the ways on. */
#include "objects.h"
#include "../hero/hero.h"

/* ---- the rafts ---- */

/* One goes to and fro on the water, slows down and turns when its time is over, and dips when the hero lands on it. */
#define raft_hero_on obj.timer
#define raft_floats_at obj.v1                                /* its height */
#define raft_goes_right obj.v2
#define raft_turns_in obj.v3                                 /* frames, with the next one */
#define raft_turns_in_low obj.v4
#define raft_lets_go_for obj.v5                              /* so many frames after they left it the hero can't land */
#define raft_starts_page obj.v6                              /* where it starts in the room */
#define raft_starts_at obj.v7

enum { MOVES_ITSELF = 1 };                                   /* obj.flags: it doesn't scroll like the others */
enum { FIRST_TIMES = 0xB112, TIMES = 0xB122 };               /* how long until it turns, by obj.param */

static u16 frames_until_turn(u8 x)
{
    return raft_turns_in[x] << 8 | raft_turns_in_low[x];
}

static void turns_in(u8 x, u16 frames)
{
    set_pair(&raft_turns_in[x], &raft_turns_in_low[x], frames);
}

void raft_s5x_works(u8 x)
{
    raft_s5x_comes_up(x);
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        set_speed_x(x, -0x00A0);
        u16 at = AT_X(x) + (layers.x_page[0] << 8 | layers.x[0]);
        set_pair(&raft_starts_page[x], &raft_starts_at[x], at);
        raft_floats_at[x] = obj.y[x];
        turns_in(x, nth(FIRST_TIMES, obj.param[x]));
        return;
    }
    raft_s5x_corrects_place(x);
    raft_s5x_carries_hero(x);
    raft_s5x_takes_speed(x);
    raft_s5x_goes_to_and_fro(x);
    if (!raft_s5x_is_far_out(x)) return;
    raft_s5x_takes_speed(x);                                 /* out of sight it goes twice as fast */
    raft_s5x_goes_to_and_fro(x);
}

/* Once in each round it is where it started, and is put there to the pixel. */
void raft_s5x_corrects_place(u8 x)
{
    if (raft_goes_right[x] != 0 || frames_until_turn(x) != nth(FIRST_TIMES, obj.param[x])) return;
    u16 at = raft_starts_page[x] << 8 | raft_starts_at[x];
    set_x(x, at - (layers.x_page[0] << 8 | layers.x[0]));
}

/* More than 32 pixels outside the screen. */
bool raft_s5x_is_far_out(u8 x)
{
    u8 page = SEEN_PAGE(x);
    if (page == 0) return false;
    if ((s8)page < 0) return page != 0xFF || SEEN_LOW(x) < 0xE0;
    return page != 1 || SEEN_LOW(x) >= 0x20;
}

void raft_s5x_goes_to_and_fro(u8 x)
{
    object_moves_x(x);
    turns_in(x, frames_until_turn(x) - 1);
    if (frames_until_turn(x) != 0) return;
    raft_goes_right[x] ^= 1;
    turns_in(x, nth(TIMES, obj.param[x]));
}

/* Up to the speed for its way, a little more in each frame. */
void raft_s5x_takes_speed(u8 x)
{
    enum { SPEEDS = 0xB1CC, GAINS = 0xB1D0 };
    u8 way = raft_goes_right[x];

    if ((obj.speed_x[x] << 8 | obj.speed_x_part[x]) == nth(SPEEDS, way)) return;
    add_speed_x(x, nth(GAINS, way));
}

void raft_s5x_comes_up(u8 x)
{
    if (obj.y[x] <= raft_floats_at[x]) {
        obj.y[x] = raft_floats_at[x];
        set_speed_y(x, 0);
        return;
    }
    object_moves_y(x);
    add_speed_y(x, -0x0030);
}

void raft_s5x_carries_hero(u8 x)
{
    if ((hero.ground[0] | hero.ground[1] | hero.ground[2]) & 1) {
        raft_lets_go_for[x] = 0;                             /* the hero stands on the ground */
    } else if (!raft_hero_on[x] && raft_lets_go_for[x] != 0) {
        raft_lets_go_for[x]--;
        return;
    } else {
        SET16(tmp[8], 0x1D18);
        if (hero_lands_on(x)) {
            if (!raft_hero_on[x]) {
                obj.flags[x] |= MOVES_ITSELF;
                set_speed_y(x, 0x01C0);
                obj.y[x]++;
                raft_hero_on[x]++;
                raft_lets_go_for[x] = 0x10;
            }
            raft_s5x_moves_with_layer(x);
            game.hero_flags |= CARRIED_ACROSS | CARRIED_DOWN;
            game.carried_x_part = obj.speed_x_part[x];
            game.carried_x = obj.speed_x[x];
            return;
        }
    }
    obj.flags[x] &= ~MOVES_ITSELF;
    raft_hero_on[x] = 0;
}

/* To the 256th of a pixel, so that the hero doesn't tremble on it (moves_with_layer_exactly also goes up and down). */
void raft_s5x_moves_with_layer(u8 x)
{
    u8 layer = obj.layer[x] & 0x7F;
    s16 moved = (layers.x[layer] << 8 | layers.x_part[layer])
              - (layers.shown_x[layer] << 8 | layers.shown_x_part[layer]);
    layers.moved_y_part[layer] = layers.y_part[layer] - layers.shown_y_part[layer];

    int at = (obj.x_page[x] << 16 | obj.x[x] << 8 | obj.x_part[x]) - moved;
    obj.x_part[x] = at;
    set_x(x, at >> 8);
}

/* ---- the rollers, which turn over under the hero (stage 3 has them too: chapel.c) ---- */

#define roller_turns_right obj.v1

static bool hero_stands_on_roller(u8 x)
{
    SET16(tmp[8], 0x1A1C);
    bool stands = hero_lands_on(x);
    game.hero_flags &= ~(OBJECT_RIGHT | OBJECT_LEFT);        /* from the side it doesn't push them */
    return stands;
}

void roller_s5x_works(u8 x)
{
    /* 0 object_set_up, 1 roller_s5x_waits, 2 roller_s5x_gives_way, 3 roller_turns_over */
    run_nth(0xB2F8, obj.state[x], x);
}

void roller_s5x_waits(u8 x)
{
    obj.palette[x] = 0x83;
    if (!hero_stands_on_roller(x) || obj.speed_y[HERO] == 0) return;
    roller_turns_right[x] = way_to_hero(x) & 1;
    obj.timer[x] = 5;
    obj.state[x]++;
}

/* The hero has these few frames to jump off. */
void roller_s5x_gives_way(u8 x)
{
    hero_stands_on_roller(x);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

/* ---- the rest ---- */

/* The colors of what is under water, and the water's surface, are done by a screen split (split_deep_river), as long
 * as there is any water to be seen. */
void split_until_dry_land(u8 x)
{
    enum { DEEP_RIVER = 0x1D, LAND_BEGINS = 0x03A0 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    u16 view_at = layers.x_page[0] << 8 | layers.x[0];
    game.raster = view_at < LAND_BEGINS ? DEEP_RIVER : 0;
}

/* The wall behind goes half as fast as the ground: eight copies of the same tiles, each a pixel further. */
void back_wall_follows(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    tiles_copy((layers.x[0] >> 1) & 7, 4);
}

/* In the two brick halls: other shapes for the tiles, which say where one can stand (level/shapes.c). */
void brick_halls_get_shapes(u8 x)
{
    enum { SHAPES = 0x7D00, SHAPES_HERE = 0xB3DC };          /* the first 16 are which page has which, and stay */

    for (int n = 0x10; n < 0x0100; n++) wr(SHAPES + n, rd(SHAPES_HERE + n));
    object_clear(x);
}

/* Where the hero goes out to the next part. */
void ruins_exit_works(u8 x)
{
    enum { STAYS_IN_PART = 0, STAYS_IN_PART_TOO = 2, BRICK_HALLS = 3 };        /* obj.param; game.part */
    enum { EXIT_DONE = 0x80, THROUGH_A_DOOR = 3 };           /* game.exit, game.leaving */
    enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 3 };         /* obj.hit_by: with the body, no weapon */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_w[x] = 0x0C;
        return;
    }
    if (!((game.doors_locked ^ 1) & hero.goes_out)) return;
    if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    if (obj.param[x] != STAYS_IN_PART && obj.param[x] != STAYS_IN_PART_TOO) game.part = BRICK_HALLS;
    game.exit = EXIT_DONE;
    game.leaving = THROUGH_A_DOOR;
}
