/* Builds the sprite table: every object's picture, piece by piece, into video RAM at $1000. */
#include <stdlib.h>

#include "view.h"
#include "lifted.h"

enum {
    SLOTS = 0x58, ENTRIES = 0x3F,                    /* (one of the 64 stays free) */
    FLASHING = 0x10, OVERRIDE = 0x80, ADD = 0x40,    /* A_2B18: its palette in place of the pieces', or added */
    BELOW_SCREEN = 0x130, RIGHT_OF_SCREEN = 0x120,   /* as sprites count: 64 down, 32 right */
    LEAST_X = 0x81A1, MIRROR = 0x819F, PICTURES = 0x81A3, ORDERS = 0x81B5,       /* tables, in $72 */
    HUD = 0x57, WEAPON_ICON = 0x56, BOSS_BAR = 0x55, HUD_TYPE = 5, BAR_FROM = 216,
};

static bool table_full;                              /* what follows goes to the port's own list */

/* What is fixed to the screen's sides goes to the picture's: how far to the right. (Its pieces are marked with a
 * bit the video chip has no use for: shown past the room's walls too.) */
enum { TO_THE_SIDES = 0x10, MOON = 0xA2 };
static bool of_the_picture(u8 x) { return view.on && (x >= BOSS_BAR || (A_2750[x] == 0 && x > 4)); }
static int moved_out(u8 x)
{
    if (x == HUD || x == WEAPON_ICON) return -view.side_left;
    if (x == BOSS_BAR && A_2A10[x] == HUD_TYPE && AT_X(x) >= BAR_FROM - 8 && AT_X(x) < 256 + 64) return view.side_right;
    if (A_2750[x] == 0 && x > 4) return (view.side_right - view.side_left) / 2;               /* the stage's title */
    if ((A_2F38[x] & 0x7F) == 1) return view.riding;
    if (A_2750[x] == MOON) return -view.gone;
    return 0;
}

/* Some rooms have the moon a second time, a screen further on, for when the camera has gone on into the next: only
 * the one nearer the middle is shown. */
enum { FURTHEST_LAYER = 0x87 };
static bool second_moon(u8 x)
{
    if (A_2F38[x] != FURTHEST_LAYER) return false;
    for (u8 k = 0x10; k < BOSS_BAR; k++)
        if (k != x && A_2750[k] == A_2750[x] && A_2F38[k] == FURTHEST_LAYER && AT_Y(k) == AT_Y(x) && abs(AT_X(k) - AT_X(x)) == 256)
            return abs(AT_X(k) - 128) < abs(AT_X(x) - 128);
    return false;
}

static int round_from;                               /* the next one round, this far from the object itself */

/* The object, and in a wide picture the next ones round. True when the table is full. */
static bool draw(u8 x)
{
    const Round *r = &rounds[x];
    round_from = 0;
    if (view.on && second_moon(x)) return false;
    if (!view.on || r->every == 0 || r->kind != A_2750[x]) return f_72_8066_b1f5(x);
    int at = AT_X(x), camera = (B_3E96 & 15) << 8 | B_3E08;
    if (at + camera < r->end) f_72_8066_b1f5(x);
    long spent = accesses;                           /* (the others take the game no time) */
    for (int way = -1; way <= 1; way += 2)
        for (int d = way * r->every; at + d >= -64 - view.left && at + d < 256 + 64 + view.right; d += way * r->every) {
            round_from = d;
            if (at + d + camera < r->end) f_72_8066_b1f5(x);
        }
    round_from = 0;
    accesses = spent;
    return false;
}

