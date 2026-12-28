/* The screen splits. The video chip has one background, yet the game's skies, forests and walls pass at different
 * speeds, one behind the other: while the picture is being drawn, an interrupt comes at a chosen line, scrolls the
 * background to where the next band is and asks for the next interrupt. In each room game.raster says which of these
 * routines does it and game.raster_line where it starts; game.split counts the interrupts in a picture. Above the first
 * split is layer 0.
 *
 * layers.shown_x and shown_y are the layers' places as this picture has them. They have a ninth layer, BAND: a place
 * worked out during the picture, for a band that shows a layer at another height than it has. The splits that do more
 * than scroll are in split_effects.c. */
#include "splits.h"

/* by game.raster: which layers' places it needs */
enum { LAYERS_NEEDED = 0x4404 };

void scroll_to_layer(u8 layer)
{
    vdc_select(CHIP_SCROLL_X);
    io_wr(0x0002, layers.shown_x[layer]);
    io_wr(0x0003, layers.shown_x_high[layer]);
    vdc_select(CHIP_SCROLL_Y);
    io_wr(0x0002, layers.shown_y[layer]);
    io_wr(0x0003, layers.shown_y_high[layer]);
}

/* ---- before the picture begins: the places are taken over ---- */

static void show_x(u8 layer)
{
    layers.shown_x[layer] = layers.x[layer];
    layers.shown_x_high[layer] = layers.x_high[layer];
}
static void show_y(u8 layer)
{
    layers.shown_y[layer] = layers.y[layer];
    layers.shown_y_high[layer] = layers.y_high[layer];
}

void split_layers_show(void)
{
    call_at(nth(LAYERS_NEEDED, game.raster_now));
}

void layers_show_1_to_7(void)
{
    layers.shown_x[7] = layers.x[7];
    layers_show_1_to_6();
}

void layers_show_1_to_6(void)
{
    show_x(6);
    show_y(6);
    show_x(5);
    show_y(5);
    layers_show_1_to_4();
}

void layers_show_1_to_4(void)
{
    show_x(4);
    show_y(4);
    layers_show_1_to_3();
}

void layers_show_1_to_3(void)
{
    show_x(3);
    layers_show_1_2_and_y3();
}

void layers_show_1_2_and_y3(void)
{
    show_y(3);
    layers_show_1_and_2();
}

void layers_show_1_and_2(void)
{
    layers.shown_shake_y = layers.shake_y;
    show_x(2);
    show_y(2);
    layers_show_1();
}

void layers_show_1(void)
{
    show_x(1);
    show_y(1);
}

void does_nothing(void)
{
}

/* ---- the next split, or the last ---- */

void split_next_at(u8 line)
{
    next_split(line);
    split_end();
}

void split_scroll_until(u8 line, u8 layer)
{
    scroll_to_layer(layer);
    split_next_at(line);
}

/* The same with the chip's register selected and the split counted already. */
void split_next_is(u8 line)
{
    io_wr(0x0002, line + 0x40);
    io_wr(0x0003, 0);
    split_end();
}

void split_ends_with_band(void)
{
    split_ends_with(BAND);
}

void split_ends_with_1(void)
{
    split_ends_with(1);
}

void split_ends_with(u8 layer)
{
    scroll_to_layer(layer);
    split_end();
}

/* The rest of the interrupt: it came in the middle of the game's work, which goes on now. */
void split_end(void)
{
    irq_on();
    interrupt_ends();
}

/* ---- rooms: two to four bands ---- */

/* Stage 3, the hall with the stained-glass windows: they are layer 1, above the floor. */
void split_glass_windows(void)
{
    if (game.split == 0) {
        split_scroll_until(LINE(128), 1);
        return;
    }
    band_beside(0);
    layers.shown_y_high[BAND] = layers.shown_y_high[0];
    layers.shown_y[BAND] = ROW(128);
    split_ends_with_band();
}

/* Stage 2, the garden in the rain: hills, then trees and statues that come up as the hero climbs, then the ground. */
void split_garden(void)
{
    switch (game.split) {
    case 0:
        layers.shown_y[BAND] = layers.shown_y[3] >> 1;
        split_scroll_until(LINE(112) - layers.shown_y[BAND], 1);
        return;
    case 1:
        band_shows_below(2, ROW(112));
        split_scroll_until(LINE(192) - layers.shown_y[3], BAND);
        return;
    default:
        band_beside(0);
        layers.shown_y[BAND] = ROW(192);
        split_ends_with_band();
        return;
    }
}

