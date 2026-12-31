/* Walls, statues and other pieces of the background that break: each hit makes chips fly and changes how the piece
 * looks, and the last one leaves what was in it. game.switches keeps a bit for each, so what is broken stays broken
 * when the hero comes back to the room. Also the chips. */
#include "objects.h"

#define cannot_be_hit obj.v11
#define hits_taken obj.timer
#define record_at obj.v1                                     /* where in `records` its own is: 16 bytes for each */
enum { HITS, BOX_W, BOX_H, PICTURE, BREAKS_BY, BECOMES, MOVES };

static void draw_it(u8 x, u16 records, u8 hits)
{
    draw_picture(rd(records + PICTURE + record_at[x]) + hits, 0);
}

/* Far enough outside the screen above or below that nothing of it is in the background's map. */
static bool far_above_or_below(u8 x)
{
    switch (obj.y_page[x]) {
    case 0: return false;
    case 0xFF: return obj.y[x] < 0xC0;
    case 1: return obj.y[x] >= 0x40;
    default: return true;
    }
}

/* `harms`: a row for each way of breaking (BREAKS_BY), and in it for each kind that may hit it whether that counts. */
void breakable_works(u8 x, u16 records, u16 harms)
{
    if (obj.state[x] == 0) {
        if (game.switches & switch_bit(obj.param[x])) {
            object_clear(x);
            return;
        }
        object_set_up(x, NULL);
        record_at[x] = obj.param[x] << 4;
        obj.box_w[x] = rd(records + BOX_W + record_at[x]);
        obj.box_h[x] = rd(records + BOX_H + record_at[x]);
        draw_it(x, records, hits_taken[x]);
        return;
    }
    bool across = SEEN_PAGE(x) != 0;
    if (!across && far_above_or_below(x)) return;
    if (across || obj.y_page[x] != 0) draw_it(x, records, hits_taken[x]);      /* it is just scrolling in */

    u8 row = rd(records + BREAKS_BY + record_at[x]) << 4;
    if (rd(harms + (u8)(row + obj.hit_by[x])) == 0) return;
    cannot_be_hit[x] = 0x18;
    draw_it(x, records, hits_taken[x] + 1);
    breakable_breaks(x, records);
}

/* (six stages have a copy that calls what the others have written out) */
void breakable_s3_works(u8 x, u16 records, u16 harms)
{
    breakable_works(x, records, harms);
}

/* A chip, or a drop of water: obj.timer says which picture, obj.v1 which way it flies. */
void chip_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = rd(0xA97E + obj.timer[x]);
        u8 way = obj.v1[x] << 2;
        set_speed_x(x, rd16(0xA95E + way));
        set_speed_y(x, rd16(0xA960 + way));
        return;
    }
    if ((s8)obj.y_page[x] > 0) {
        object_clear(x);
        return;
    }
    gravity(x);
    object_moves(x);
}

/* Stage 6: it goes to pieces all at once, as many chips as there are free slots for, and leaves glittering money at a
 * fixed place of the room. */
void wall_crumbles(u8 x, u16 places)
{
    enum { CHIP = 0x9A, GLITTERING_MONEY = 0x88, MONEY_X = 0x20C, MONEY_Y = 0xA8 };
    u8 chip;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    for (;;) {
        u8 place = (obj.timer[x] & 7) << 1;
        obj.speed_x[x] = rd(places + place);
        obj.speed_y[x] = rd(places + 1 + place);
        object_moves(x);
        obj.timer[x]++;
        if (!free_slot_from_30(&chip, NULL)) break;
        object_make(CHIP, x, chip);
        obj.timer[chip] = 1;
        random_next(NULL);
        obj.v1[chip] = game.random & 7;
    }
    obj.kind[x] = GLITTERING_MONEY;
    obj.state[x] = 0;
    obj.speed_x[x] = 0;
    obj.speed_y[x] = 0;
    set_x(x, MONEY_X - (layers.x_page[0] << 8 | layers.x[0]));
    obj.y[x] = MONEY_Y;
}