void f_72_8000_9c8f(void)
{
    if (view_camera_moved) view_camera_moved(false);
    if (sprites_come) sprites_come(-1);
    table_full = false;
    f_69_5B64_1290();
    io_wr(0x0003, 0);
    f_69_5B61_2b82();
    io_wr(0x0002, 0);
    io_wr(0x0003, 0x10);
    f_69_5B59_e653();
    B_2017 = ENTRIES;
    /* the slots in one of the orders kept, so that what doesn't fit changes from frame to frame */
    u8 order = B_209E << 1;
    B_2012 = rd(ORDERS + order);
    B_2013 = rd(ORDERS + 1 + order);
    u8 at = 0;
    for (B_2015 = SLOTS; B_2015 != 0; B_2015--) {
        u8 x = rd(PTR(B_2012) + at);
        B_20DA = ++at;
        if (A_2A68[x] == 0 || (A_2B18[x] & FLASHING && !((x ^ B_2032) & 1))) continue;
        B_20D9 = x;
        long spent = accesses;
        if (draw(x)) return;
        if (table_full || beyond_the_game(x)) accesses = spent;
    }
    if (table_full || B_2017 == 0) return;
    for (int left = B_2017; left >= 0; left--)
        for (int word = 0; word < 4; word++) {
            io_wr(0x0002, 0);
            io_wr(0x0003, 0);
        }
}

/* One object's pieces, each of six bytes: size, Y (signed), X (signed), pattern's low byte, its high bits (4-6)
 * with palette and priority. True when the table is full. */
bool f_72_8066_b1f5(u8 x)
{
    if (sprites_come) sprites_come(x);
    int at_y = AT_Y(x) + 0x40, at_x = AT_X(x) + 0x20 + (view.on ? moved_out(x) + round_from : 0);
    bool negative, to_the_sides = of_the_picture(x);
    int left = to_the_sides ? view.side_left : view.left, right = to_the_sides ? view.side_right : view.right;
    B_2008 = at_y;
    B_2009 = at_y >> 8;
    B_200A = at_x;
    B_200B = at_x >> 8;
    B_200D = A_2AC0[x];
    B_2014 = A_2FE8[x];
    B_200E = A_2B18[x];
    B_200F = B_200E & 0x0F;
    u8 type = A_2A10[x] << 1, picture = A_2A68[x];
    B_2000 = rd(PICTURES + type);
    B_2001 = rd(PICTURES + 1 + type);
    if (picture >> 7) B_2001++;
    B_2010 = rd(PTR(B_2000) + (u8)(picture << 1));
    B_2011 = rd(PTR(B_2000) + (u8)((picture << 1) + 1));
    B_2016 = rd(PTR(B_2010));
    negative = (s8)B_2016 < 0;
    if (B_2016 == 0) return negative;
    if (++B_2010 == 0) B_2011++;
    do {
        u16 piece = PTR(B_2010);
        B_2000 = rd(piece);
        int py = (s8)rd(piece + 1) + at_y;
        B_2007 = py;
        B_2006 = py >> 8;
        if (py >= 0 && py < BELOW_SCREEN) {
            u8 wide = B_2000 & 1, offset = rd(piece + 2);
            if (B_200D != 0) {
                B_2000 ^= 8;
                offset = rd(MIRROR + wide) - offset;
            }
            int px = (s8)offset + at_x;
            B_2005 = px;
            B_2004 = px >> 8;
            if (px >= rd(LEAST_X + wide) - left && px < RIGHT_OF_SCREEN + right) {
                B_2003 = rd(piece + 3);
                u8 rest = rd(piece + 4);
                B_2002 = (rest & 0x70) >> 4;
                B_2001 = (B_200E & OVERRIDE ? (rest & 0x80) | B_200F : B_200E & ADD ? (rest + B_200F) & 0x8F : rest & 0x8F) ^ (B_2014 & 0x80);
                if (to_the_sides) B_2001 |= TO_THE_SIDES;
                if (table_full) {
                    vdc_more_sprite(py, px, B_2002 << 8 | B_2003, B_2000 << 8 | B_2001);
                } else {
                    for (int word = 3; word >= 0; word--) {
                        io_wr(0x0002, A_2000[word * 2 + 1]);
                        io_wr(0x0003, A_2000[word * 2]);
                    }
                    B_2017--;
                    negative = (s8)B_2017 < 0;
                    if (negative) {
                        if (!view.on) return true;
                        table_full = true;
                    }
                }
            }
        }
        int next = PTR(B_2010) + 5;
        B_2010 = next;
        B_2011 = next >> 8;
        B_2016--;
        negative = (s8)B_2016 < 0;
    } while (B_2016 != 0);
    return negative;
}
