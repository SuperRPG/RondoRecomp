/* The last picture of the prologue: Richter raises his arm for the Grand Cross. A pillar of light bursts out of the
 * ground around him, and crosses rise past him from the bottom of the screen, over and over. */
#include "objects.h"

/* Kind $1F: the light. The picture's stages are pages of the background, one after another; LAST stays. */
enum { LIGHT_PAGES = 0x8284, LIGHT_TILES = 0x18, LAST = 0x0A };
void cross_light_bursts(u8 x)
{
    tiles_put((game.ticks & 3) + LIGHT_TILES, 7);
    if (obj.state[x] == 0) {
        colors_animate_0(0x1A);
        obj.timer[x] = 6;
        layers.x_high[0]++;
        layers.y_high[0]++;
        layers.y[0]--;
        obj.state[x]++;
        return;
    }
    if (obj.state[x] == LAST || timer_runs(x)) return;
    u16 page = nth(LIGHT_PAGES, obj.state[x]);
    layers.x_high[0] = page;
    layers.y_high[0] = page >> 8;
    obj.timer[x] = 6;
    obj.state[x]++;
}

/* Kind $1E, in the slots 0 to 4: a cross, each with a picture and a speed of its own. */
enum { CROSS_SPEEDS = 0x82D5, CROSS_PALETTES = 0x82DA, CROSS_PICTURE = 0x72 };
void grave_cross_rises(u8 x)
{
    if (obj.state[x] == 0) {
        obj.speed_y[x] = rd(CROSS_SPEEDS + x);
        obj.sheet[x] = 3;
        obj.picture[x] = CROSS_PICTURE + x;
        obj.state[x]++;
        return;
    }
    obj.palette[x] = rd(CROSS_PALETTES + ((u8)(x + game.ticks) >> 2 & 1));
    object_moves(x);
    /* half a screen above the top: up from the bottom again */
    if ((s8)obj.y_page[x] < 0 && obj.y[x] < 0x80) obj.y_page[x] = 1;
}
