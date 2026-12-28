/* The bridge and the river of stage 2', without who lives there: stones and pieces of the bridge that fall under
 * the hero, the raft, the water, the light that goes from day to dusk to night, and the ways out. */
#include "../system/system.h"

enum { FLOOR_PIECE = 0x37 };                                 /* a kind */
enum { SCENERY_SHEET = 6 };                                  /* obj.sheet */
enum { THROUGH_A_DOOR = 3 };                                 /* game.leaving */
enum { EXIT_DONE = 0x80 };                                   /* game.exit */

/* a stone, and a weak place of the bridge */
#define which_stone obj.param                                /* 0 to 6, from the left */
#define stone_holds_for obj.timer                            /* frames */
#define weak_floor_pictures obj.param                        /* of the background: the first (the hole) of its five */
#define floor_whole obj.timer                                /* 4: all of it, 0: nothing */
#define floor_next_in obj.v1                                 /* frames */
#define which_piece obj.param                                /* 0 to 5 */
/* the raft */
#define hero_on_raft obj.timer
#define raft_was_at obj.v1                                   /* nobody asks */

/* The tile at the place the video chip reads at, but for its color; the chip goes on to the next. */
static u8 tile_there(void)
{
    u8 low = io_rd(0x0002);
    io_read(0x0003);
    return low;
}

static void read_tiles_from(u16 at)
{
    vdc_select_read();
    chip_put(at);
    vdc_select_data();
}

/* 1 and 2: the hero's body. */
static bool hero_touches(u8 x)
{
    return obj.hit_by[x] == 1 || obj.hit_by[x] == 2;
}

/* ---- what falls when it is stepped on ---- */

/* Seven stones in a row. They are drawn into the background, over what the level's map has there: again and
 * again, until the map has been drawn for good. Stepped on, a stone holds for half a second. */
void loose_stone_works(u8 x)
{
    enum { FIRST = 0x0331 };                                 /* where the row is in the background, two tiles a stone */
    enum { OF_THE_MAP = 0x4D };                              /* a tile */
    enum { STONES = 0x0F, GAPS = 0x16 };                     /* the first of their pictures */
    enum { LIES = 1, SHAKES };                               /* states */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        loose_stone_draws(STONES, x);
        return;
    }
    if (obj.state[x] == LIES) {
        read_tiles_from((FIRST & 0xFF00) | (u8)(FIRST + 2 * which_stone[x]));
        if (tile_there() == OF_THE_MAP || tile_there() == OF_THE_MAP) {
            loose_stone_draws(STONES, x);
            return;
        }
        if (!hero_touches(x)) return;
        obj.picture[x] = rd(0xAF3E + which_stone[x]);        /* from now on it is seen itself */
        stone_holds_for[x] = 0x20;
        obj.state[x]++;
        return;
    }
    if (obj.state[x] == SHAKES) {
        if (--stone_holds_for[x] != 0) return;
        loose_stone_draws(GAPS, x);
        obj.state[x]++;
    }
    falls_under_hero(x);
}

void loose_stone_draws(u8 pictures, u8 x)
{
    draw_picture(pictures + which_stone[x], 0);
}

/* A cracked place in the bridge. As soon as it is well in the picture it breaks, a little every 16 frames, and then
 * falls down in six pieces. */
void weak_floor_works(u8 x)
{
    enum { WAITS = 1, BREAKS };                              /* states */
    enum { OURS_END = 0x15 };                                /* the tiles below it are of these pictures */
    enum { WHOLE = 4, PIECES = 6 };
    u8 piece;

    if (obj.state[x] == WAITS) {
        read_tiles_from(rd16(0xB19F + ((weak_floor_pictures[x] >> 1) & 6)));
        if (tile_there() < OURS_END) {
            if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= 0xE0) return;
            floor_next_in[x] = 0x10;
            obj.state[x]++;
            return;
        }
    }
    if (obj.state[x] <= WAITS) {                             /* the map has been drawn over it, or it is new */
        if (obj.state[x] == 0) object_set_up(x, NULL);
        floor_whole[x] = WHOLE;
        draw_picture(weak_floor_pictures[x] + WHOLE, 0);
        return;
    }
    if (obj.state[x] != BREAKS) {
        draw_picture(weak_floor_pictures[x], 0);
        object_clear(x);
        return;
    }
    if (--floor_next_in[x] != 0) return;
    if (--floor_whole[x] != 0) {
        draw_picture(weak_floor_pictures[x] + floor_whole[x], 0);
        play_sound(0x91);
        floor_next_in[x] = 0x10;
        return;
    }
    play_sound(0x91);
    for (int n = PIECES - 1; n >= 0 && free_slot_from_30(&piece, NULL); n--) {
        object_make(FLOOR_PIECE, x, piece);
        which_piece[piece] = n;
    }
    obj.state[x]++;
    mark_gone(x);
}

