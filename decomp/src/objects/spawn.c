/* A room's list of what appears in it, sorted by place along the way (across; down in mode 1). Ten bytes each:
 *
 *   0-1 place   2 type   3-4 the other coordinate, or two bytes of its own   5 slot, from $10   6 kind
 *   7 its parameter   8 layer (bit 7: made only once)   9 number: a bit of room_list.gone, set: not made any more
 *
 * with FFFF before the first and after the last. The game makes things as the camera's line, 64 pixels past the
 * screen's edge, passes them. A wide picture's line is as far past its own edge; events stay on the game's. */
#include <stdlib.h>

#include "objects.h"

enum { SIZE = 10, AHEAD = 0x140, BEHIND = 0x40 };
enum Type { OBJECT, LOAD_COLORS, LOAD_AT_START, LOAD_PATTERNS, REMOVE, OBJECT_ANEW, EVENT };
enum { MAKERS = 0x5FEB };                            /* a routine for each type */
enum { DOWN = 1 };                                   /* room_list.way */

/* the bytes of a record; from its type on they are handed over in tmp[8] to tmp[0xF] */
enum { PLACE, TYPE = 2, SLOT = 5, KIND, PARAM, NUMBER = 9 };
static u8 at_record(u16 record, int n) { return rd(record + n); }
static u16 place_of(u16 record) { return rd16(record + PLACE); }
static u8 slot_of(u16 record) { return at_record(record, SLOT) + OBJECTS_START; }
static bool is_object(u16 record) { return at_record(record, TYPE) == OBJECT || at_record(record, TYPE) == OBJECT_ANEW; }
static bool is_gone_for_good(u16 record)
{
    u8 byte, bit = bit_of_number(at_record(record, NUMBER), &byte);
    return room_list.gone[byte] & bit;
}

static bool wide_makes(u8 type) { return type == OBJECT || type == OBJECT_ANEW || type == LOAD_COLORS || type == LOAD_PATTERNS; }
static int camera(void) { return room_list.way == DOWN ? layers.y_page[0] << 8 | layers.y[0] : layers.x_page[0] << 8 | layers.x[0]; }
static bool all_of_it(void) { return !view.on || room_list.way == DOWN; }

/* ---- a wide picture's: everything within its reach, wherever it was before ---- */

/* what it has to remember, in the save states: the reach at the last frame, and the records of those that wait.
 * IS_KNOWN: with another value than before whenever what is kept changes, for states saved by older versions */
enum { KNOWN = 0, ROOM = 1, FROM = 2, TO = 4, IS_KNOWN = 0xA6, WAITING = VIEW_WAITING, MOST_WAIT = (VIEW_RAM_SIZE - VIEW_WAITING) / 2 };

static u16 first_record(void)
{
    u16 record = PTR(room_list.at[0]);
    for (int n = 0; n < 512 && !(at_record(record - SIZE, 1) & 0x80); n++) record -= SIZE;
    return record;
}

/* Is it there already? One without a number is known by its place. */
static bool is_there(u16 record)
{
    u8 kind = at_record(record, KIND), number = at_record(record, NUMBER);
    int at = place_of(record) - camera();
    for (int x = OBJECTS_START; x < SLOTS; x++)
        if (obj.kind[x] == kind && obj.number[x] == number && (number != 0 || abs(AT_X(x) - at) < 16)) return true;
    return false;
}

static bool run_is_free(int slot, Parts its, const bool *wanted)
{
    if (slot - its.before < OBJECTS_START || slot + its.after >= SLOTS) return false;
    for (int x = slot - its.before; x <= slot + its.after; x++)
        if (obj.kind[x] != 0 || slot_is_kept(x) || wanted && wanted[x]) return false;
    return true;
}

/* The slots that others within reach will want. */
static void wanted_by_others(u16 first, u16 record, int from, int to, bool *wanted)
{
    for (u16 r = first; place_of(r) < 0x8000; r += SIZE) {
        if (r == record || place_of(r) < from || place_of(r) > to || !is_object(r) || is_gone_for_good(r) || is_there(r)) continue;
        Parts its = parts_of(at_record(r, KIND), at_record(r, PARAM));
        for (int x = slot_of(r) - its.before; x <= slot_of(r) + its.after; x++) if (x < SLOTS) wanted[x] = true;
    }
}

