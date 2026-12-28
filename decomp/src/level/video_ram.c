/* Changing pictures where they are, in the video RAM: a word at a time, a dot of a sprite gone, whole tiles empty.
 *
 * Places in it are given in two bytes, the low one first. The routines with _end are the copies for the areas where
 * a stage ends; both are the same. */
#include "../system/system.h"

enum { TILE_WORDS = 0x40, PLANES = 4, PLANE_WORDS = 0x10 };  /* of a sprite 16 dots wide and high */

/* The words from there on are to be read and written again, one after the other. */
void vram_change_at(u8 low, u8 high)
{
    vdc_select_read();
    chip_put(low | high << 8);
    vdc_select_write();
    chip_put(low | high << 8);
    vdc_select_data();
}

void vram_change_at_end(u8 low, u8 high)
{
    vdc_select_read();
    chip_put(low | high << 8);
    vram_write_at(low, high);
}

void vram_write_at(u8 low, u8 high)
{
    vdc_select_write();
    chip_put(low | high << 8);
    vdc_select_data();
}

/* the next word loses the dots that aren't in these; and gets those that are */
void vram_keeps_bits(u8 low, u8 high)
{
    io_wr(0x0002, io_rd(0x0002) & low);
    io_wr(0x0003, io_rd(0x0003) & high);
}

void vram_adds_bits(u8 low, u8 high)
{
    io_wr(0x0002, io_rd(0x0002) | low);
    io_wr(0x0003, io_rd(0x0003) | high);
}

void vram_clears_tiles(u8 count, u8 low, u8 high)
{
    vram_write_at(low, high);
    do {
        for (int n = 0; n < TILE_WORDS; n++) chip_put(0);
    } while (--count != 0);
}

/* ---- the hero's sprites when they dissolve ---- */

/* One dot of the 256 of the tile at tmp[8], in all four planes; tmp[0xF] says which, and goes on so that each has
 * its turn.
 * takes tmp[8], tmp[9], tmp[0xF]; gives tmp[0xF] */
static void tile_loses_dot(void (*change_at)(u8 low, u8 high))
{
    enum { KEEPS_LOW = 0x9327, KEEPS_HIGH = 0x932F };        /* a word without one of its 16 dots */
    enum { TO_THE_NEXT = 0x23 };
    u8 dot = tmp[0xF] & 0x0F, row = tmp[0xF] >> 4;
    for (int plane = 0; plane < PLANES; plane++) {
        change_at(tmp[8] + row + plane * PLANE_WORDS, tmp[9]);
        vram_keeps_bits(rd(KEEPS_LOW + dot), rd(KEEPS_HIGH + dot));
    }
    tmp[0xF] += TO_THE_NEXT;
}

void sprite_loses_dot(void)
{
    tile_loses_dot(vram_change_at);
}

void sprite_loses_dot_end(void)
{
    tile_loses_dot(vram_change_at_end);
}
