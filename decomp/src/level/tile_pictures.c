/* Pictures made of background tiles: a door that opens, a wall that breaks, a screen of text. They are drawn into
 * the background map in video RAM, wherever that is on the screen at the time.
 *
 * A picture is a little program. It starts with an address in the map; then come bytes that say what to put there:
 *
 *   00       a whole cell, two bytes                    C0-CF    the colors of the cells from now on
 *   01-1F    so many cells, all the same tile           D0-DF    and the high bits of the tiles' numbers
 *   20-3F    each tile the next number                  E0       goes on elsewhere, two bytes
 *   40-5F    two tiles in turn, the second one higher   F0       a row down
 *   60-7F    two tiles in turn, the second one lower    FE       another address in the map
 *   80-BF    so many tiles, a byte for each             FF       the end */
#include "../system/system.h"

enum { AREA_PICTURES = 0x8014 };                             /* the address of the area's table of sets of pictures */
enum { ELSEWHERE = 0xE0, ROW_DOWN = 0xF0, NEW_ADDRESS = 0xFE, END = 0xFF };
enum { ROW = 0x40 };                                         /* cells in a row of the map */

#define row_at tmp[0]                                        /* in the map: where the row began */
#define picture_at tmp[2]                                    /* the next byte of the picture */
#define cell_high tmp[4]                                     /* colors and high bits: those before, unless changed */

static u8 next_byte(void)
{
    u8 byte = rd(PTR(picture_at));
    picture_data_next();
    return byte;
}

void picture_data_next(void)
{
    SET16(picture_at, PTR(picture_at) + 1);
}

/* So many cells beginning with one tile (0: 256 of them); each number is `step` more than the last, or steps back
 * and forth. */
static void run_of_cells(u8 cells, u8 tile, int step, bool back_and_forth)
{
    do {
        picture_cell(tile);
        tile += step;
        if (back_and_forth) step = -step;
    } while (--cells != 0);
}

void draw_picture(u8 picture, u8 set)
{
    u16 pictures = nth(rd16(AREA_PICTURES), set);
    SET16(picture_at, nth(pictures, picture));
    vdc_step_1();
    picture_goes_to();
    for (u8 code = next_byte(); code != END; code = next_byte()) {
        if (code == NEW_ADDRESS) {
            picture_goes_to();
        } else if (code == ROW_DOWN) {
            picture_next_row();
        } else if (code == ELSEWHERE) {
            u8 low = next_byte();
            SET16(picture_at, rd(PTR(picture_at)) << 8 | low);
        } else if (code >= 0xD0) {
            cell_high = (cell_high & 0xF0) | (code & 0x0F);
        } else if (code >= 0xC0) {
            cell_high = code << 4 | (cell_high & 0x0F);
        } else if (code >= 0x80) {
            u8 cells = code & 0x3F;
            do {
                picture_cell(next_byte());
            } while (--cells != 0);
        } else if (code >= 0x60) {
            run_of_cells(code & 0x1F, next_byte(), -1, true);
        } else if (code >= 0x40) {
            run_of_cells(code & 0x1F, next_byte(), 1, true);
        } else if (code >= 0x20) {
            run_of_cells(code & 0x1F, next_byte(), 1, false);
        } else if (code != 0) {
            run_of_cells(code, next_byte(), 0, false);
        } else {
            io_wr(0x0002, next_byte());
            io_wr(0x0003, next_byte());
        }
    }
}

void picture_cell(u8 tile)
{
    io_wr(0x0002, tile);
    io_wr(0x0003, cell_high);
}

/* The original's steps from one cell to the next, which run_of_cells does itself. */
u8 picture_cell_then_up(u8 tile)
{
    picture_cell(tile);
    return tile + 1;
}

u8 picture_cell_then_down(u8 tile)
{
    picture_cell(tile);
    return tile - 1;
}

void picture_goes_to(void)
{
    vdc_select_write();
    for (u8 n = 0; n < 2; n++) {
        (&row_at)[n] = next_byte();
        io_wr(0x0002 + n, (&row_at)[n]);
    }
    vdc_select_data();
}

void picture_next_row(void)
{
    SET16(row_at, PTR(row_at) + ROW);
    vdc_select_write();
    chip_put(PTR(row_at));
    vdc_select_data();
}