void weak_floor_piece_works(u8 x)
{
    if (obj.state[x] != 0) {
        falls_under_hero(x);
        return;
    }
    object_set_up(x, NULL);
    u8 n = which_piece[x];
    obj.sheet[x] = SCENERY_SHEET;
    obj.picture[x] = 0x14 + n;
    add_x(x, rd(0xB208 + n) - 0x0100);
    add_y(x, rd(0xB20E + n));
    obj.speed_y_part[x] = rd(0xB214 + n);
}

/* The hero can still stand on it. */
void falls_under_hero(u8 x)
{
    SET16(tmp[8], 0x1D0C);
    hero_lands_on(x);
    add_speed_y(x, 0x0014);
    object_moves(x);
    if (obj.y_page[x] != 0) object_clear(x);
}

/* ---- on the river ---- */

void raft_works(u8 x)
{
    enum { FLOATS_AT = 0xA0 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = SCENERY_SHEET;
        obj.picture[x] = 0x1B;
        raft_was_at[x] = obj.y[x];
        return;
    }
    floats_up_to(FLOATS_AT, x);
    SET16(tmp[8], 0x1D18);
    if (!hero_lands_on(x)) {
        hero_on_raft[x] = 0;
        return;
    }
    if (!hero_on_raft[x] && obj.y[x] == FLOATS_AT) set_speed_y(x, 0x01C0);       /* it dips */
    hero_on_raft[x] = 1;
}

/* The water under the bridge: its tiles are drawn anew in every frame, moved as the second layer is, so that it goes by
 * at that one's speed though it is part of the first.
 * gives tmp[2] */
void aqueduct_water_flows(u8 x)
{
    if (obj.state[x] == 0) {
        if (obj.param[x] == 0) tiles_copy(0, 5);
        object_set_up(x, NULL);
    }
    u16 at = (layers.x[1] << 8 | layers.x_part[1]) - (layers.speed_x[1] << 8 | layers.speed_x_part[1]);
    aqueduct_water_shifts((((at + 0x80) >> 8) + 8) & 0x1F);
}

/* `by`: 0 to 31 dots. There is a set of twelve tiles for each of eight shifts, in three rows of four; the rest is
 * done by turning the rows round. Only half of a tile is copied, two bits of the color.
 * gives tmp[2] */
void aqueduct_water_shifts(u8 by)
{
    enum { TILES = 12, IN_A_ROW = 4, WORDS = 8 };
    enum { SETS = 0xB2D5, WATER = 0xB2BD };                  /* where they are in video RAM, and where they go */
    u16 set = nth(SETS, by & 7);

    for (u8 n = 0; n < TILES; n++) {
        u8 turned = (n & ~(IN_A_ROW - 1)) | ((n + (by >> 3)) & (IN_A_ROW - 1));
        vdc_step_1();
        vdc_select_read();
        chip_put(rd16(set + 2 * n));
        vdc_select_write();
        chip_put(nth(WATER, turned));
        vdc_select_data();
        for (int word = 0; word < WORDS; word++) {
            io_wr(0x0002, io_rd(0x0002));
            io_wr(0x0003, io_rd(0x0003));
        }
    }
    tmp[2] = TILES;                                          /* its count: who works next may read it */
}

/* ---- the rest of the scenery ---- */

/* The colors go on to dusk, or to night, the first time the hero comes by. `obj.param`: the slot of colors for it. */
void evening_falls(u8 x)
{
    object_set_up(x, NULL);
    colors_animate(0x88, obj.param[x]);
    mark_gone(x);
    object_clear(x);
}

/* A tall wall that the hero can't walk through. */
void stone_wall_blocks(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = SCENERY_SHEET;
        obj.picture[x] = 0x25;
    }
    SET16(tmp[8], 0x4014);
    hero_lands_on(x);
}

/* A picture that stays where it is on the screen. (Nothing of it could be made out in the rooms that have it.) */
void still_picture_shown(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    obj.picture[x] = 0x1A;
}

/* ---- the ways out ---- */

/* On to the next part of the stage, where the hero touches it. `obj.param`: which way out it is. */
void part_exit_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (!((game.doors_locked ^ 1) & hero.goes_out) || !hero_touches(x)) return;
    game.exit = obj.param[x] | EXIT_DONE;
    game.leaving = THROUGH_A_DOOR;
}

/* The same, however the hero comes there. */
void part_exit_always_open(u8 x)
{
    hero.goes_out = 1;
    part_exit_works(x);
}

/* And to another room (level/room_change.c). */
void exit_always_open(u8 x)
{
    hero.goes_out = 1;
    exit_works(x);
}
