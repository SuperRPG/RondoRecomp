/* See widescreen.h. */
#include "widescreen.h"

#include <string.h>

#include "../../decomp/include/view.h"
#include "level.h"
#include "port.h"

enum {
    /* work RAM */
    STATE = 0x30, SUBSTATE = 0x31, BUSY = 0x33, ROOM = 0x83, AREA = 0xA2,
    CAMERA_LOW = 0x1E08, CAMERA_HIGH = 0x1E10, CAMERA_PAGE = 0x1E96,
    LEFTMOST_PAGE = 0x1EBE, RIGHTMOST_PAGE = 0x1EC6, RIGHTMOST_LOW = 0x1EC7,         /* where the camera may go */
    PLAYING = 5,
    WORLD = 4096,                    /* the level is as wide, and its ends meet */
    SETTLING = 8,                    /* frames after a room's start in which its limits may still be put right */
    EASE = 4,                        /* pixels a frame the picture moves over when the walls change */
};

static Pce *machine;
static int wanted;                   /* the picture's extra pixels on each side */

/* What the picture shows of the room, kept in the game's unused work RAM: it goes with save states. */
enum { IS_KNOWN = 0x5A };
typedef struct {
    uint8_t known, room, age, easing;
    int16_t left, right;             /* the room's walls */
    int16_t old_left, old_right;     /* those before, while easing */
    int16_t side;                    /* how far the picture reaches past the game's screen on the left */
} Room;
#define ROOM_NOW ((Room *)(machine->wram + 0x0600 + 0x30))

static struct { int side, x0, x1, left, room_left, room_right; } next, shown;       /* the picture being made; on the screen */

/* a distance across the level, the shorter way round */
static int across(int d) { return ((d + WORLD / 2) & (WORLD - 1)) - WORLD / 2; }
static int least(int a, int b) { return a < b ? a : b; }
static int most(int a, int b) { return a > b ? a : b; }
static int between(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static bool playing(void) { return wanted > 0 && machine->wram[STATE] == PLAYING; }

/* How far left of the game's screen the picture begins, for a room from `left` to `right` as the camera at 0 sees
 * it: the screen in the middle, but no further than the room goes on; a room narrower than the picture stands
 * in its middle. */
static int side_for(int left, int right)
{
    int width = 256 + 2 * wanted, from = -wanted;
    if (right - left <= width) from = (left + right - width) / 2;
    else from = between(from, left, right - width);
    return between(-from, 0, 2 * wanted);
}

/* The camera's place in the level. What shakes the picture moves its two scroll bytes, and not the page the level
 * goes by. */
static int camera_at(const uint8_t *r)
{
    int low = r[CAMERA_LOW], page = r[CAMERA_PAGE] & 15;
    if ((r[CAMERA_HIGH] ^ page) & 1) page += low >= 0x80 ? -1 : 1;
    return page << 8 | low;
}

static void camera_moved(bool room_starts)
{
    const uint8_t *r = machine->wram;
    if (!playing()) {
        view = (View){0};
        next.side = 0;
        return;
    }
    Room *room = ROOM_NOW;
    int camera = camera_at(r);
    int lo = r[LEFTMOST_PAGE] << 8, hi = (r[RIGHTMOST_PAGE] << 8 | r[RIGHTMOST_LOW]) + 256;
    if (hi < lo + 256) hi = lo + 256;
    if (room_starts || room->known != IS_KNOWN || room->room != r[ROOM]) {
        *room = (Room){.known = IS_KNOWN, .room = r[ROOM], .left = lo, .right = hi};
        if (!room_starts) room->age = SETTLING;
    } else if (room->left != lo || room->right != hi) {
        if (room->age < SETTLING) {
            room->left = lo;
            room->right = hi;
        } else if (lo < room->left || hi > room->right) {      /* on into the next part (else: only the camera is held) */
            room->old_left = room->left;
            room->old_right = room->right;
            room->left = lo;
            room->right = hi;
            room->easing = 1;
        }
    }
    int left = across(room->left - camera), right = left + room->right - room->left;
    int side = side_for(left, right);
    if (room->easing) {
        int step = side - room->side;
        if (step >= -EASE && step <= EASE) room->easing = 0;
        side = room->side + between(step, -EASE, EASE);
        int old = across(room->old_left - camera);
        left = least(left, old);
        right = most(right, old + room->old_right - room->old_left);
    }
    room->side = side;
    /* (the game's own 256 pixels are always shown) */
    left = least(left, 0);
    right = most(right, 256);
    view.on = true;
    view.side_left = side;
    view.side_right = 2 * wanted - side;
    view.left = least(side, -left);
    view.right = least(view.side_right, right - 256);
    next.side = side;
    next.x0 = side - view.left;
    next.x1 = side + 256 + view.right;
    next.left = camera - side;
    next.room_left = room->left;
    next.room_right = room->right;
}

/* the picture that is made is the next one shown, from the vertical blank that hands it on */
static void at_blank(Pce *p)
{
    level_at_blank(p);
    if (p->wram[BUSY] || !playing()) return;
    shown = next;
    p->vdc.wide = wanted;
    p->vdc.wide_x0 = shown.x0;
    p->vdc.wide_x1 = shown.x1;
    vdc_set_wide_shift(wanted - shown.side);
}

static u16 cell_at(int x, int y) { return level_cell(machine, x >> 3, y >> 3); }

void view_frame(Pce *p, int side)
{
    bool on = side > 0;
    machine = p;
    wanted = side;
    pce_set_blank_hook(on ? at_blank : NULL);
    level_sides(p, on);
    view_camera_moved = on ? camera_moved : NULL;
    view_cell = on ? cell_at : NULL;
    vdc_set_walls_hide(on);
    if (!playing()) {
        view = (View){0};
        p->vdc.wide = 0;
        vdc_set_wide_shift(0);
    }
}

ViewPlace view_place(void) { return (ViewPlace){shown.room_left, shown.room_right, shown.left, shown.side}; }
