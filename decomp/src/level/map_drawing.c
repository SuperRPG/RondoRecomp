/* The rest of the map's drawing (map_columns.c has the columns, and how an area's map is made): the rows that come in
 * when the camera goes up or down, the whole map at the start of a room, and the two other copies of all this: the
 * code is on the disc again for stage 6 and for the end of stage 5, with its tables at other addresses. */
#include "backgrounds.h"

typedef struct {
    u16 signs;                                               /* for layer_moves_x and layer_moves_y */
    u16 edges;                                               /* how far outside the screen is drawn (column_place) */
    u16 scenery;                                             /* how many squares high it is, by game.raster */
    void (*picture_squares)(u8 picture);
    void (*column_draws)(u8 layer, u8 left);
} Map;

/* in most areas: each has its own there */
static void area_picture_squares(u8 picture)
{
    call_at_a(0xA80F, picture);
}
static const Map MAIN = { 0xA727, 0xA77E, 0xA994, area_picture_squares, column_draws };
static const Map STAGE6 = { 0xAAB0, 0xAB07, 0xAD1D, stage6_picture_squares, column_draws_s6 };
static const Map STAGE5_END = { 0xAAB7, 0xAB0E, 0xAD24, stage5_end_picture_squares, column_draws_s5_end };

enum { FROM_TWO_BEFORE = 0x80 };                              /* in layers.squares: from two squares before the edge */

static int two_before(const Map *map)
{
    return rd(map->edges + 5) << 8 | rd(map->edges + 3);
}

/* ---- a square ---- */

/* The pictures of the end of stage 5: eleven. */
void stage5_end_picture_squares(u8 a)
{
    enum { PICTURES = 11, PICTURE_SQUARES = 0xAD7C };
    SET16(tmp[4], PICTURE_SQUARES + a * 64);
    SET16(tmp[0xC], PICTURE_SQUARES + PICTURES * 64 + a * 8);
}

/* Is that square of the picture, 0 to 63, one of the second 256?
 * takes tmp[0xC], tmp[0xD] */
bool square_is_second(u8 y)
{
    return rd(PTR(tmp[0xC]) + (y >> 3 & 7)) >> (y & 7) & 1;
}

/* The square at tmp[2] across and tmp[6] down in the level: which of its picture's 64 it is, and whether it is of the
 * second 256; and where it goes in the video chip's map, which is 512 pixels wide and high.
 * takes tmp[2], tmp[3], tmp[6], tmp[7]; gives tmp[0], tmp[1], tmp[4], tmp[5], tmp[0xC], tmp[0xD], arg[0], arg[1] */
static bool square_find_in(const Map *map, u8 *r_y)
{
    arg[0] = PTR(tmp[2]) >> 3 & 0x3C;
    arg[1] = PTR(tmp[6]) >> 5 & 0x0F;
    tmp[0] = tmp[3];
    map->picture_squares(screen_at(tmp[7]));
    tmp[0] = tmp[2] >> 5;
    u8 square = (tmp[6] >> 2 & 0x38) | tmp[0];
    if (r_y) *r_y = square;
    return square_is_second(square);
}

bool square_find(bool c, u8 *r_y)
{
    return square_find_in(&MAIN, r_y);
}

bool square_find_s6(bool c, u8 *r_y)
{
    return square_find_in(&STAGE6, r_y);
}

bool square_find_s5_end(bool c, u8 *r_y)
{
    return square_find_in(&STAGE5_END, r_y);
}

/* ---- a new row ---- */

/* Where in the level it is: above the screen (y: 1) or below it.
 * gives tmp[6], tmp[7] */
bool row_place(u8 x, u8 y, u16 table1)
{
    u8 distance = rd(table1 + (layers.draws_near ? 0 : 2) + y), pages = rd(table1 + 4 + y);
    int place = (layers.y_page[x] << 8 | layers.y[x]) + (pages << 8 | distance);
    SET16(tmp[6], place & 0x0FFF);
    return place >> 16;
}

