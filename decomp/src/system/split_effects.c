/* The screen splits (splits.c) that do more to the picture than scroll it: water that colors what is in it, air and
 * waves that tremble, a hall that dissolves, the windows the title and the scenes open in. */
#include "splits.h"

/* ---- water: what is in it is blue ---- */

/* The hero's sprite colors are all one blue from here down, and sprites show in every other picture only, so that they
 * seem half transparent. Below the picture's last line the colors come back. The first color of a palette is never seen
 * and stays. */
enum { HERO_COLORS = 0x101, ITS_COLORS = 15, WATER_BLUE = 0x007 };
enum { CONTROL_IN_WATER = 0x483B };          /* two masks for game.vdc_control: with sprites, without */
#define kept_low color_line
#define kept_high (color_line + 0x10)

void split_water_starts(void)
{
    color_select(HERO_COLORS);
    for (int i = ITS_COLORS; i > 0; i--) {
        kept_low[i] = io_rd(0x0404);
        kept_high[i] = io_rd(0x0405);
    }
    color_select(HERO_COLORS);
    for (int i = ITS_COLORS; i > 0; i--) {
        io_wr(0x0404, WATER_BLUE);
        io_wr(0x0405, 0);
    }
    vdc_select_control();
    io_wr(0x0002, game.vdc_control & rd(CONTROL_IN_WATER + (game.screens & 1)));
    next_split(LINE(226));
    split_end();
}

void split_water_ends(void)
{
    color_select(HERO_COLORS);
    for (int i = ITS_COLORS; i > 0; i--) {
        io_wr(0x0404, kept_low[i]);
        io_wr(0x0405, kept_high[i]);
    }
    split_end();
}

/* The hall with water in Stage 2 and others: nothing else in the picture is split. */
void split_water(void)
{
    if (game.split != 0) split_water_ends();
    else split_water_starts();
}

/* Water whose surface is at this line, not at game.raster_line: Stage 4' and Stage 5'. */
static void water_from(u16 line)
{
    switch (game.split) {
    case 0:
        next_split(line);
        split_end();
        return;
    case 1:
        split_water_starts();
        return;
    default:
        split_water_ends();
        return;
    }
}

void split_river(void)
{
    water_from(LINE(194));
}

void split_deep_river(void)
{
    water_from(LINE(217));
}

/* Stage 5, the harbor: the night sky, then the landing stages, then water. */
void split_harbor(void)
{
    switch (game.split) {
    case 0:
        split_scroll_until(LINE(48), 4);
        return;
    case 2:
        split_water_starts();
        return;
    case 3:
        split_water_ends();
        return;
    }
    band_beside(0);
    layers.shown_y_high[BAND] = layers.shown_y_high[0];
    layers.shown_y[BAND] = ROW(48);
    scroll_to_layer(BAND);
    next_split(LINE(210));
    split_end();
}

/* ---- waves: a few lines at a time, each some pixels to the side ---- */

enum { HEAT_WAVES = 0x4AA1, SEA_WAVES = 0x4EA0, WAVES = 8 };      /* how far: as many words */

/* Stage 1, the street on fire: the air trembles before the houses in 20 bands of two lines. */
void split_burning_street(void)
{
    u8 top = LINE(144) - layers.shown_shake_y;
    if (game.split == 0) {
        split_scroll_until(top, 2);
        return;
    }
    if (game.split > 20) {
        band_shows(0, 0x1B7);
        split_ends_with_band();
        return;
    }
    u8 down = layers.shown_y[1] + (game.split - 1) * 2;
    band_from_row((layers.shown_y_high[1] << 8) + down + ROW(144));
    int wave = (game.ticks >> 3) + game.split;
    set_pair(&layers.shown_x_high[BAND], &layers.shown_x[BAND],
             (layers.shown_x_high[1] << 8 | layers.shown_x[1]) + nth(HEAT_WAVES, wave % WAVES));
    scroll_to_layer(BAND);
    layers.shown_y[BAND] = game.split * 2;
    next_split(top + layers.shown_y[BAND]);
    split_end();
}

/* The last stage's sea: 16 bands, two lines high or three, which moves toward the viewer with the waves. The next one's
 * line is kept in layer 2's place. */
void split_sea(void)
{
    if (game.split == 0) {
        layers.shown_x[2] = LINE(192);
        layers.shown_x_high[2] = 0;
        split_scroll_until(LINE(192), 0);
        return;
    }
    if (game.split > 16) {
        split_ends_with_1();
        return;
    }
    band_from_row((u8)(layers.shown_y[1] + (game.split - 1) * 2));
    u8 wave = (game.frame >> 3) + game.split;
    set_pair(&layers.shown_x_high[BAND], &layers.shown_x[BAND],
             (layers.shown_x_high[1] << 8 | layers.shown_x[1]) + nth(SEA_WAVES, wave % WAVES));
    scroll_to_layer(BAND);
    add_pair(&layers.shown_x_high[2], &layers.shown_x[2], wave & 8 ? 3 : 2);
    next_split(layers.shown_x_high[2] << 8 | layers.shown_x[2]);
    split_end();
}

/* The end of the last stage: Dracula's hall goes line by line, to the side and away, and blue waves are where it was.
 * In bands of two lines first, then of eight. */
static void hall_dissolves(u8 height)
{
    if (game.split == 0) {
        split_scroll_until(LINE(2), 0);
        return;
    }
    if (game.split > 224 / height) {
        split_ends_with_1();
        return;
    }
    u8 band = game.split - 1, row = ROW(2) + band * height;
    if (dissolve[band] & 0x80) {
        u16 wave = nth(SEA_WAVES, ((game.frame >> 2) + game.split) % WAVES);
        band_from_row(0x100 | row);
        layers.shown_x[BAND] = wave;
        layers.shown_x_high[BAND] = wave >> 8;
    } else {
        band_from_row(row);
        layers.shown_x[BAND] = 0;
        layers.shown_x_high[BAND] = 1;
    }
    layers.shown_x[BAND] += dissolve[band] & 0x7F;
    scroll_to_layer(BAND);
    next_split((u8)(game.split * height) + LINE(2));
    split_end();
}

