/* Builds the sprite table: every object's picture, piece by piece, into video RAM at $1000. */
#include <stdlib.h>

#include "objects.h"

enum {
    ENTRIES = 0x3F,                    /* (one of the 64 stays free) */
    FLASHING = 0x10, OVERRIDE = 0x80, ADD = 0x40,    /* obj.palette: its palette in place of the pieces', or added */
    BELOW_SCREEN = 0x130, RIGHT_OF_SCREEN = 0x120,   /* as sprites count: 64 down, 32 right */
    LEAST_X = 0x81A1, MIRROR = 0x819F, PICTURES = 0x81A3, ORDERS = 0x81B5,       /* tables, in $72 */
    PIECE_TAKES = 80,                                /* cycles, beyond what one that isn't seen takes */
    HUD = 0x57, WEAPON_ICON = 0x56, BOSS_BAR = 0x55, HUD_TYPE = 5, BAR_FROM = 216,
    GAME_OVER_MODE = 7,                              /* (game.mode) */
};

static bool table_full;                              /* what follows goes to the port's own list */
bool (*hero_looks)(u8 x, HeroLook *look);
bool (*port_picture)(u8 sheet, u8 picture, bool left, HeroLook *look);

/* What is fixed to the screen's sides goes to the picture's: how far to the right. (Its pieces are marked with a
 * bit the video chip has no use for: shown past the room's walls too.) */
enum { TO_THE_SIDES = 0x10, MOON = 0xA2 };
/* the stage's title, and the letters of GAME OVER */
static bool in_the_middle(u8 x) { return obj.kind[x] == 0 && obj.sheet[x] < GUEST_SHEET && (x > 4 || game.mode == GAME_OVER_MODE); }
static bool of_the_picture(u8 x) { return view_drawn.on && (x >= BOSS_BAR || in_the_middle(x)); }
static int moved_out(u8 x)
{
    if (x == HUD || x == WEAPON_ICON) return -view_drawn.side_left;
    if (x == BOSS_BAR && obj.sheet[x] == HUD_TYPE && AT_X(x) >= BAR_FROM - 8 && AT_X(x) < 256 + 64) return view_drawn.side_right;
    if (in_the_middle(x)) return (view_drawn.side_right - view_drawn.side_left) / 2;
    if ((obj.layer[x] & 0x7F) == 1) return view_drawn.riding;
    if (obj.kind[x] == MOON) return -view_drawn.gone;
    return 0;
}

/* Some rooms have the moon a second time, a screen further on, for when the camera has gone on into the next: only
 * the one nearer the middle is shown. */
enum { FURTHEST_LAYER = 0x87 };
static bool second_moon(u8 x)
{
    if (obj.layer[x] != FURTHEST_LAYER) return false;
    for (u8 k = 0x10; k < BOSS_BAR; k++)
        if (k != x && obj.kind[k] == obj.kind[x] && obj.layer[k] == FURTHEST_LAYER && AT_Y(k) == AT_Y(x) && abs(AT_X(k) - AT_X(x)) == 256)
            return abs(AT_X(k) - 128) < abs(AT_X(x) - 128);
    return false;
}

static int round_from;                               /* the next one round, this far from the object itself */

/* The object, and in a wide picture the next ones round. True when the table is full. */
static bool draw(u8 x)
{
    const Round *r = &rounds[x];
    round_from = 0;
    if (view_drawn.on && second_moon(x)) return false;
    if (!view_drawn.on || r->every == 0 || r->kind != obj.kind[x]) return object_puts_sprites(x);
    int at = AT_X(x), camera = (layers.x_page[0] & 15) << 8 | layers.x[0];
    if (at + camera < r->end) object_puts_sprites(x);
    Spent spent = spent_so_far();                    /* (the others take the game no time) */
    for (int way = -1; way <= 1; way += 2)
        for (int d = way * r->every; at + d >= -64 - view_drawn.left && at + d < 256 + 64 + view_drawn.right; d += way * r->every) {
            round_from = d;
            if (at + d + camera < r->end) object_puts_sprites(x);
        }
    round_from = 0;
    takes_no_more_than(spent);
    return false;
}