/* Layer 0, but as high as layer 1. Seen in no room. */
void split_height_of_1(void)
{
    band_beside(0);
    layers.shown_y[BAND] = layers.shown_y[1];
    layers.shown_y_high[BAND] = layers.shown_y_high[1];
    split_ends_with_band();
}

/* Stage 3, the hall full of candles: the ceiling and the candles farther down are one layer, those between another. */
void split_candle_hall(void)
{
    switch (game.split) {
    case 0:
        split_scroll_until(LINE(32), 1);
        return;
    case 1:
        band_shows_below(2, ROW(32));
        split_scroll_until(LINE(64), BAND);
        return;
    case 2:
        band_shows_below(1, ROW(64));
        split_scroll_until(LINE(192), BAND);
        return;
    }
    band_shows_below(0, ROW(192));
    split_ends_with_band();
}

/* 64 lines in the middle, or farther down, show layer 1 from the map's lower half. Seen in no room. */
static void split_shows_64(u8 line)
{
    switch (game.split) {
    case 0:
        split_scroll_until(LINE(line), 0);
        return;
    case 1:
        band_shows(1, ROW(256 + line));
        split_scroll_until(LINE(line + 64), BAND);
        return;
    }
    band_shows(0, ROW(line + 64));
    split_ends_with_band();
}

void split_middle_64(void)
{
    split_shows_64(64);
}

void split_lower_64(void)
{
    split_shows_64(96);
}

/* What sinks into the ground, or comes out of it, disappears below this line. */
void split_hides_sprites(void)
{
    sprites_off();
    split_end();
}

/* Stage 1, the village on fire: the red sky, the houses behind, the ground. Where sprite_order is 3, what is
 * in front of the lowest eight lines is hidden. */
void split_burning_village(void)
{
    switch (game.split) {
    case 0:
        split_scroll_until(LINE(64), 2);
        return;
    case 1:
        split_scroll_until(LINE(72), 1);
        return;
    case 2:
        split_scroll_until(LINE(192), 3);
        return;
    case 3:
        band_shows(0, ROW(192));
        scroll_to_layer(BAND);
        next_split(LINE(200));
        split_end();
        return;
    }
    if (game.sprite_order == 3) sprites_off();
    band_shows(0, ROW(200));
    split_ends_with_band();
}

/* Stage 5, on board: the sea's far edge from the map's lower half, then the ship. */
void split_ship_side(void)
{
    if (game.split != 0) {
        band_beside(0);
        layers.shown_y[BAND] = layers.shown_y[0] + ROW(40);
        layers.shown_y_high[BAND] = 0;
        split_ends_with_band();
        return;
    }
    band_shows(2, 0x110);
    split_scroll_until(LINE(40), BAND);
}

/* ---- rooms: a stack of bands from tables ---- */

/* Where they are: for each band but the first and the last its layer, how many rows below the layer's top it starts (a
 * byte each, or a word), and where it ends. Where the rows are those of the picture itself, one table is both. */
enum {
    AQUEDUCT_LAYERS = 0x46A7, AQUEDUCT_ROWS = 0x46AC, AQUEDUCT_ENDS = 0x46B1, AQUEDUCT_BROKEN_ROWS = 0x4726,
    BELOW_AQUEDUCT_LAYERS = 0x4833, BELOW_AQUEDUCT_ROWS = 0x4835, BELOW_AQUEDUCT_ENDS = 0x4839,
    CARRIAGE_LAYERS = 0x4932, CARRIAGE_ROWS = 0x4935, CARRIAGE_ENDS = 0x4936,
    GATE_LAYERS = 0x49C1, GATE_ROWS = 0x49C5, GATE_ENDS = 0x49CD,
    BRIDGE_LAYERS = 0x4B15, BRIDGE_ROWS = 0x4B19, BRIDGE_ENDS = 0x4B1D,
    SIX_LAYERS = 0x4B85, SIX_ROWS = 0x4B8A, SIX_ENDS = 0x4B8B,
    RIDE_LAYERS = 0x5094, RIDE_ROWS = 0x5097, RIDE_ENDS = 0x5098
};

static void stack_goes_on(u8 layer, u16 rows, u8 end)
{
    band_shows_below(layer, rows);
    scroll_to_layer(BAND);
    next_split(end + 0x40);
    split_end();
}
static void stack_of_bytes(u16 its_layers, u16 rows, u16 ends)
{
    int band = game.split - 1;
    stack_goes_on(rd(its_layers + band), rd(rows + band), rd(ends + band));
}
static void stack_of_words(u16 its_layers, u16 rows, u16 ends)
{
    int band = game.split - 1;
    stack_goes_on(rd(its_layers + band), nth(rows, band), rd(ends + band));
}
/* The last band: a layer from this row on. What is not said is how many screens down: that is still as the band before
 * had it. */