/* When the layer has come into another 32 pixels, by the way it goes. How many squares are drawn is always layer 0's.
 * gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
static void row_if_due_in(const Map *map, u8 layer, u8 up)
{
    u8 now = layers.y[layer], before = layers.shown_y[layer], square;
    if (up == 0) {
        now--;
        before--;
        tmp[9] = before;
    }
    if (((now ^ before) & 32) == 0) return;
    tmp[8] = layers.squares[0] & 0x7F;
    row_place(layer, up, map->edges);
    int across = layers.x_page[layer] << 8 | layers.x[layer];
    if (layers.squares[0] & FROM_TWO_BEFORE) across = across + two_before(map) & 0x0FFF;
    SET16(tmp[2], across);
    bool second = square_find_in(map, &square);
    for (;;) {
        u8 column = arg[0], row = arg[1];
        map_draws_square(rd(PTR(tmp[4]) + square), second);
        arg[0] = column + 4 & 0x3F;
        arg[1] = row;
        if (--tmp[8] == 0) return;
        square++;
        if ((square & 7) == 0) {                              /* on in the picture to the right */
            tmp[3] = tmp[3] + 1 & 0x0F;
            tmp[0] = tmp[3];
            map->picture_squares(screen_at(tmp[7]));
            square = tmp[6] >> 2 & 0x38;
        }
        second = square_is_second(square);
    }
}

void row_if_due(u8 x, u8 y)
{
    row_if_due_in(&MAIN, x, y);
}

void row_if_due_s6(u8 x, u8 y)
{
    row_if_due_in(&STAGE6, x, y);
}

void row_if_due_s5_end(u8 x, u8 y)
{
    row_if_due_in(&STAGE5_END, x, y);
}

/* ---- a new column: the copies of what is in map_columns.c ---- */

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
static void column_if_due_in(const Map *map, u8 layer, u8 left)
{
    u8 now = layers.x[layer], before = layers.shown_x[layer];
    if (left == 0) {
        now--;
        before--;
        tmp[9] = before;
    }
    if (((now ^ before) & 32) != 0) map->column_draws(layer, left);
}

void column_if_due_s6(u8 x, u8 y)
{
    column_if_due_in(&STAGE6, x, y);
}

void column_if_due_s5_end(u8 x, u8 y)
{
    column_if_due_in(&STAGE5_END, x, y);
}

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[0xC], arg[7] */
static void column_draws_in(const Map *map, u8 layer, u8 left)
{
    u8 square;
    tmp[8] = layers.squares[layer] & 0x7F;
    column_place(layer, left, map->edges);
    int height = layers.y_page[layer] << 8 | layers.y[layer];
    if (layers.squares[layer] & FROM_TWO_BEFORE) height = height + two_before(map) & 0x0FFF;
    SET16(tmp[6], height);
    bool second = square_find_in(map, &square);
    map_draws_square(rd(PTR(tmp[4]) + square), second);
    while (--tmp[8] != 0) {
        square += 8;
        if (square >= 64) {                                   /* on in the picture below */
            tmp[7] = tmp[7] + 1 & 0x0F;
            tmp[0] = tmp[3];
            map->picture_squares(screen_at(tmp[7]));
            square = tmp[2] >> 5;
        }
        map_draws_square(rd(PTR(tmp[4]) + square), square_is_second(square));
    }
}

void column_draws_s6(u8 x, u8 y)
{
    column_draws_in(&STAGE6, x, y);
}

void column_draws_s5_end(u8 x, u8 y)
{
    column_draws_in(&STAGE5_END, x, y);
}

/* ---- the level scrolls: the copies again ---- */

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
static void scrolls_across(const Map *map)
{
    u8 left = layer_moves_x(0, map->signs);
    layers.screen = layer_picture(0);
    column_if_due_in(map, 0, left);
}

static void scrolls_down(const Map *map)
{
    u8 up = layer_moves_y(0, map->signs);
    layers.screen = layer_picture(0);
    row_if_due_in(map, 0, up);
}

static void scrolls_both_ways(const Map *map)
{
    layer_moves_x(0, map->signs);
    layer_moves_y(0, map->signs);
    layers.screen = layer_picture(0);
    column_if_due_in(map, 0, layers.speed_x[0] >> 7);
    row_if_due_in(map, 0, layers.speed_y[0] >> 7);
}

void level_scrolls_across_s6(void)
{
    scrolls_across(&STAGE6);
}

