/* The shapes of the level's ground: which shape each tile of the area has, how deep a place lies in the ones that
 * are slopes, and the four places around an object that are asked (objects/probing.c has what is made of it).
 *
 * ground.c finds the shape at a place. For a slope or a floor whose top isn't at a cell's edge it calls one of the
 * routines here: tmp[0] and tmp[2] are the place in the cell, 0 to 7 across and down; tmp[2] becomes how far that is
 * below the top of the ground, less than 1 when it isn't in it. */
#include "objects.h"

#define across tmp[0]
#define down tmp[2]

/* ---- which tile has which shape ---- */

/* The area's list for this part of the stage, spread out at $7D00: for each 256 tiles whether they have shapes and
 * where these are, then for each tile its shape.
 * takes tmp[2], tmp[3]; gives tmp[2], tmp[3] */
void shapes_set_up(u16 lists)
{
    enum { ZEROS = 0x4003, SHAPES = 0x7D00, SHAPES_SIZE = 0x0300, PAGES = 8 };
    enum { GO_TO = 0, LIST_ENDS = 0xFF };                    /* or how many tiles the next shape is for */
    tai(ZEROS, SHAPES, SHAPES_SIZE);
    u16 list = nth(lists, game.part), to = PTR(tmp[2]);
    for (int n = 0; n < PAGES; n++) wr(SHAPES + n, rd(list + n));
    list += PAGES;
    u8 count;
    while ((count = rd(list)) != LIST_ENDS) {
        u8 shape = rd(list + 1);
        if (count == GO_TO) {
            to = shape | rd(list + 2) << 8;
            list += 3;
        } else {
            while (count-- != 0) wr(to++, shape);
            list += 2;
        }
    }
    SET16(tmp[2], to);
}

/* ---- the four places around an object ---- */

/* `places`: how far each is from the object's middle, a word across and one down.
 * gives tmp[2], tmp[3], tmp[0xA], tmp[0xC] */
static void places_told(u16 places, u8 x, u16 slopes)
{
    enum { PLACES = 4, NO_PLACE = 0x80 };                    /* the high byte of the one across */
    SET16(tmp[0xC], places);
    for (tmp[0xA] = 0; tmp[0xA] < PLACES; tmp[0xA]++) {
        u8 n = tmp[0xA];
        u16 place = places + 4 * n;
        u16 beside = rd16(place);
        u8 shape = 0;
        if (beside >> 8 == NO_PLACE) {
            across = 0;
            down = 0;
        } else {
            SET16(across, beside + AT_X(x));
            SET16(down, rd16(place + 2) + AT_Y(x));
            shape = ground_shape_at(slopes, NULL);
        }
        probes.kind[n] = shape;
        probes.x[n] = across;
        probes.y[n] = down;
    }
}

void four_places_told(u8 size, u8 x, u16 sizes, u16 slopes)
{
    places_told(nth(sizes, size), x, slopes);
}

/* the copy that goes with the end of stage 5 */
void four_places_told_s5_end(u8 size, u8 x)
{
    enum { SIZES = 0xC511, SLOPE_ROUTINES = 0x9A2C };
    places_told(nth(SIZES, size), x, SLOPE_ROUTINES);
}

/* ---- slopes (left to right), 1 pixel for 2: the cells they go through, and those they fill below ---- */

void slope_in_cell(u16 depths)
{
    down = rd(depths + (u8)(down * 8 + across));
}

void slope_filled(u16 depths)
{
    down += rd(depths + across);
}

/* ---- 1 pixel for 4: each cell has two heights ---- */

void gentle_slope_rises(u8 shape, u16 depths)
{
    enum { FIRST = 0x83 };                                   /* counted from there: the shapes are $87 to $8A */
    down += rd(depths + (u8)((shape - FIRST) * 2 + ((across & 4) != 0)));
}

bool gentle_slope_falls(u8 shape, u16 depths)
{
    enum { FIRST = 0x8C };
    down += rd(depths + (u8)((shape - FIRST) * 2 + ((across & 4) == 0)));
    return true;
}

/* ---- 1 for 1. There is a table for the slope that falls; for the one that rises it is read from right to left ---- */

enum { LAST_ROW = 0x38 };                                    /* there, one more is a column counted from the right */

bool steep_slope_falls(u16 depths)
{
    return steep_depth_nth(down * 8 + across, depths);
}

void steep_slope_rises(u16 depths)
{
    steep_depth_nth(down * 8 + rd(depths + LAST_ROW + across) + 1, depths);
}

bool steep_falls_filled(u16 last_row)
{
    return steep_filled_depth(across, last_row);
}

void steep_rises_filled(u16 last_row)
{
    steep_filled_depth(rd(last_row + across) + 1, last_row);
}

bool steep_depth_nth(u8 n, u16 depths)
{
    ground_depth_is(rd(depths + n));
    return LEFTOVER(n);
}

bool steep_filled_depth(u8 column, u16 last_row)
{
    ground_depth_is(down + rd(last_row + column) + 1);
    return LEFTOVER(n);
}

void ground_depth_is(u8 depth)
{
    down = depth;
}

/* ---- level ground: from the cell's upper edge down, or from further below ---- */

void ground_is_whole(void)
{
    down++;
}

void ground_1_lower(void)
{
    down -= 1;
}

void ground_2_lower(void)
{
    down -= 2;
}

void ground_3_lower(void)
{
    down -= 3;
}

void ground_4_lower(void)
{
    down -= 4;
}

void ground_5_lower(void)
{
    down -= 5;
}

void ground_6_lower(void)
{
    down -= 6;
}

void ground_7_lower(void)
{
    down -= 7;
}
