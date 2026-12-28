/* What the ground is at a place: the background map's cell there, and the shape its tile stands for. */
#include "view.h"
#include "lifted.h"

enum { SHAPE_PAGES = 0x7D00, NO_SHAPE = 0x80, SLOPES = 0x80, SLOPES_END = 0x9C, STREAMED = 64 };

/* The place is on the screen: B_2000/1 across, B_2002/3 down. Gives the shape, and where in the cell it is.
 * The map in video RAM is 512 pixels a side and holds the level to 64 pixels past the screen; further out the
 * level itself is asked. */
u8 f_6B_967F_80e4(u16 table1, u16 table2, u8 *r_y, bool *r_n)
{
    int at = (s16)PTR(B_2000);
    int across = PTR(B_2000) + (B_3E10 << 8 | B_3E08), down = PTR(B_2002) + (B_3E28 << 8 | B_3E20);
    bool far = view.on && view_cell && (at < -STREAMED || at >= 256 + STREAMED);
    B_2000 = across & 7;
    B_2002 = down & 7;
    u16 cell = (down & 0x1F8) << 3 | (across & 0x1FF) >> 3;
    B_2004 = across;
    B_2005 = cell;
    B_2007 = cell >> 8;
    B_2006 = B_2005;
    f_69_5B5D_0a90();
    io_wr(0x0002, B_2005);
    io_wr(0x0003, B_2007);
    f_69_5B59_e653();
    B_2008 = io_rd(0x0002);
    u8 page = io_rd(0x0003) & 7;
    if (far) {
        u16 entry = view_cell(((B_3E96 & 15) << 8 | B_3E08) + at, ((B_3E8E & 15) << 8 | B_3E20) + down - (B_3E28 << 8 | B_3E20));
        if (entry == 0xFFFF) entry = 0;
        B_2008 = entry;
        page = entry >> 8 & 7;
    }
    B_2009 = page;
    u8 shape, y = page;
    if (rd(SHAPE_PAGES + page) & NO_SHAPE) {
        shape = 0;
        if (r_y) *r_y = y;
        if (r_n) *r_n = false;
        return shape;
    }
    B_2009 = rd(SHAPE_PAGES + page) + (SHAPE_PAGES >> 8);
    shape = rd(PTR(B_2008));
    if (shape < SLOPES || shape >= SLOPES_END) {
        if (r_y) *r_y = y;
        if (r_n) *r_n = shape < SLOPES ? false : (s8)(shape - SLOPES_END) < 0;
        return shape;
    }
    y = (shape - SLOPES) << 1;
    B_2004 = rd(table1 + y);
    B_2005 = rd(table2 + y);
    Regs r = call_regs(PTR(B_2004), (Regs){.y = y, .a = shape});
    if (r_y) *r_y = r.y;
    if (r_n) *r_n = r.n;
    return 0x81;
}
