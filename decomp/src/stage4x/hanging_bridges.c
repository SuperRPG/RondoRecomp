/* The hanging bridges over the river (stage 4'): each plank the hero steps on goes down two pixels under their
 * feet, with those next to it, and comes up again a moment after they have gone on. The planks are columns of
 * tiles in the map, one object looks after a whole bridge. There are two sizes, 23 planks and 20; what state the
 * planks are in is kept in the code's own bank (so only one bridge of each size can be in sight). */
#include "objects.h"

enum { LONG_BRIDGE = 0xD8F7, LONG_PLANKS = 23, SHORT_BRIDGE = 0xD93F, SHORT_PLANKS = 20 };
/* behind a bridge's bytes, which say what planks the hero is on now: two more for each */
enum { IS_DOWN = 0x18, UP_IN = 0x30 };
enum { PLANK = 8 };                                          /* pixels */

static void bridge_set_up(u16 bridge, u8 bytes)
{
    for (int n = bytes - 1; n >= 0; n--) {
        wr(bridge + IS_DOWN + n, 0);
        wr(bridge + n, 0);
    }
}

static void step_on(u16 bridge, u8 plank)
{
    wr(bridge + plank, rd(bridge + plank) + 1);
}

/* The hero weighs on the plank under them, on the one before it and on two behind it. `felt`: so many can be the
 * one under them. */
static void bridge_feels_hero(u8 x, u16 bridge, u8 planks, u8 felt)
{
    if (hero.ground[0] == 0 && hero.ground[1] == 0 && hero.ground[2] == 0) return;
    if (obj.y[HERO] >= 0x80 || obj.y_page[HERO] != 0 || obj.y_page[x] != 0 || obj.x_page[x] != 0) return;
    u8 along = obj.x[HERO] - obj.x[x] + (planks * PLANK - PLANK) / 2;
    if (along >= felt * PLANK) return;
    u8 plank = along / PLANK;
    obj.y[HERO] += 2;
    for (int n = plank - 1; n <= plank + 2; n++) {
        if (n >= 0 && n < planks) step_on(bridge, n);
    }
}

/* ---- the long one ---- */

void hanging_bridge_works(u8 x)
{
    if (obj.state[x] == 0) {
        obj.state[x]++;
        bridge_set_up(LONG_BRIDGE, LONG_PLANKS + 1);
        return;
    }
    game.self = x;
    hanging_bridge_feels_hero(x);
    hanging_bridge_planks_move();
}

void hanging_bridge_feels_hero(u8 x)
{
    bridge_feels_hero(x, LONG_BRIDGE, LONG_PLANKS, LONG_PLANKS);
}

void hanging_bridge_planks_move(void)
{
    for (u8 plank = 0; plank < LONG_PLANKS; plank++) {
        bridge_plank_moves(plank, LONG_BRIDGE, 0xD5F6, 0xD5C8, 0xD4FC, 0xD513, 0xD52A, 0xD541);
        wr(LONG_BRIDGE + plank, 0);
    }
}

/* ---- the short one ---- */

void hanging_bridge_short_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        bridge_set_up(SHORT_BRIDGE, SHORT_PLANKS);
        return;
    }
    game.self = x;
    hanging_bridge_short_feels_hero(x);
    hanging_bridge_short_planks_move();
}

void hanging_bridge_short_feels_hero(u8 x)
{
    bridge_feels_hero(x, SHORT_BRIDGE, SHORT_PLANKS, SHORT_PLANKS - 1);     /* (not the last one) */
}

void hanging_bridge_short_planks_move(void)
{
    for (u8 plank = 0; plank < SHORT_PLANKS; plank++) {
        bridge_plank_moves(plank, SHORT_BRIDGE, 0xD825, 0xD7FD, 0xD7AD, 0xD7C1, 0xD7D5, 0xD7E9);
        wr(SHORT_BRIDGE + plank, 0);
    }
}

/* ---- a plank ---- */

/* tiles_down, tiles_up: tables of what is drawn then; the other tables: how far each plank is from the bridge's
 * middle */
void bridge_plank_moves(u8 plank, u16 bridge, u16 tiles_down, u16 tiles_up, u16 x_low, u16 x_high,
                        u16 y_low, u16 y_high)
{
    u16 stepped_on = bridge + plank, is_down = stepped_on + IS_DOWN, up_in = stepped_on + UP_IN;
    if (rd(is_down) == 0) {
        if (rd(stepped_on) == 0) return;
        bridge_plank_draws(plank, tiles_down, x_low, x_high, y_low, y_high);
        wr(up_in, 8);
        wr(is_down, rd(is_down) + 1);
        return;
    }
    if (rd(stepped_on) != 0) return;
    wr(up_in, rd(up_in) - 1);
    if (rd(up_in) != 0) return;
    bridge_plank_draws(plank, tiles_up, x_low, x_high, y_low, y_high);
    wr(is_down, 0);
}

void bridge_plank_draws(u8 plank, u16 looks, u16 x_low, u16 x_high, u16 y_low, u16 y_high)
{
    bridge_plank_place(plank, x_low, x_high, y_low, y_high);
    bridge_plank_map_cell();
    SET16(tmp[0], nth(looks, plank));
    bridge_plank_put_tiles();
}

/* Where it is on the screen: x in tmp[0], y in tmp[2]. */
void bridge_plank_place(u8 plank, u16 x_low, u16 x_high, u16 y_low, u16 y_high)
{
    SET16(tmp[0], AT_X(game.self) + (rd(x_low + plank) | rd(x_high + plank) << 8));
    SET16(tmp[2], AT_Y(game.self) + (rd(y_low + plank) | rd(y_high + plank) << 8));
}

/* The cell of the map (64 by 64) at that place, its address in tmp[5] and tmp[7]. */
void bridge_plank_map_cell(void)
{
    u16 across = PTR(tmp[0]) + (layers.x_high[0] << 8 | layers.x[0]);
    u16 down = PTR(tmp[2]) + (layers.y_high[0] << 8 | layers.y[0]);
    u16 cell = (down >> 3 & 63) << 6 | (across >> 3 & 63);
    tmp[5] = cell;
    tmp[7] = cell >> 8;
}

/* The tiles at tmp[0] (up to $FF) into the map from there down. */
void bridge_plank_put_tiles(void)
{
    u8 low;

    vdc_select_control();
    io_wr(0x0003, 0x10);                                     /* a line of the map at a time */
    vdc_select_write();
    io_wr(0x0002, tmp[5]);
    io_wr(0x0003, tmp[7]);
    vdc_select_data();
    for (u8 n = 0; (low = rd(PTR(tmp[0]) + n)) != 0xFF; n += 2) {
        io_wr(0x0002, low);
        io_wr(0x0003, rd(PTR(tmp[0]) + (u8)(n + 1)));
    }
    vdc_select_control();
    io_wr(0x0003, 0);
}