static void stack_ends(u8 layer, u8 row)
{
    band_beside(layer);
    layers.shown_y[BAND] = row;
    split_ends_with_band();
}

/* Stage 2', on the aqueduct by day: clouds in three layers, the bridge, the sky below it, the forest. */
void split_aqueduct(void)
{
    if (game.split == 0) split_scroll_until(LINE(40), 4);
    else if (game.split == 6) stack_ends(1, ROW(220));
    else stack_of_bytes(AQUEDUCT_LAYERS, AQUEDUCT_ROWS, AQUEDUCT_ENDS);
}

/* The same where the bridge breaks down behind the hero: what is below it comes from the map's lower half. */
void split_aqueduct_breaks(void)
{
    if (game.split == 0) {
        split_scroll_until(LINE(40), 4);
    } else if (game.split == 6) {
        band_shows(1, 0x11B);
        split_ends_with_band();
    } else {
        stack_of_words(AQUEDUCT_LAYERS, AQUEDUCT_BROKEN_ROWS, AQUEDUCT_ENDS);
    }
}

/* Stage 0, the carriage ride through the storm: clouds, trees in three layers, and the grass in front, the fastest. */
void split_carriage_ride(void)
{
    if (game.split == 0) split_scroll_until(LINE(64), 2);
    else if (game.split == 4) stack_ends(5, 0xB8);
    else stack_of_bytes(CARRIAGE_LAYERS, CARRIAGE_ROWS, CARRIAGE_ENDS);
}

/* A layer as it is in the map's lower half, down to this line. */
static void lower_half_until(u8 line, u8 layer)
{
    layers.shown_y_high[layer]++;
    scroll_to_layer(layer);
    layers.shown_y_high[layer]--;
    split_next_at(line);
}

/* Stage 1's end, before the castle's gate: sky, the castle, its walls, the ground, which hides what is in front of it
 * while layers.x[7] is set: that has no other use here. */
void split_castle_gate(void)
{
    if (game.split == 0) {
        lower_half_until(LINE(32), 4);
    } else if (game.split == 5) {
        band_beside(0);
        layers.shown_y[BAND] = ROW(208);
        scroll_to_layer(BAND);
        if (layers.x[7] != 0) sprites_off();
        split_end();
    } else {
        stack_of_words(GATE_LAYERS, GATE_ROWS, GATE_ENDS);
    }
}

/* Stage 7, the ruined bridge over the river: clouds, sky, the bridge, mountains, water. */
void split_ruined_bridge(void)
{
    if (game.split == 0) split_scroll_until(LINE(24), 5);
    else if (game.split == 5) stack_ends(1, ROW(192));
    else stack_of_bytes(BRIDGE_LAYERS, BRIDGE_ROWS, BRIDGE_ENDS);
}

/* Six bands. Seen in no room. */
void split_six_layers(void)
{
    if (game.split == 0) split_scroll_until(LINE(40), 4);
    else if (game.split == 5) stack_ends(2, ROW(216));
    else stack_of_bytes(SIX_LAYERS, SIX_ROWS, SIX_ENDS);
}

/* The ending, the ride home at dawn: sky, mountains, forest, meadow. */
void split_ending_ride(void)
{
    if (game.split == 0) {
        split_scroll_until(LINE(80), 1);
    } else if (game.split == 4) {
        band_shows(0, ROW(176));
        split_ends_with_band();
    } else {
        stack_of_bytes(RIDE_LAYERS, RIDE_ROWS, RIDE_ENDS);
    }
}

/* Stage 2', the way below the aqueduct: sky, the hall, and at its bottom water. */
void split_aqueduct_water(void)
{
    switch (game.split) {
    case 0:
        lower_half_until(LINE(32), 5);
        return;
    case 1:
    case 2:
        stack_of_words(BELOW_AQUEDUCT_LAYERS, BELOW_AQUEDUCT_ROWS, BELOW_AQUEDUCT_ENDS);
        return;
    case 3:
        band_shows(0, ROW(112));
        split_scroll_until(LINE(160), BAND);
        return;
    case 4:
        sprites_off();
        split_next_at(LINE(161));
        return;
    case 5:
        split_water_starts();
        return;
    default:
        split_water_ends();
        return;
    }
}