/* From $2F down; then where the shots are, if enough are left for those. */
static u8 another_slot(Parts its, const bool *wanted)
{
    enum { LAST = 0x2F, SHOTS = 0x30, SHOTS_END = 0x40, FOR_SHOTS = 8 };
    if (its.goes == BY_SIXTEENS) {
        for (int x = SHOTS; x >= OBJECTS_START; x -= 16) if (run_is_free(x, its, wanted)) return x;
        return 0;
    }
    for (int x = LAST - its.after; x >= OBJECTS_START; x--) if (run_is_free(x, its, wanted)) return x;
    int free = 0;
    for (int x = SHOTS; x < SHOTS_END; x++) free += obj.kind[x] == 0;
    if (free < FOR_SHOTS + 1 + its.before + its.after) return 0;
    for (int x = SHOTS_END - 1 - its.after; x - its.before >= SHOTS; x--) if (run_is_free(x, its, wanted)) return x;
    return 0;
}

/* The slot for an object: its own, or, while something else is in that, another. 0: none, it waits. When the game's
 * own line reaches it, it is made whatever the cost: in its own slot, as the game does, and what was there is gone. */
static u8 slot_for(u16 first, u16 record, int from, int to)
{
    u8 slot = slot_of(record), other = 0;
    bool in_the_games_reach = place_of(record) >= camera() - BEHIND && place_of(record) <= camera() + AHEAD;
    Parts its = parts_of(at_record(record, KIND), at_record(record, PARAM));
    if (run_is_free(slot, its, NULL)) return slot;
    if (at_record(record, TYPE) == OBJECT_ANEW && obj.kind[slot] != 0 && out_of_sight(AT_X(slot))) return slot;
    if (its.goes != NOWHERE) {
        bool wanted[SLOTS] = {0};
        wanted_by_others(first, record, from, to, wanted);
        other = another_slot(its, wanted);
        if (!other && in_the_games_reach) other = another_slot(its, NULL);
    }
    return other ? other : in_the_games_reach ? slot : 0;
}

/* Where the object with that slot in the list went, for one that looks for it there. */
static u8 went_to[SLOTS];

/* False: it has to wait. */
static bool make_one(u16 first, u16 record, int from, int to)
{
    u8 type = at_record(record, TYPE);
    if (is_gone_for_good(record)) return true;
    SET16(arg[0], record);
    SET16(arg[2], place_of(record));
    for (int k = TYPE; k < SIZE; k++) tmp[6 + k] = at_record(record, k);
    if (!is_object(record)) {
        call_at(nth(MAKERS, type));
        return true;
    }
    if (is_there(record)) return true;
    u8 own = slot_of(record), slot = slot_for(first, record, from, to), partner = at_record(record, PARAM);
    if (parts_of(at_record(record, KIND), 0).goes == WITH_ITS_PARTNER && partner < SLOTS && partner >= OBJECTS_START) {
        if (slot != own && obj.kind[went_to[partner]] == 0) slot = 0;
        else if (obj.kind[went_to[partner]] != 0) tmp[6 + PARAM] = went_to[partner];
    }
    went_to[own] = slot;
    if (!slot) return false;
    tmp[6 + SLOT] = slot;
    if (type == OBJECT_ANEW) object_clear(slot);
    list_makes_object();
    return true;
}

/* ---- those that wait for a slot: tried again every frame ---- */

static u16 waiting(int n) { return VIEW_RAM[WAITING + n * 2] | VIEW_RAM[WAITING + 1 + n * 2] << 8; }
static void set_waiting(int n, u16 record)
{
    VIEW_RAM[WAITING + n * 2] = record;
    VIEW_RAM[WAITING + 1 + n * 2] = record >> 8;
}

static void make_or_wait(u16 first, u16 record, int from, int to)
{
    if (make_one(first, record, from, to)) return;
    for (int n = 0; n < MOST_WAIT; n++) {
        if (waiting(n) == record) return;
        if (waiting(n) != 0) continue;
        set_waiting(n, record);
        return;
    }
}