void level_scrolls_part_s6(u8 a, u8 y)
{
    layers.squares[0] = a;
    layers.y[0] = y;
    level_scrolls_across_s6();
}

void level_scrolls_down_s6(void)
{
    scrolls_down(&STAGE6);
}

void level_scrolls_both_ways_s6(void)
{
    scrolls_both_ways(&STAGE6);
}

void level_scrolls_across_s5_end(void)
{
    scrolls_across(&STAGE5_END);
}

void level_scrolls_part_s5_end(u8 a, u8 y)
{
    layers.squares[0] = a;
    layers.y[0] = y;
    level_scrolls_across_s5_end();
}

void level_scrolls_down_s5_end(void)
{
    scrolls_down(&STAGE5_END);
}

void level_scrolls_both_ways_s5_end(void)
{
    scrolls_both_ways(&STAGE5_END);
}

/* ---- the whole map, before a room appears ---- */

/* The layer is put two pages back, but `a` pixels less than that, to come from there while columns are drawn. */
void layer_goes_back(u8 a, u8 x)
{
    int low = layers.x[x] + a;
    u8 page = layers.x_page[x] - 2 + (low >> 8) & 0x0F;
    layers.x[x] = low;
    layers.x_page[x] = page;
    layers.x_high[x] = page;
}

/* arg[6] steps of 32 pixels to the right, with the column that comes in at each, and the last one.
 * takes arg[6]; gives tmp[2], tmp[3], tmp[8], tmp[0xC], arg[7] */
static void columns_draw_on_in(const Map *map, u8 layer)
{
    layers.speed_x[0] = 32;
    do {
        map->column_draws(layer, 0);
        layer_moves_x(layer, map->signs);
    } while (--arg[6] != 0);
    map->column_draws(layer, 0);
}

void columns_draw_on(u8 x)
{
    columns_draw_on_in(&MAIN, x);
}

void columns_draw_on_s6(u8 x)
{
    columns_draw_on_in(&STAGE6, x);
}

void columns_draw_on_s5_end(u8 x)
{
    columns_draw_on_in(&STAGE5_END, x);
}

/* The level's part: all rows, from 64 pixels to the left of the screen to 64 to the right of it. Rooms that are in the
 * map as a whole get only what is to the right of the screen: 320 pixels on, and that to the map's end.
 * gives tmp[2], tmp[3], tmp[8], tmp[0xC], arg[7] */
static void draws_level(const Map *map)
{
    layers.squares[0] = 16 | FROM_TWO_BEFORE;
    if (layers.background == BOSS_ROOM || layers.background == SKY_ALONE) {
        arg[6] = 5;
    } else {
        arg[6] = 12;
        layer_goes_back(0x80, 0);
    }
    columns_draw_on_in(map, 0);
}

void room_draws_level(void)
{
    draws_level(&MAIN);
}

void room_draws_level_s6(void)
{
    draws_level(&STAGE6);
}

void room_draws_level_s5_end(void)
{
    draws_level(&STAGE5_END);
}

/* The scenery's part, for the splits that show some: as wide as the map is. The level has it one picture below what
 * the hero walks through, but for these rooms, which have it in the same one.
 * gives tmp[2], tmp[3], tmp[8], tmp[0xC], arg[7] */
static void draws_scenery(const Map *map)
{
    enum { AQUEDUCT = 6, AQUEDUCT_BREAKS, CARRIAGE_RIDE = 0x0C, RUINED_BRIDGE = 0x10, SEA = 0x18 };  /* game.raster */
    layers.squares[0] = rd(map->scenery + game.raster);
    layer_goes_back(0xC0, 0);
    switch (game.raster) {
    case AQUEDUCT: case AQUEDUCT_BREAKS: case CARRIAGE_RIDE: case RUINED_BRIDGE: case SEA:
        break;
    default:
        layers.y_page[0]++;
    }
    arg[6] = 15;
    columns_draw_on_in(map, 0);
}

void room_draws_scenery(void)
{
    draws_scenery(&MAIN);
}

void room_draws_scenery_s6(void)
{
    draws_scenery(&STAGE6);
}

void room_draws_scenery_s5_end(void)
{
    draws_scenery(&STAGE5_END);
}
