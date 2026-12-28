/* A room's list of what appears in it, sorted by place along the way (across; down in mode 1). Ten bytes each:
 *
 *   0-1 place   2 type   3-4 the other coordinate, or two bytes of its own   5 slot, from $10   6 kind
 *   7 its parameter   8 layer (bit 7: made only once)   9 number: a bit of A_26D3, set: not made any more
 *
 * with FFFF before the first and after the last. The game makes things as the camera's line, 64 pixels past the
 * screen's edge, passes them. A wide picture's line is as far past its own edge; events stay on the game's. */
#include "view.h"
#include "lifted.h"

enum { SIZE = 10, FIRST_SLOT = 0x10, LAST_SLOT = 0x2F, SLOTS = 0x58, AHEAD = 0x140, BEHIND = 0x40, NEVER_REMOVED = 0x80 };
enum Type { OBJECT, LOAD_COLORS, LOAD_AT_START, LOAD_PATTERNS, REMOVE, OBJECT_ANEW, EVENT };
enum { DOWN = 1 };                                   /* B_26D2: the way through the room */

static bool wide_makes(u8 type) { return type == OBJECT || type == OBJECT_ANEW || type == LOAD_COLORS || type == LOAD_PATTERNS; }
static int camera(void) { return B_26D2 == DOWN ? B_3E8E << 8 | B_3E20 : B_3E96 << 8 | B_3E08; }
static bool all_of_it(void) { return !view.on || B_26D2 == DOWN; }

static void set_line(int at)
{
    B_2004 = at;
    B_2005 = at >> 8;
}

/* ---- a wide picture's: everything within its reach, wherever it was before ---- */

/* the reach at the last frame, in the save states */
enum { KNOWN = 0, ROOM = 1, FROM = 2, TO = 4, IS_KNOWN = 0xA5 };

static u8 at_record(u16 record, int n) { return rd(record + n); }
static u16 place_of(u16 record) { return at_record(record, 0) | at_record(record, 1) << 8; }

static u16 first_record(void)
{
    u16 record = PTR(B_26D0);
    for (int n = 0; n < 512 && !(at_record(record - SIZE, 1) & 0x80); n++) record -= SIZE;
    return record;
}

/* Is a slot to be used by something within reach? */
static bool wanted(u16 first, u8 slot, int from, int to)
{
    for (u16 r = first; place_of(r) < 0x8000; r += SIZE)
        if (place_of(r) >= from && place_of(r) <= to && at_record(r, 5) + FIRST_SLOT == slot &&
            (at_record(r, 2) == OBJECT || at_record(r, 2) == OBJECT_ANEW)) return true;
    return false;
}

/* The slot for an object: its own, or, while something else in sight is in that, one that is free. 0: none. */
static u8 slot_for(u16 first, u16 record, int from, int to)
{
    u8 slot = at_record(record, 5) + FIRST_SLOT, kind = at_record(record, 6), number = at_record(record, 9);
    for (u8 x = FIRST_SLOT; x < SLOTS; x++)
        if (A_2750[x] == kind && A_3098[x] == number && number != 0) return 0;            /* it's there already */
    if (A_2750[slot] == 0) return slot;
    if (at_record(record, 2) == OBJECT_ANEW && out_of_sight(AT_X(slot))) return slot;
    for (u8 x = LAST_SLOT; x >= FIRST_SLOT; x--)
        if (A_2750[x] == 0 && A_2A68[x] == 0 && !wanted(first, x, from, to)) return x;
    return 0;
}

static void make_one(u16 first, u16 record, int from, int to, u8 x)
{
    u8 type = at_record(record, 2), number = at_record(record, 9), byte;
    u8 bit = f_69_5B03_0f85(number, &byte);
    if (A_26D3[byte] & bit) return;
    B_2010 = record;
    B_2011 = record >> 8;
    B_2012 = at_record(record, 0);
    B_2013 = at_record(record, 1);
    for (int k = 2; k < SIZE; k++) A_2000[6 + k] = at_record(record, k);
    if (type == OBJECT || type == OBJECT_ANEW) {
        u8 slot = slot_for(first, record, from, to);
        if (!slot) return;
        B_200B = slot;
        if (type == OBJECT_ANEW) f_69_59ED_43a0(slot);
        f_69_5FF9_0b93();
        if (type == OBJECT_ANEW) return;
    } else {
        call_at_axyc(rd(0x5FEB + type * 2) | rd(0x5FEC + type * 2) << 8, 0, x, type * 2, false);
    }
}

