/* What the screen splits share: see splits.c. */
#pragma once

#include "system.h"

/* the ninth of the layers' places: the band's, worked out during the picture */
enum { BAND = 8 };

/* It shows a layer as far to the side as that is, */
static inline void band_beside(u8 layer)
{
    layers.shown_x[BAND] = layers.shown_x[layer];
    layers.shown_x_high[BAND] = layers.shown_x_high[layer];
}
/* from this row of the map on, */
static inline void band_from_row(u16 row)
{
    layers.shown_y[BAND] = row;
    layers.shown_y_high[BAND] = row >> 8;
}
static inline void band_shows(u8 layer, u16 row)
{
    band_beside(layer);
    band_from_row(row);
}
/* or from so many rows below the layer's top. */
static inline void band_shows_below(u8 layer, u16 rows)
{
    band_shows(layer, (layers.shown_y_high[layer] << 8 | layers.shown_y[layer]) + rows);
}

static inline void sprites_off(void)
{
    vdc_select_control();
    io_wr(0x0002, game.vdc_control & ~SPRITES_ON);
}
static inline void sprites_on(void)
{
    vdc_select_control();
    io_wr(0x0002, game.vdc_control | SPRITES_ON);
}

/* The next split comes at `line`: as LINE() gives it. */
static inline void next_split(u16 line)
{
    game.split++;
    chip_set(CHIP_SPLIT_LINE, line);
}
