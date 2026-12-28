/* Things the game keeps few of and moves round from one side of its screen to the other: rain, a row of
 * pillars, what drifts by. A wider picture shows more than one of each (goes_round, view.h). */
#include "objects.h"

Round rounds[0x58];

void goes_round_until(u8 x, int every, int level_end)
{
    rounds[x] = (Round){.kind = obj.kind[x], .every = every, .end = level_end};
}

/* The bridge's pillars: three of them, 128 pixels apart, for as many as it has. None past the level's 0780. */
enum { PILLARS_END = 0x0780, PILLARS_ROUND = 3 * 128, PILLAR = 2 };

void bridge_pillar_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    int in_level = obj.x[x] + layers.x[0];
    tmp[0] = in_level;
    u8 page = obj.x_page[x] + layers.x_page[0] + (in_level >> 8);
    obj.picture[x] = page >= PILLARS_END >> 8 && (s8)in_level < 0 && !view.on ? 0 : PILLAR;
    goes_round_until(x, PILLARS_ROUND, PILLARS_END);
    s8 camera_moved = layers.moved_x[0];
    int at = AT_X(x);
    if (camera_moved < 0 && at >= 0x120 && at < 0x200) set_x(x, (at + 0x80 & 0xFF) - 0x100);
    if (camera_moved > 0 && at >= -0x100 && at < -0x20) set_x(x, (at + 0x80 & 0xFF) + 0x100);
}

/* What drifts by far behind, once every two screens. */
void drifts_by_far_off(u8 x)
{
    scenery_stands(x);
    obj.palette[x] = 0x87;
    obj.flags[x] |= 2;
    if (AT_X(x) >= 0x180 && AT_X(x) < 0x200) obj.x_page[x] = 0xFF;
    goes_round(x, 512);
}

void sea_speck_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.palette[x] = 0x10;
        obj.behind[x] = 0x80;
        obj.timer[x] = x & 3;
        obj.y[x] = rd(0xD9E2 + (u8)(x - 0x48));
        return;
    }
    if (obj.param[x] == 0) {
        u8 speed = (obj.timer[x] & 3) << 1;
        obj.speed_x_part[x] = rd(0xDA5A + speed);
        obj.speed_x[x] = rd(0xDA5B + speed);
        object_moves_x(x);
    }
    moves_up_and_down_with_ship(x);
    if (AT_X(x) >= -0x100 && AT_X(x) < -0x80) obj.x_page[x] = 1;
    goes_round(x, 512);
}

/* The rain in the forest: a drop starts over at its top, somewhere else. */
void raindrop_falls(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = 0xE8;
        obj.speed_y[x] = 0x0C;
        return;
    }
    if (obj.state[0x10] < 4 || obj.param[x] != 0) return;
    if (obj.timer[x] == 0) {
        obj.timer[x]++;
        obj.picture[x] = 0x1D;
        return;
    }
    goes_round(x, 256);
    object_moves(x);
    if ((s8)obj.x[x] < 0 && (s8)obj.x_page[x] < 0) {
        obj.x_page[x]++;
        random_next(NULL);
        obj.x[x] = (game.random & 0x0F) + obj.x[x];
    }
    if ((s8)obj.y[x] < 0 || obj.y_page[x] == 0) return;
    obj.y_page[x]--;
    random_next(NULL);
    tmp[0] = game.random & 0x0F;
    obj.y[x] -= tmp[0];
}