void sprites_build(void)
{
    if (view_camera_moved) view_camera_moved(false);
    if (sprites_come) sprites_come(-1);
    table_full = false;
    vdc_select_control();
    io_wr(0x0003, 0);
    vdc_select_write();
    io_wr(0x0002, 0);
    io_wr(0x0003, 0x10);
    vdc_select_data();
    arg[7] = ENTRIES;
    /* the slots in one of the orders kept, so that what doesn't fit changes from frame to frame */
    u8 order = game.sprite_order << 1;
    arg[2] = rd(ORDERS + order);
    arg[3] = rd(ORDERS + 1 + order);
    u8 at = 0;
    for (arg[5] = SLOTS; arg[5] != 0; arg[5]--) {
        u8 x = rd(PTR(arg[2]) + at);
        game.other = ++at;
        if (obj.picture[x] == 0 || (obj.palette[x] & FLASHING && !((x ^ game.ticks) & 1))) continue;
        game.self = x;
        Spent spent = spent_so_far();
        if (draw(x)) return;
        if (table_full || (view_drawn.on && is_beyond_the_game(x))) takes_no_more_than(spent);
    }
    /* (with one entry left the game keeps what it held before) */
    if (table_full || (arg[7] == 0 && !view_drawn.on && !view_drawn.scene)) return;
    for (int left = arg[7]; left >= 0; left--)
        for (int word = 0; word < 4; word++) {
            io_wr(0x0002, 0);
            io_wr(0x0003, 0);
        }
}

/* The hero as another one (view.h), or a picture of the port's own: one entry. True when the table is full. */
enum { HERO_SHEET = 0, WHIP_COLORS = 1 };                            /* a piece's palette: it is the whip's */
static bool puts_port_picture(u8 slot, const HeroLook *look, u8 as, int at_x, int at_y)
{
    u16 pattern = VDC_PAINTED | look->picture, attr = VDC_ATTR_PAINTED | as | (obj.left[slot] ? 0x0800 : 0);
    int y = at_y + look->y, x = at_x + look->x;
    if (y < 0 || y >= BELOW_SCREEN) return false;
    if (table_full) {
        vdc_more_sprite(y, x, pattern, attr);
        return false;
    }
    u16 words[4] = {y, x, pattern, attr};
    for (int n = 0; n < 4; n++) {
        io_wr(0x0002, words[n]);
        io_wr(0x0003, words[n] >> 8);
    }
    if ((s8)--arg[7] >= 0) return false;
    if (!view_drawn.on && !view_drawn.scene) return true;
    table_full = true;
    return false;
}

/* One object's pieces, each of six bytes: size, Y (signed), X (signed), pattern's low byte, its high bits (4-6)
 * with palette and priority. True when the table is full. */