static void make_within_reach(bool room_starts, u8 x)
{
    u8 *v = VIEW_RAM;
    int from = camera() - BEHIND - (view.near ? 0 : view.left), to = camera() + AHEAD + (view.near ? 0 : view.right);
    int had_from = (s16)(v[FROM] | v[FROM + 1] << 8), had_to = v[TO] | v[TO + 1] << 8;
    if (!room_starts && (v[KNOWN] != IS_KNOWN || v[ROOM] != B_2083)) {        /* the picture has just become wide */
        had_from = camera() - BEHIND;
        had_to = camera() + AHEAD;
    }
    u16 first = first_record();
    if (room_starts) {
        for (u16 r = first; place_of(r) < 0x8000; r += SIZE)
            if (wide_makes(at_record(r, 2)) && place_of(r) >= camera() && place_of(r) <= to) make_one(first, r, from, to, x);
        had_from = camera();
        had_to = to;
    }
    u16 last = first;
    for (u16 r = first; place_of(r) < 0x8000; last = r, r += SIZE)
        if (wide_makes(at_record(r, 2)) && place_of(r) > had_to && place_of(r) <= to) make_one(first, r, from, to, x);
    for (u16 r = last; from < had_from; r -= SIZE) {
        int at = place_of(r);
        bool load = at_record(r, 2) == LOAD_COLORS || at_record(r, 2) == LOAD_PATTERNS;
        if (wide_makes(at_record(r, 2)) && at >= from && at < had_from && !(room_starts && load && at < camera() - BEHIND))
            make_one(first, r, from, to, x);
        if (r == first) break;
    }
    v[KNOWN] = IS_KNOWN;
    v[ROOM] = B_2083;
    v[FROM] = from;
    v[FROM + 1] = from >> 8;
    v[TO] = to;
    v[TO + 1] = to >> 8;
}

/* ---- the game's ---- */

/* As a room starts: everything from the camera to the line ahead, then back to the line behind. */
void f_69_4093_5bfc(u8 x)
{
    if (view_camera_moved) view_camera_moved(true);
    B_2744 = 1;
    for (int way = 0; way < 2; way++) {
        /* (the camera's line moves a pixel at a time, $141 times; and $41 times back) */
        B_2701 = way == 0 ? 1 : 0xFF;
        B_2702 = way == 0 ? 0 : 0xFF;
        set_line(camera());
        B_26FF = way == 0 ? 1 : 0;
        B_2700 = 0x41;
        B_2006 = 1;
        f_69_5DE7_f559(x);
    }
    if (!all_of_it()) make_within_reach(true, x);
    B_2744 = 0;
}

/* Every frame: what the camera's lines have passed. */
void f_69_4096_0e84(u8 x)
{
    if (view_camera_moved) view_camera_moved(false);
    B_2010 = B_26D0;
    B_2011 = B_26D1;
    B_2012 = rd(PTR(B_2010));
    B_2013 = rd(0x0001 + PTR(B_2010));
    s8 moved = B_26D2 == DOWN ? B_3EA6 : B_3E9E;
    if (moved > 0) {
        set_line(camera() + AHEAD);
        B_2006 = moved;
        f_69_5ECC_f463(x);
    } else if (moved < 0) {
        int line = camera() - BEHIND;
        B_2004 = line;
        if (!((u8)(line >> 8) & 0x80)) {
            set_line(line);
            B_2006 = -moved;
            f_69_5F44_3463(x);
        }
    }
    if (!all_of_it()) make_within_reach(false, x);
}

/* Makes, loads or does what the record at B_2010 says. */
void f_69_5FA5_697c(u8 x)
{
    u16 record = PTR(B_2010);
    for (int k = 2; k < SIZE; k++) A_2000[6 + k] = rd(record + k);
    B_200B += FIRST_SLOT;
    u8 byte, bit = f_69_5B03_0f85(B_200F, &byte);
    if (A_26D3[byte] & bit) return;
    if (!all_of_it() && wide_makes(B_2008)) return;
    u8 y = B_2008 << 1;
    B_2000 = rd(0x5FEB + y);
    u8 a = B_2001 = rd(0x5FEC + y);
    call_at_axyc(PTR(B_2000), a, x, y, B_2008 >> 7);
}
