/* Sprites that dissolve: the picture itself, in video RAM, loses dots. A cell of a sprite is 16 x 16 dots, 64
 * words: 16 rows in each of the four planes, a bit for each dot.
 *
 * Beaten bosses lose one dot out of 64 at a time, until nothing is left; the orb at the end of a stage is drawn
 * apart to both sides. */
#include "../system/system.h"

enum { CELL_WORDS = 64, ORB_CELLS = 8 };

/* which dots, from dots_choose: in one row of four, */
#define dots_row tmp[0]
#define dots_left tmp[1]                                     /* and what stays of the row, a word */

/* where in video RAM: goes on through the cell */
#define cell_at bios.cl

/* the word at cell_at is to be read and written again */
static void word_select(void)
{
    vdc_select_write();
    chip_put(PTR(cell_at));
    vdc_select_read();
    chip_put(PTR(cell_at));
    vdc_select_data();
}

/* ---- dot by dot: of each 4 rows of 16 dots, one ---- */

/* `dot`: 0 to 63, the row and the dot in it. */
void dots_choose(u8 dot)
{
    dots_row = dot >> 4;
    SET16(dots_left, ~(1 << (dot & 15)));
}

/* Takes them out of the cell at cell_at, and goes on to the next cell. */
void dots_clear(void)
{
    for (u8 n = 0; n < CELL_WORDS; n++) {
        if ((n & 3) == dots_row) {
            word_select();
            io_wr(0x0002, io_rd(0x0002) & (&dots_left)[0]);
            io_wr(0x0003, io_rd(0x0003) & (&dots_left)[1]);
        }
        SET16(cell_at, PTR(cell_at) + 1);
    }
}

/* ---- the orb: the left half of each cell moves a dot to the left, the right half one to the right ---- */

/* `cells`: where its eight cells are in video RAM. */
void orb_picture_dissolves(u16 cells)
{
    for (u8 n = 0; n < ORB_CELLS; n++) cell_dissolves_by_number(n, cells);
}

void cell_dissolves_by_number(u8 n, u16 cells)
{
    SET16(cell_at, nth(cells, n));
    cell_dissolves();
}

void cell_dissolves(void)
{
    for (u8 n = 0; n < CELL_WORDS; n++) {
        word_select();
        io_wr(0x0002, io_rd(0x0002) << 1);
        io_wr(0x0003, io_rd(0x0003) >> 1);
        cell_at++;
    }
}