bool object_puts_sprites(u8 x)
{
    if (sprites_come) sprites_come(x);
    int at_y = AT_Y(x) + 0x40, at_x = AT_X(x) + 0x20 + (view_drawn.on ? moved_out(x) + round_from : 0);
    bool negative, to_the_sides = of_the_picture(x);
    int left = to_the_sides ? view_drawn.side_left : view_drawn.left, right = to_the_sides ? view_drawn.side_right : view_drawn.right;
    tmp[8] = at_y;
    tmp[9] = at_y >> 8;
    tmp[0xA] = at_x;
    tmp[0xB] = at_x >> 8;
    tmp[0xD] = obj.left[x];
    arg[4] = obj.behind[x];
    tmp[0xE] = obj.palette[x];
    tmp[0xF] = tmp[0xE] & 0x0F;
    HeroLook look = {0};
    u8 sheet = obj.sheet[x];
    if (sheet >= GUEST_SHEET) {
        if (!port_picture || !port_picture(sheet, obj.picture[x], tmp[0xD] != 0, &look)) return false;
        return puts_port_picture(x, &look, 0x80 | tmp[0xF], at_x, at_y);
    }
    bool of_a_pair = guests_ready && file_page_has_pair(x);
    u8 type = sheet << 1, picture = obj.picture[x];
    tmp[0] = rd(PICTURES + type);
    tmp[1] = rd(PICTURES + 1 + type);
    if (picture >> 7) tmp[1]++;
    arg[0] = rd(PTR(tmp[0]) + (u8)(picture << 1));
    arg[1] = rd(PTR(tmp[0]) + (u8)((picture << 1) + 1));
    arg[6] = rd(PTR(arg[0]));
    negative = (s8)arg[6] < 0;
    if (arg[6] == 0) return negative;
    if (++arg[0] == 0) arg[1]++;
    bool as_another = hero_looks && obj.sheet[x] == HERO_SHEET && hero_looks(x, &look);
    if (as_another && look.picture) {
        u8 first = rd(PTR(arg[0]) + 4) & 0x80;
        u8 as = (first | (tmp[0xE] & (OVERRIDE | ADD) ? tmp[0xF] : 0)) ^ (arg[4] & 0x80);
        if (puts_port_picture(x, &look, as, at_x, at_y)) return true;
    }
    do {
        u16 piece = PTR(arg[0]);
        bool body = as_another && (rd(piece + 4) & 0x0F) != WHIP_COLORS;
        if (look.picture && (body || look.without_whip)) goto next_piece;
        u8 palette;
        if (of_a_pair && !file_page_shows_piece(rd(piece + 4) & 0x0F, &palette)) goto next_piece;
        tmp[0] = rd(piece);
        int py = (s8)rd(piece + 1) + at_y;
        tmp[7] = py;
        tmp[6] = py >> 8;
        if (py >= 0 && py < BELOW_SCREEN) {
            u8 wide = tmp[0] & 1, offset = rd(piece + 2);
            if (tmp[0xD] != 0) {
                tmp[0] ^= 8;
                offset = rd(MIRROR + wide) - offset;
            }
            int px = (s8)offset + at_x;
            tmp[5] = px;
            tmp[4] = px >> 8;
            if (px >= rd(LEAST_X + wide) - left && px < RIGHT_OF_SCREEN + right) {
                tmp[3] = rd(piece + 3);
                u8 rest = rd(piece + 4);
                if (of_a_pair) rest = (rest & 0xF0) | palette;
                tmp[2] = (rest & 0x70) >> 4;
                tmp[1] = (tmp[0xE] & OVERRIDE ? (rest & 0x80) | tmp[0xF] : tmp[0xE] & ADD ? (rest + tmp[0xF]) & 0x8F : rest & 0x8F) ^ (arg[4] & 0x80);
                if (to_the_sides) tmp[1] |= TO_THE_SIDES;
                if (body) tmp[1] |= VDC_ATTR_RECOLORED;
                if (table_full) {
                    vdc_more_sprite(py, px, tmp[2] << 8 | tmp[3], tmp[0] << 8 | tmp[1]);
                } else {
                    takes(PIECE_TAKES);
                    for (int word = 3; word >= 0; word--) {
                        io_wr(0x0002, tmp[word * 2 + 1]);
                        io_wr(0x0003, tmp[word * 2]);
                    }
                    arg[7]--;
                    negative = (s8)arg[7] < 0;
                    if (negative) {
                        if (!view_drawn.on && !view_drawn.scene) return true;
                        table_full = true;
                    }
                }
            }
        }
    next_piece:;
        int next = PTR(arg[0]) + 5;
        arg[0] = next;
        arg[1] = next >> 8;
        arg[6]--;
        negative = (s8)arg[6] < 0;
    } while (arg[6] != 0);
    return negative;
}
