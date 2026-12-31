/* What the ground is at a place: the background map's cell there, and the shape its tile stands for. */
#include "objects.h"

enum { SHAPE_PAGES = 0x7D00, NO_SHAPE = 0x80, SLOPES = 0x80, SLOPES_END = 0x9C, STREAMED = 64 };

/* The place is on the screen: tmp[0]/1 across, tmp[2]/3 down. Gives the shape, and where in the cell it is.
 * The map in video RAM is 512 pixels a side and holds the level to 64 pixels past the screen; further out the
 * level itself is asked. */
u8 ground_shape_at(u16 table1, bool *r_n)
{
    int at = (s16)PTR(tmp[0]);
    int across = PTR(tmp[0]) + (layers.x_high[0] << 8 | layers.x[0]), down = PTR(tmp[2]) + (layers.y_high[0] << 8 | layers.y[0]);
    bool far = view.on && view_cell && (at < -STREAMED || at >= 256 + STREAMED);
    tmp[0] = across & 7;
    tmp[2] = down & 7;
    u16 cell = (down & 0x1F8) << 3 | (across & 0x1FF) >> 3;
    tmp[4] = across;
    tmp[5] = cell;
    tmp[7] = cell >> 8;
    tmp[6] = tmp[5];
    vdc_select_read();
    io_wr(0x0002, tmp[5]);
    io_wr(0x0003, tmp[7]);
    vdc_select_data();
    tmp[8] = io_rd(0x0002);
    u8 page = io_rd(0x0003) & 7;
    if (far) {
        u16 entry = view_cell(((layers.x_page[0] & 15) << 8 | layers.x[0]) + at, ((layers.y_page[0] & 15) << 8 | layers.y[0]) + down - (layers.y_high[0] << 8 | layers.y[0]));
        if (entry == 0xFFFF) entry = 0;
        tmp[8] = entry;
        page = entry >> 8 & 7;
    }
    tmp[9] = page;
    if (rd(SHAPE_PAGES + page) & NO_SHAPE) {
        if (r_n) *r_n = false;
        return 0;
    }
    tmp[9] = rd(SHAPE_PAGES + page) + (SHAPE_PAGES >> 8);
    u8 shape = rd(PTR(tmp[8]));
    if (shape < SLOPES || shape >= SLOPES_END) {
        if (r_n) *r_n = shape < SLOPES ? false : (s8)(shape - SLOPES_END) < 0;
        return shape;
    }
    u8 y = (shape - SLOPES) << 1;
    tmp[4] = rd(table1 + y);
    tmp[5] = rd(table1 + 1 + y);
    Regs r = call_regs(PTR(tmp[4]), (Regs){.y = y, .a = shape});
    if (r_n) *r_n = r.n;
    return 0x81;
}
