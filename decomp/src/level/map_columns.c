/* The map of the level, and what of it is in the video chip's own map, which is smaller, as the camera moves on.
 *
 * An area is made of three things: `level_grid`, 16 by 16 numbers of pictures; the pictures, 256x256 pixels each, 8 by
 * 8 numbers of squares; and the squares, 32x32 pixels, 4 by 4 cells of the video chip's. There are up to 512 squares:
 * the ninth bit of a picture's 64 numbers is in 8 bytes of its own.
 *
 * When a layer has moved on by a square, the next column or row is drawn, 64 pixels outside the screen. Here are the
 * columns; the rows and the two other copies of all this are in map_drawing.c. */
#include "objects.h"

enum { SIGNS = 0xA727, EDGES = 0xA77E, PICTURE_SQUARES = 0xA80F, SQUARES = 0xC000 };

/* ---- the layers ---- */

/* The layer goes on by its speed. `signs`: what that does to its page besides the carry, right and left: 0 and -1. */
u8 layer_moves_x(u8 layer, u16 signs)
{
    u8 left = layers.speed_x[layer] >> 7;
    int part = layers.x_part[layer] + layers.speed_x_part[layer];
    int low = layers.x[layer] + layers.speed_x[layer] + (part >> 8);
    u8 pages = rd(signs + left) + (low >> 8);
    layers.x_part[layer] = part;
    layers.x[layer] = low;
    layers.x_high[layer] += pages;
    layers.x_page[layer] = layers.x_page[layer] + pages & 0x0F;
    return left;
}

u8 layer_moves_y(u8 layer, u16 signs)
{
    u8 up = layers.speed_y[layer] >> 7;
    int part = layers.y_part[layer] + layers.speed_y_part[layer];
    int low = layers.y[layer] + layers.speed_y[layer] + (part >> 8);
    u8 pages = rd(signs + up) + (low >> 8);
    layers.y_part[layer] = part;
    layers.y[layer] = low;
    layers.y_high[layer] += pages;
    layers.y_page[layer] = layers.y_page[layer] + pages & 0x0F;
    return up;
}

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
void level_scrolls_across(void)
{
    u8 left = layer_moves_x(0, SIGNS);
    layers.screen = layer_picture(0);
    column_if_due(0, left);
}

/* Only so many squares from height y on are drawn. */
void level_scrolls_part(u8 squares, u8 y)
{
    layers.squares[0] = squares;
    layers.y[0] = y;
    level_scrolls_across();
}

void level_scrolls_down(void)
{
    u8 up = layer_moves_y(0, SIGNS);
    layers.screen = layer_picture(0);
    row_if_due(0, up);
}

void level_scrolls_both_ways(void)
{
    layer_moves_x(0, SIGNS);
    layer_moves_y(0, SIGNS);
    layers.screen = layer_picture(0);
    column_if_due(0, layers.speed_x[0] >> 7);
    row_if_due(0, layers.speed_y[0] >> 7);
}

/* ---- which picture is where ---- */

/* The picture at page tmp[0] across and `down` down.
 * takes tmp[0]; gives tmp[0], tmp[1] */
u8 screen_at(u8 down)
{
    tmp[0] |= down << 4;
    tmp[1] = 0x3D;
    return level_grid[tmp[0]];
}

/* ... and where the layer's corner is
 * gives tmp[0], tmp[1] */
u8 layer_picture(u8 layer)
{
    tmp[0] = layers.x_page[layer];
    return screen_at(layers.y_page[layer]);
}

/* Where the picture has its 64 squares (tmp[4]) and their ninth bits (tmp[0xC]). The area has `pictures` of them. */
static void picture_squares(u8 picture, u16 squares, int pictures)
{
    SET16(tmp[4], squares + picture * 64);
    SET16(tmp[0xC], squares + pictures * 64 + picture * 8);
}

void prologue_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 3);
}

void stage1_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 24);
}

/* before the castle's gate; and the end of stage 3' */
void gate_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 4);
}

void stage2_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 39);
}

void stage2x_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 43);
}

void stage3_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 47);
}

void stage3x_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 25);
}

void stage4_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 51);
}

void stage4x_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 44);
}

void stage5_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 36);
}

void stage5x_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 48);
}

/* and its end */
void stage6_picture_squares(u8 picture)
{
    picture_squares(picture, 0xAD75, 6);
}

void stage7_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 32);
}

void final_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 10);
}

/* the ends of stages 2, 2', 3, 4, 4' and 7 */
void boss_picture_squares(u8 picture)
{
    picture_squares(picture, 0xA9EC, 5);
}

/* ---- a new column ---- */

/* When the layer has come into another 32 pixels, by the way it goes.
 * gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
void column_if_due(u8 layer, u8 left)
{
    u8 now = layers.x[layer], before = layers.shown_x[layer];
    if (left == 0) {
        now--;
        before--;
        tmp[9] = before;
    }
    if (((now ^ before) & 32) != 0) column_draws(layer, left);
}

/* Where in the level that column is: 64 pixels to the left of the screen or to the right of it; 32 with draws_near.
 * gives tmp[2], tmp[3] */
bool column_place(u8 layer, u8 left, u16 edges)
{
    u8 distance = rd(edges + (layers.draws_near ? 0 : 2) + left), pages = rd(edges + 4 + left);
    int place = (layers.x_page[layer] << 8 | layers.x[layer]) + (pages << 8 | distance);
    SET16(tmp[2], place & 0x0FFF);
    return place >> 16;
}

/* Its squares from the layer's height down, or from two squares above that.
 * gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[0xC], arg[7] */
void column_draws(u8 layer, u8 left)
{
    u8 square;
    tmp[8] = layers.squares[layer] & 0x7F;
    bool carry = column_place(layer, left, EDGES);
    int height = layers.y_page[layer] << 8 | layers.y[layer];
    if (layers.squares[layer] & 0x80) height += rd(EDGES + 5) << 8 | rd(EDGES + 3);
    SET16(tmp[6], height & 0x0FFF);
    bool ninth = square_find(carry, &square);
    map_draws_square(rd(PTR(tmp[4]) + square), ninth);
    while (--tmp[8] != 0) {
        square += 8;
        if (square >= 64) {                                   /* on in the picture below */
            tmp[7] = tmp[7] + 1 & 0x0F;
            tmp[0] = tmp[3];
            call_at_a(PICTURE_SQUARES, screen_at(tmp[7]));
            square = tmp[2] >> 5;
        }
        map_draws_square(rd(PTR(tmp[4]) + square), square_is_second(square));
    }
}

/* One square (`second`: of the second 256), into the video chip's map at arg[0], which then is at the square below.
 * takes arg[0], arg[1]; gives arg[0], arg[1], arg[7] */
void map_draws_square(u8 square, bool second)
{
    u16 cell = SQUARES + square * 32, to = PTR(arg[0]);
    set_bank(6, game.first_bank + 0x0B + second);
    vdc_step_1();
    for (int row = 0; row < 4; row++) {
        vdc_select_write();
        io_wr(0x0002, to);
        io_wr(0x0003, to >> 8);
        vdc_select_data();
        for (int n = 0; n < 4; n++, cell += 2) {
            io_wr(0x0002, rd(cell));
            io_wr(0x0003, rd(cell + 1));
        }
        to = to + 64 & 0x0FFF;
    }
    SET16(arg[0], to);
    arg[7] = 16;
}