void split_dissolves(void)
{
    hall_dissolves(2);
}

void split_dissolves_coarse(void)
{
    hall_dissolves(8);
}

/* Stage 5's end, on the ghost ship: behind the deck are hills by night, and the water below mirrors them. Now
 * and then two lines of the mirror picture are a pixel or two off. */
void split_mirrored_hills(void)
{
    if (game.split == 0) {
        split_scroll_until(LINE(104), 3);
        return;
    }
    if (game.split > 11) {
        band_shows(0, ROW(128));
        split_ends_with_band();
        return;
    }
    band_shows(3, (u8)(game.split * 2 + ROW(104) - (game.split == 1 ? 2 : 0)));
    u8 wave = (game.ticks >> 3) + game.split;
    if ((wave >> 1) % 16 == 0) add_pair(&layers.shown_x_high[BAND], &layers.shown_x[BAND], (game.random & 1) + 1);
    scroll_to_layer(BAND);
    next_split((u8)(game.split * 2) + LINE(106));
    split_end();
}

/* ---- the title and the scenes: pictures that open and close ---- */

/* The title's picture opens from the middle: layer 2's height is how many lines above and below are still empty. */
enum { EMPTY_ROW = 0x168 };

static void band_is_empty(void)
{
    layers.shown_x[BAND] = layers.shown_x[0];
    layers.shown_x_high[BAND] = 1;
    band_from_row(EMPTY_ROW);
}

void split_title_opens(void)
{
    u8 closed = layers.shown_y[2];
    switch (game.split) {
    case 0:
        band_is_empty();
        scroll_to_layer(BAND);
        game.split++;
        vdc_select(CHIP_SPLIT_LINE);
        split_next_is(closed);
        return;
    case 1:
        layers.shown_x[1] = layers.shown_x[0];
        layers.shown_x_high[1] = layers.shown_x_high[0];
        set_pair(&layers.shown_y_high[1], &layers.shown_y[1], layers.shown_y[0] + closed);
        scroll_to_layer(1);
        next_split((u8)(224 - closed) + 0x40);
        split_end();
        return;
    default:
        band_is_empty();
        split_ends_with_band();
        return;
    }
}

/* The scenes' picture (layer 1) between two lines, which are in layer 5's and layer 6's height. Figures are seen in it
 * only, or below it too if layer 6 is a screen farther down. */
#define window_top layers.shown_y[5]
#define window_bottom layers.shown_y[6]

void split_scene_window(void)
{
    switch (game.split) {
    case 0:
        scroll_to_layer(0);
        sprites_off();
        game.split++;
        vdc_select(CHIP_SPLIT_LINE);
        split_next_is(window_top);
        return;
    case 1:
        scroll_to_layer(1);
        sprites_on();
        next_split(window_bottom + 0x40);
        split_end();
        return;
    default:
        if (layers.shown_y_high[6] == 0) sprites_off();
        split_ends_with(2);
        return;
    }
}

/* The same over the prologue's cart on its way: around the window are hills (layer 3) down to line 96, trees, and from
 * line 168 on the meadow (layer 4). The trees are layer 0 above the window and layer 6 below it. The window opens until
 * it covers one after the other. */
enum { HILLS = 3, MEADOW = 4, TREES = 0, TREES_BELOW = 6 };
enum { HILLS_END = 0x5F, TREES_COVERED = 0x77, MEADOW_STARTS = 0xA7, TO_THE_BOTTOM = 0xBF };

static void next_edge(u8 line)
{
    vdc_select(CHIP_SPLIT_LINE);
    split_next_is(line);
}

void split_window_on_cart(void)
{
    switch (game.split) {
    case 0:
        scroll_to_layer(HILLS);
        if (window_top > HILLS_END) {
            game.split = 1;
            next_edge(HILLS_END);
        } else {
            game.split = 2;
            next_edge(window_top);
        }
        return;
    case 1:
        scroll_to_layer(TREES);
        split_window_or_meadow();
        return;
    case 2:
        scroll_to_layer(1);
        sprites_off();
        game.split = window_bottom >= MEADOW_STARTS && window_bottom != TO_THE_BOTTOM ? 4 : 3;
        vdc_select(CHIP_SPLIT_LINE);
        if (window_bottom == TO_THE_BOTTOM) split_end();
        else split_next_is(window_bottom);
        return;
    case 3:
        scroll_to_layer(TREES_BELOW);
        sprites_on();
        game.split = 4;
        next_edge(window_bottom > MEADOW_STARTS ? window_bottom : MEADOW_STARTS);
        return;
    default:
        sprites_on();
        split_ends_with(MEADOW);
        return;
    }
}

/* Below the trees: the window, or the meadow while there is as good as no window. */
void split_window_or_meadow(void)
{
    bool window = window_top < TREES_COVERED;
    game.split = window ? game.split + 1 : 4;
    next_edge(window ? window_top : MEADOW_STARTS);
}

/* A picture from line 24 to line 168, figures in it only. Seen in no scene. */
void split_middle_window(void)
{
    switch (game.split) {
    case 0:
        sprites_off();
        split_next_at(LINE(24));
        return;
    case 2:
        band_shows(0, ROW(168));
        split_ends_with_band();
        return;
    default:
        sprites_on();
        layers.shown_y[1] = ROW(24);
        split_scroll_until(LINE(168), 1);
        return;
    }
}