static void try_those_that_wait(u16 first, int from, int to)
{
    for (int n = 0; n < MOST_WAIT; n++) {
        u16 record = waiting(n);
        if (record != 0 && (place_of(record) < from || place_of(record) > to || make_one(first, record, from, to))) set_waiting(n, 0);
    }
}

static void make_within_reach(bool room_starts)
{
    u8 *v = VIEW_RAM;
    int from = camera() - BEHIND - (view.near ? 0 : view.left), to = camera() + AHEAD + (view.near ? 0 : view.right);
    int had_from = (s16)(v[FROM] | v[FROM + 1] << 8), had_to = v[TO] | v[TO + 1] << 8;
    u16 first = first_record();
    if (room_starts || v[KNOWN] != IS_KNOWN || v[ROOM] != game.room) {
        for (int n = 0; n < MOST_WAIT; n++) set_waiting(n, 0);
        had_from = camera() - BEHIND;                                         /* the picture has just become wide */
        had_to = camera() + AHEAD;
    }
    if (room_starts) {
        for (u16 r = first; place_of(r) < 0x8000; r += SIZE)
            if (wide_makes(at_record(r, TYPE)) && place_of(r) >= camera() && place_of(r) <= had_to) make_or_wait(first, r, from, to);
        had_from = camera();
    }
    u16 last = first;
    for (u16 r = first; place_of(r) < 0x8000; last = r, r += SIZE)
        if (wide_makes(at_record(r, TYPE)) && place_of(r) > had_to && place_of(r) <= to) make_or_wait(first, r, from, to);
    for (u16 r = last; from < had_from; r -= SIZE) {
        int at = place_of(r);
        if (wide_makes(at_record(r, TYPE)) && at >= from && at < had_from && (is_object(r) || !room_starts || at >= camera() - BEHIND))
            make_or_wait(first, r, from, to);
        if (r == first) break;
    }
    try_those_that_wait(first, from, to);
    v[KNOWN] = IS_KNOWN;
    v[ROOM] = game.room;
    v[FROM] = from;
    v[FROM + 1] = from >> 8;
    v[TO] = to;
    v[TO + 1] = to >> 8;
}

/* ---- the game's ---- */

#define line PTR(tmp[4])
#define reach tmp[6]                                         /* how far the line has moved in this frame */
#define record PTR(arg[0])

/* As a room starts: everything from the camera to the line ahead, then back to the line behind. */
void list_starts_room(void)
{
    enum { ON = 1, BACK = -1, PIXELS_ON = 0x141, PIXELS_BACK = 0x41 };
    if (view_camera_moved) view_camera_moved(true);
    game.room_starts = 1;
    for (int way = ON; way >= BACK; way -= 2) {              /* list_scan_room goes a pixel at a time */
        SET16(tmp[4], camera());
        set_pair(&spare[3], &spare[2], way);
        set_pair(&spare[0], &spare[1], way == ON ? PIXELS_ON : PIXELS_BACK);
        reach = 1;
        list_scan_room();
    }
    if (!all_of_it()) make_within_reach(true);
    game.room_starts = 0;
}

/* Every frame: what the camera's lines have passed. */
void list_follows_camera(void)
{
    if (view_camera_moved) view_camera_moved(false);
    SET16(arg[0], PTR(room_list.at[0]));
    SET16(arg[2], place_of(record));
    s8 moved = room_list.way == DOWN ? layers.moved_y[0] : layers.moved_x[0];
    if (moved > 0) {
        SET16(tmp[4], camera() + AHEAD);
        reach = moved;
        list_scan_on();
    } else if (moved < 0) {
        int behind = camera() - BEHIND;
        tmp[4] = behind;
        if (behind >= 0) {
            SET16(tmp[4], behind);
            reach = -moved;
            list_scan_back();
        }
    }
    if (!all_of_it()) make_within_reach(false);
}

/* Makes, loads or does what the record at arg[0] says (records.c). */
void list_does_record(void)
{
    for (int k = TYPE; k < SIZE; k++) tmp[6 + k] = at_record(record, k);
    tmp[6 + SLOT] += OBJECTS_START;
    if (is_gone_for_good(record)) return;
    if (!all_of_it() && wide_makes(tmp[6 + TYPE])) return;
    SET16(tmp[0], nth(MAKERS, tmp[6 + TYPE]));
    call_at(PTR(tmp[0]));
}
