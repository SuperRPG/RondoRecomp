/* The long stone bridge that stage 7 begins on, and the moon behind it. The hero runs to the left, and section after
 * section gives way behind them: dust falls, the deck between two pillars breaks off and sinks, tilting more and
 * more, and then the pillar crumbles too. One can still run up a deck that is falling, and stand on a pillar as it
 * goes down.
 *
 * A section is four objects in a row from right to left, 32 pixels from one to the next. Until it breaks it is a part
 * of the background, and each of them draws its cells there before they come onto the screen. */
#include "objects.h"
#include "../hero/hero.h"

enum { BRIDGE_PIECE = 0xA1, BRIDGE_DUST = 0xA2 };            /* kinds; made only once in a room */
enum { IS_GONE = 3, DECK_FALLS, PILLAR_CRUMBLES };           /* states */
enum { PILLAR_WHOLE = 4, PILLAR_BROKEN, PILLAR_LAST = 7 };   /* pictures */
enum { DECK_LEVEL = 9, DECK_TILTED, DECK_STEEP };
enum { SOUND_BREAKS = 0x86 };

#define piece_is obj.timer
enum { DECK_END, DECK, DECK_BREAKS, PILLAR };                /* the third one is where the hero sets it off */
#define piece_param obj.v3                                   /* obj.param as it was given: */
enum { IN_SECTION = 3, UNSOLID = 0x80 };                     /* which of the four; and see bridge_deck_falls */
#define piece_clock obj.v1                                   /* frames */
#define hero_left_by obj.v2                              /* pixels from the deck's middle; less than 0: to the right */
#define is_loose obj.v4

void bridge_piece_works(u8 x)
{
    /* 0 bridge_piece_set_up, 1 bridge_piece_waits, 2 bridge_breaks, 3 bridge_piece_goes, 4 bridge_deck_falls,
       5 bridge_pillar_crumbles, 6 bridge_pillar_falls */
    run_nth(0xCA69, obj.state[x], x);
}

/* The first makes the others, in the slots after its own. */
void bridge_piece_set_up(u8 x)
{
    enum { PIECES = 4 };

    object_set_up(x, NULL);
    piece_param[x] = obj.param[x];
    obj.param[x] &= 0x0F;
    piece_is[x] = obj.param[x] & IN_SECTION;
    if (piece_is[x] == DECK_END) {
        for (u8 piece = x + 1; piece < x + PIECES; piece++) {
            object_clear(piece);
            object_make(BRIDGE_PIECE, x, piece);
            obj.param[piece] = piece_param[piece] = piece_param[piece - 1] + 1;
            set_x(piece, AT_X(piece - 1) - 0x20);
        }
    }
    if (piece_is[x] == PILLAR) obj.picture[x] = PILLAR_WHOLE;
}

void bridge_piece_waits(u8 x)
{
    bridge_piece_is_drawn(x);
    if (piece_is[x] != DECK_BREAKS || distance_x(x, NULL) >= 0x24) return;
    piece_clock[x] = 0x21;
    obj.state[x]++;
}

/* Dust falls from it for half a second, then the whole section goes. */
void bridge_breaks(u8 x)
{
    piece_clock[x]--;
    if ((s8)piece_clock[x] >= 0) {
        if ((piece_clock[x] & 7) == 0) bridge_sheds_dust(x);
        return;
    }
    u8 deck = x - 1, end = x - 2, pillar = x + 1;
    obj.state[x] = IS_GONE;
    obj.state[end] = IS_GONE;
    piece_clock[x] = 0;
    piece_clock[end] = 0;
    obj.state[deck] = DECK_FALLS;
    piece_clock[deck] = 0;
    obj.state[pillar] = PILLAR_CRUMBLES;
    piece_clock[pillar] = 0x40;
}

void bridge_sheds_dust(u8 x)
{
    u8 dust;

    if (!free_slot_from_30(&dust, NULL)) return;
    object_make(BRIDGE_DUST, x, dust);
    obj.y[dust] = rd(0xCBD4 + (piece_clock[x] >> 3));
}

void bridge_piece_goes(u8 x)
{
    if (piece_clock[x] == 0) {
        piece_clock[x]++;
        return;
    }
    mark_gone(x);
    object_clear(x);
}

/* ---- the deck ---- */

