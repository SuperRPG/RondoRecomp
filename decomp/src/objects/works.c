/* The table of what each kind of object does, which every stage has its own of; and small steps and questions that
 * objects of a few stages have in common (states.c has those of nearly all). */
#include <stdlib.h>

#include "objects.h"

enum { WEAPONS = 0x10 };                                     /* slots 1 to 15 are the hero's weapons */

/* ---- each object's work ---- */

/* Kinds 1 to 1F are the same everywhere: candles, items, breakable walls, flames. config/objects.tsv says what each
 * kind is in each stage. (One enemy of stage 3 wants the carry the kind leaves: its high bit.) Gives the slot the loop
 * goes on from, which is nearly always the object's. */
static u8 works_by_kind(u8 x, u16 table)
{
    u8 n = obj.kind[x] - 1;
    if (obj.kind[x] == 0) return x;
    return call_regs(go(nth(table, n)), (Regs){.x = x, .c = n >> 7}).x;
}

/* also stage 1, and the other ways through stages 2 and 3 */
void object_works_stage0(u8 x)
{
    works_by_kind(x, 0xAB3A);
}
/* The only one in which that slot can be another: drawbridge.c. */
u8 object_works_stage2(u8 x)
{
    return works_by_kind(x, 0xAA72);
}
/* also the ends of stage 3 and of the other way through stage 4 */
void object_works_stage2_end(u8 x)
{
    works_by_kind(x, 0xAA35);
}
/* also stages 4, 5 and 7, and the other ways through 4 and 5 */
void object_works_stage3(u8 x)
{
    works_by_kind(x, 0xAB77);
}
void object_works_stage3x_end(u8 x)
{
    works_by_kind(x, 0xAB9D);
}
void object_works_stage4_end(u8 x)
{
    works_by_kind(x, 0xAAAA);
}
void object_works_stage5_end(u8 x)
{
    works_by_kind(x, 0xAB4A);
}
void object_works_stage6(u8 x)
{
    works_by_kind(x, 0xABAF);
}
void object_works_stage7_end(u8 x)
{
    works_by_kind(x, 0xAB0D);
}
void object_works_final(u8 x)
{
    works_by_kind(x, 0xAAD5);
}

/* ---- steps ---- */

/* Others move it and give it its pictures. */
void object_stands_by(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
}

void object_gone_for_good(u8 x)
{
    mark_gone(x);
    object_clear(x);
}

void falls_then_next_state_6(u8 x)
{
    if (fall_and_probe(6, x, NULL)) obj.state[x]++;
}

void next_state_when_seen(u8 x)
{
    if (SEEN_PAGE(x) == 0) obj.state[x]++;
}

/* (one in stage 1 that nothing is known to call) */
void object_set_up_entry(u8 x)
{
    object_set_up(x, NULL);
}

/* Stage 0, the ride's state 7: the carriage only sways. */
void carriage_only_sways(u8 x)
{
    f_70_B0F0_9695(x);
}

/* ---- questions ---- */

bool hero_is_crouching(void)
{
    enum { CROUCHING = 2 };
    return obj.state[HERO] == CROUCHING;
}

/* Is the room's right end still at least a page's width away, all but the last 32 pixels? */
bool room_goes_on_right(void)
{
    u8 pages = layers.last_page - layers.x_page[0];
    return pages >= 2 || (pages == 1 && layers.x[0] < 0xE0);
}

/* Is any weapon of the hero within reach of it? Its slot is kept. */
#define weapon_slot obj.v8
bool weapon_is_near(u8 x)
{
    for (u8 weapon = 1; weapon < WEAPONS; weapon++) {
        if (obj.kind[weapon] == 0 || (obj.x_page[weapon] | obj.y_page[weapon]) != 0) continue;
        u8 middle = obj.x[weapon] + (obj.left[weapon] != 0 ? -obj.box_x[weapon] : obj.box_x[weapon]);
        if (abs(middle - obj.x[x]) >= 0x3C || abs(obj.y[weapon] - obj.y[x]) >= 0x30) continue;
        weapon_slot[x] = weapon;
        return true;
    }
    return false;
}

/* The first of slots 20 to 27 that is free, cleared. */
bool free_slot_from_20_to_27(u8 *r_y)
{
    u8 y = 0x20;
    while (y < 0x28 && obj.kind[y] != 0) y++;
    if (r_y) *r_y = y;
    if (y == 0x28) return false;
    object_clear(y);
    return true;
}

/* ---- pictures that dissolve dot by dot ---- */

/* One cell of a picture in the video memory; `cells`: where they are. The dots to go have been chosen (dots_choose). */
void dots_clear_by_number(u8 cell, u16 cells)
{
    SET16(bios.cl, nth(cells, cell));
    dots_clear();
}

/* A picture of ten cells; `round`: which dots go this time. */
void picture_loses_dots(u8 round, u16 cells)
{
    dots_choose(round);
    for (u8 cell = 0; cell < 10; cell++) dots_clear_by_number(cell, cells);
}
