/* The screen: the video chip's registers, starting over with an empty picture, and how colors and tiles are told to
 * change. The changes themselves are made a step each frame by level/colors.c and the tiles' effects. */
#include "system.h"

/* colors.effect and tiles.effect */
enum {
    COLORS_ANIMATED = 1, COLORS_FADE_OUT, COLORS_FADE_IN, COLORS_ONE, COLORS_FLASH, COLORS_TAKE_ALL, COLORS_PUT_ALL
};
enum { TILES_PUT = 2, TILES_COPY };
enum { FLASHES = 3 };                        /* the slot of the color effects whose flash stops all others */
/* two words for each width: what the chip's two registers for a line are given */
enum { LINE_STARTS = 0x43D0, LINES_SHOWN = 0x43D4 };
/* an empty square of the map: its picture and palette */
enum { EMPTY_SQUARE = 0x0110 };

/* ---- the video chip ---- */

void vdc_select_data(void)
{
    vdc_select(CHIP_DATA);
}

void vdc_select_read(void)
{
    vdc_select(CHIP_READS_AT);
}

void vdc_select_write(void)
{
    vdc_select(CHIP_WRITES_AT);
}

void vdc_select_control(void)
{
    vdc_select(CHIP_CONTROL);
}

/* The interrupt selects registers of its own, so it has to know which one to go back to. */
void vdc_select(u8 chip_register)
{
    game.vdc_register = chip_register;
    io_wr(0x0000, chip_register);
}

/* What is written one after the other goes to places one after the other, not one below the other. */
void vdc_step_1(void)
{
    vdc_select_control();
    io_wr(0x0003, 0);
}

void screen_set_up(void)
{
    vdc_select_control();
    game.vdc_control = BACKGROUND_ON | SPRITES_ON | BLANK_WANTED;
    io_wr(0x0002, BLANK_WANTED);
    game.vdc_control_high = 0;
    io_wr(0x0003, 0);
    layers.x[0] = 0;
    layers.x_high[0] = 0;
    layers.y[0] = 0;
    layers.y_high[0] = 0;
    game.raster = 0;
    game.dark_for = 4;
}

/* twice: game.width times two */
void screen_set_width(u8 twice)
{
    chip_set(CHIP_LINE_STARTS, rd16(LINE_STARTS + twice));
    chip_set(CHIP_LINE_SHOWN, rd16(LINES_SHOWN + twice));
}

/* ---- an empty picture ---- */

/* For whatever comes next: a black background, no objects, no effects, no splits. */
void screen_start_over(void)
{
    wait_for_blank();
    color_select(0);
    io_wr(0x0404, 0);
    io_wr(0x0405, 0);
    color_select(0x100);
    io_wr(0x0404, 0);
    io_wr(0x0405, 0);
    clear_ram(0x26D0, 3);
    clear_ram(0x26F3, 0x164D);
    screen_clear();
}

void screen_clear(void)
{
    wait_for_blank();
    game.dark_for = 4;
    game.raster = 0;
    game.width = 0;
    clear_ram(0x3E00, 0xEE);               /* the layers */
    vdc_step_1();
    vdc_select_write();
    chip_put(0);
    vdc_select_data();
    for (int square = 0; square < 0x1000; square++) chip_put(EMPTY_SQUARE);
}

/* ---- effects: `number` says which one of the kind, `slot` who does it ---- */

/* Animated tiles, like water and flames, or a picture that is copied in. */
void tiles_start(u8 effect, u8 slot)
{
    tiles.effect[slot] = effect;
    tiles.at[slot] = 0;
    tiles.wait[slot] = 0;
}

void tiles_put(u8 number, u8 slot)
{
    tiles.number[slot] = number;
    tiles_start(TILES_PUT, slot);
}

void tiles_copy(u8 number, u8 slot)
{
    tiles.number[slot] = number;
    tiles_start(TILES_COPY, slot);
}

void tiles_stop_all(void)
{
    clear_ram(0x3C80, 0x7F);
}

void colors_stop(u8 slot)
{
    colors.effect[slot] = 0;
    colors.number[slot] = 0;
    colors.at[slot] = 0;
    colors.rounds[slot] = 0;
    colors.wait[slot] = 0;
    colors.b3c[slot] = 0;
    colors.b48[slot] = 0;
    colors.b54[slot] = 0;
}

void colors_start(u8 effect, u8 slot, u8 number)
{
    colors.effect[slot] = effect;
    colors.number[slot] = number;
}

static void colors_start_anew(u8 effect, u8 slot, u8 number)
{
    colors_stop(slot);
    colors_start(effect, slot, number);
}

void colors_animate(u8 number, u8 slot)
{
    colors_start_anew(COLORS_ANIMATED, slot, number);
}

void colors_fade_out(u8 number, u8 slot)
{
    colors_start_anew(COLORS_FADE_OUT, slot, number);
}

void colors_fade_in(u8 number, u8 slot)
{
    colors_start_anew(COLORS_FADE_IN, slot, number);
}

void colors_set_one(u8 number, u8 slot)
{
    colors_start_anew(COLORS_ONE, slot, number);
}

/* The whole screen; not while another flash goes on. */
void colors_flash(u8 number, u8 slot)
{
    if (colors.effect[FLASHES] == 0) colors_start_anew(COLORS_FLASH, slot, number);
}

/* GAME OVER keeps all colors of the picture, */
void colors_take_all(u8 slot, u8 number)
{
    colors_start_anew(COLORS_TAKE_ALL, slot, number);
}

/* and puts them back, darker. */
void colors_put_all(u8 slot, u8 number)
{
    colors_start_anew(COLORS_PUT_ALL, slot, number);
}