/* Now the object is seen, and the deck is taken out of the background. */
static void deck_comes_loose(u8 x)
{
    enum { DECKS_GONE = 0x85 };                              /* tiles_put: one for each place on the background's map */

    obj.y[x] = 0x9A;
    obj.x[x]--;
    obj.picture[x] = DECK_LEVEL;
    tiles_put((obj.param[x] >> 2 & 3) + DECKS_GONE, 1);
    play_sound(SOUND_BREAKS);
}

static bool hero_is_right(u8 x)
{
    return way_to_hero(x) & 1;
}

/* The further it has sunk, the more it tilts, down to the right. How high the hero stands on it goes by how far to
 * the left they are. With one of the sections four of the level's tiles lose their shape, so that there is no ground
 * any more where they are shown (UNSOLID; which these are I haven't found out). */
void bridge_deck_falls(u8 x)
{
    enum { TILE_SHAPES = 0x7D6B };                           /* four of them (level/shapes.c) */

    if (is_loose[x] == 0) {
        if (piece_clock[x] == 0) {
            deck_comes_loose(x);
            if (piece_param[x] & UNSOLID) {
                for (int n = 0; n < 4; n++) wr(TILE_SHAPES + n, 0);
            }
        }
        if (piece_clock[x] == 1) is_loose[x]++;
    }
    piece_clock[x]++;
    add_speed_y(x, 2);
    object_moves_y(x);
    if ((piece_clock[x] & 0x3F) == 0) {
        obj.picture[x]++;
        if (obj.picture[x] == DECK_TILTED) obj.y[x] += 4;
        else if (obj.picture[x] == DECK_STEEP) obj.y[x] += 0x18;
    }

    if (obj.picture[x] > DECK_STEEP) {
        object_clear(x);
        return;
    }
    if (obj.picture[x] == DECK_STEEP) {
        obj.box_x[x] = 7;
        u8 height = distance_x(x, NULL);
        if (hero_is_right(x)) {
            height = -height;
        } else {
            if (height >= 0x16) height = 0x2C - height;
            if (height >= 8) height = 8;
        }
        hero_left_by[x] = height;
        tmp[8] = 0x36;
        tmp[9] = 0x3D + height;
        bridge_deck_carries_hero(x);
    } else if (obj.picture[x] == DECK_TILTED) {
        obj.box_x[x] = 7;
        bridge_deck_further_down(x);
    } else {
        obj.box_x[x] = 4;
        hero_left_by[x] = distance_x(x, NULL);
        if (hero_is_right(x)) hero_left_by[x] = -hero_left_by[x];
        int from_right_end = hero_left_by[x] + 0x3C;
        tmp[8] = 0x38;
        tmp[9] = 0x1B + ((u8)from_right_end - (from_right_end < 0x100)) / 5;
        bridge_deck_carries_hero(x);
    }
}

/* Two pixels up for every five to the left. */
void bridge_deck_further_down(u8 x)
{
    u8 distance = distance_x(x, NULL);
    hero_left_by[x] = distance < 0x20 ? distance : 0x20;
    if (hero_is_right(x)) hero_left_by[x] = -hero_left_by[x];
    u8 from_right_end = hero_left_by[x] + 0x3D;
    tmp[8] = 0x36;
    tmp[9] = 0x0E + (2 * from_right_end - 1) / 5;
    bridge_deck_carries_hero(x);
}

/* (hero_lands_on; but its ends don't push the hero away.)
 * takes tmp[8], tmp[9] */
void bridge_deck_carries_hero(u8 x)
{
    hero_lands_on(x);
    game.hero_flags &= ~(OBJECT_RIGHT | OBJECT_LEFT);
    hero.pushed = 0;
}

/* ---- the pillar at the section's left end ---- */

void bridge_pillar_crumbles(u8 x)
{
    piece_clock[x]--;
    if (piece_clock[x] == 0xFF) {
        obj.picture[x] = PILLAR_BROKEN;
        obj.state[x]++;
        piece_clock[x] = 0;
        return;
    }
    if (piece_clock[x] < 0x21 && (piece_clock[x] & 7) == 0) bridge_sheds_dust(x);
}

