/* The Konami logo, the first thing after the start. A spark runs along a line from left to right; the line comes down
 * the screen and leaves the logo's blue outline above it. Then the logo lights up in red and gold, its colors run
 * around, the letters flash, the ground turns white, and all of it fades out.
 *
 * RUN skips it when it has been shown to its end once since the start (and game.can_skip is set).
 *
 * The line is a split of the screen (raster routine 1): above it is layer 0 with the logo, from it on layer 1 with the
 * spark. */
#include "../system/system.h"

enum { RUN = 8 };
enum { LOGO_PARTS = 0x802E };                                /* by game.phase */
#define wait_frames scene_clock[1]
#define flashes_left scene_clock[0]                          /* of the letters */

static void next_part_after(u8 frames)
{
    wait_frames = frames;
    game.phase++;
}

void logo_entry(void)
{
    logo_works();
}

void logo_works(void)
{
    if (game.phase != 0 && game.can_skip && game.logo_seen && pads_pressed[0] & RUN) {
        game.step--;
        return;
    }
    /* 0 logo_set_up, 1 logo_spark_runs, 2 logo_spark_fades, 3 logo_line_comes_down, 5 logo_lights_up, 6 logo_shines,
     * 8 logo_ground_turns_white, $A logo_fades_out, $C logo_is_over; between them, 4, 7, 9 and $B: logo_waits */
    call_at(nth(LOGO_PARTS, game.phase));
}

void logo_waits(void)
{
    if (--wait_frames == 0) game.phase++;
}

void logo_waits_a_frame(void)
{
    next_part_after(1);
}

/* ---- the outline ---- */

void logo_set_up(void)
{
    sounds_stop_now();
    /* The game's mistake: what comes after the "or" is never true. */
    u8 a = backup_read();
    if (a == 0 || a == 1 && a == 0xFF) game.can_skip = 1;
    card_35(3);
    logo_line_starts();
}

void logo_line_starts(void)
{
    tiles_put_0(0);
    colors_animate_0(0);
    game.raster = 1;
    game.raster_line = 0x10;
    layers.x[1] = 0;
    layers.x_high[1] = 3;
    layers.y[1] = 0;
    layers.y_high[1] = 0;
    game.phase++;
}

void logo_spark_runs(void)
{
    logo_spark_drawn();
    layers.x_high[1] = 2;
    layers.x[1] -= 8;
    if (layers.x[1] != 0) return;
    game.countdown_2 = 3;
    game.phase++;
}

/* The spark is four cells of layer 1's map. Every other frame they get the next of four pictures. */
enum { SPARK_CELLS = 0x0060, MAP_ROW = 0x80, SPARK = 0x3196 };
void logo_spark_drawn(void)
{
    tmp[0] = (u8)SPARK + (game.ticks << 1 & 0x0C);
    for (int row = 0; row < 2; row++) {
        vdc_select_write();
        chip_put(SPARK_CELLS + row * MAP_ROW);
        vdc_select_data();
        logo_spark_cell();
        logo_spark_cell();
    }
}

void logo_spark_cell(void)
{
    chip_put((SPARK & 0xFF00) | tmp[0]);
    tmp[0]++;
}

void logo_spark_fades(void)
{
    if (game.ticks & 3) return;
    logo_colors_go_round(0x32);
    if (--game.countdown_2 == 0) game.phase++;
}

/* It leaves the screen at the bottom, and the logo stays alone while it goes on to 256. */
void logo_line_comes_down(void)
{
    game.raster_line += 2;
    if (game.raster_line == 0) logo_waits_a_frame();
    else if (game.raster_line >= 224) game.raster = 0;
}

/* ---- the colors ---- */

void logo_lights_up(void)
{
    game.countdown = 10;
    game.countdown_2 = 10;
    flashes_left = 10;
    colors_animate_0(1);
    play_sound(0x55);
    game.phase++;
}

/* Two bands of light run over the logo, and when they are through the letters shimmer. */
void logo_shines(void)
{
    if (game.countdown != 0) {
        game.countdown--;
        logo_colors_go_round(0x16);
    }
    if ((s8)game.countdown_2 >= 0) {
        logo_colors_go_round(0x26);
        game.countdown_2--;
        wait_frames = 3;
    } else if (wait_frames != 0) {
        if (--wait_frames == 0) colors_animate_0(2);
    } else if ((s8)flashes_left < 0) {
        logo_waits_a_frame();
    } else if (!(game.ticks & 1)) {
        flashes_left--;
        logo_colors_go_round(5);
    }
}

/* The colors of one palette from a given one on move down by one place, and the first of them comes last.
 * `palette_and_first`: the number of the first color, $26 is color 6 of palette 2. */
void logo_colors_go_round(u8 palette_and_first)
{
    enum { COLORS = 0x3B00, SIZE = 16 * 2 };                 /* a copy of the palette, and one more color after it */
    u8 palette = palette_and_first & 0xF0;

    color_select(palette);
    tai(0x0404, COLORS, SIZE);
    color_select(palette);
    u16 at = COLORS + (palette_and_first & 0x0F) * 2;
    wr(COLORS + SIZE, rd(at));
    wr(COLORS + SIZE + 1, rd(at + 1));
    for (; at < COLORS + SIZE + 2; at++) wr(at, rd(at + 2));
    tia(COLORS, 0x0404, SIZE);
}

/* Every fourth frame one shade brighter in green, red and blue: the color behind the logo, and the same one in the two
 * palettes after it. */
void logo_ground_turns_white(void)
{
    enum { ONE_SHADE = 0x49, BLUE = 7 };
    if (++wait_frames & 3) return;
    color_select(0);
    u8 low = io_rd(0x0404);
    u16 color = (low | io_rd(0x0405) << 8) + ONE_SHADE;
    for (int palette = 0; palette < 3; palette++) {
        color_select(palette << 4);
        io_wr(0x0404, color);
        io_wr(0x0405, color >> 8);
    }
    if ((color & BLUE) == BLUE) next_part_after(0xFF);
}

void logo_fades_out(void)
{
    next_part_after(0x20);
    colors_fade_out_0(0);
}

void logo_is_over(void)
{
    game.logo_seen = 1;
    game.step++;
}