void bridge_pillar_falls(u8 x)
{
    u8 dust;

    if (piece_clock[x] == 0) bridge_pillar_leaves_background(x);
    add_speed_y(x, 2);
    object_moves_y(x);
    piece_clock[x]++;
    if ((piece_clock[x] & 0x3F) == 0 && obj.picture[x] < PILLAR_LAST) obj.picture[x]++;
    tmp[8] = 0x19;
    tmp[9] = 0x36;
    hero_lands_on(x);
    if ((piece_clock[x] & 7) == 0 && free_slot_from_30(&dust, NULL)) {
        object_make(BRIDGE_DUST, x, dust);
        random_next(NULL);
        u8 across = (game.random & 0x0F) + 8;
        random_next(NULL);
        u8 down = (game.random & 0x0F) + 0x18;
        add_x(dust, across);
        add_y(dust, down);
    }
    if (obj.y_page[x] != 0) object_clear(x);
}

/* ---- the pieces on the background's map: each has four rows of four cells there. tmp[8] is the row's place, and 0
 * again after the fourth ---- */

enum { CELLS = 4, NEXT_ROW = 0x40 };

/* gives tmp[8] */
void bridge_pillar_leaves_background(u8 x)
{
    enum { NOTHING = 0x0110 };

    tmp[8] = 0;
    do {
        bridge_cells_write_to(x);
        for (int n = 0; n < CELLS; n++) {
            io_wr(0x0002, (u8)NOTHING);
            io_wr(0x0003, NOTHING >> 8);
        }
        tmp[8] += NEXT_ROW;
    } while (tmp[8] != 0);
}

/* The map holds only 512 pixels of the level: what is there for a piece further out, the level itself says. */
static u8 far_cell(u8 x)
{
    enum { MAP = 512, TOP = 16 * 8 };
    int at = (layers.x_page[0] << 8 | layers.x[0]) + AT_X(x), across = ((5 - obj.param[x]) & 0x0F) * 0x20;
    return view_cell(at + (((across - at + MAP / 2) & (MAP - 1)) - MAP / 2), TOP);
}

/* Once, while the piece is still to the left of the screen, and not if it is there already. */
void bridge_piece_is_drawn(u8 x)
{
    enum { DRAWN = 0x13, STREAMED = 64 };                    /* the first cell then; the map is drawn that far out */
    enum { ROW_LISTS = 0xCDC5, ROW_CELLS = 0xCDC9, TILES = 0xCDD1, COLORS = 0xB1 };

    tmp[8] = 0;
    bridge_cells_read_from(x);
    u8 there = io_rd(0x0002);
    io_read(0x0003);
    s16 at = seen_at(AT_X(x));
    if (view.on && view_cell && AT_X(x) < -STREAMED) there = far_cell(x);
    if (there == DRAWN || at < -0x80 || at >= 0) return;
    u8 row = rd(ROW_LISTS + piece_is[x]);
    tmp[8] = 0;
    do {
        bridge_cells_write_to(x);
        u8 tile = rd(ROW_CELLS + row++);
        for (int n = 0; n < CELLS; n++) {
            io_wr(0x0002, rd(TILES + tile++));
            io_wr(0x0003, COLORS);
        }
        tmp[8] += NEXT_ROW;
    } while (tmp[8] != 0);
}

/* takes tmp[8] */
void bridge_cells_write_to(u8 x)
{
    vdc_select_write();
    bridge_cells_at(x);
}

/* takes tmp[8] */
void bridge_cells_read_from(u8 x)
{
    vdc_select_read();
    bridge_cells_at(x);
}

/* takes tmp[8] */
void bridge_cells_at(u8 x)
{
    enum { TOP_ROW = 0x0400 };                               /* the 17th of the map */
    io_wr(0x0002, ((5 - obj.param[x]) & 0x0F) * CELLS | tmp[8]);
    io_wr(0x0003, TOP_ROW >> 8);
    vdc_select_data();
}

/* ---- the dust ---- */

void bridge_dust_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 0x0D;
        obj.speed_y[x]--;
        return;
    }
    object_moves(x);
    if (animation_ended(x, 0xCE0E)) object_clear(x);
}

/* ---- the moon: it goes down to the right, a pixel in 256 frames, sixteen pixels in all ---- */

#define moon_pixels obj.v1

void moon_s7_works(u8 x)
{
    enum { MOVES = 1 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 0x45;
        moon_pixels[x] = 0x10;
        obj.speed_x_part[x] = 1;
        obj.speed_y_part[x] = 1;
        return;
    }
    if (obj.state[x] != MOVES) return;
    object_moves(x);
    if (--obj.timer[x] == 0xFF && (s8)--moon_pixels[x] < 0) obj.state[x]++;
}
