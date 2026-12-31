/* See changes.h. */
#include "changes.h"

#include <stddef.h>
#include <string.h>

#include "level.h"
#include "pce/state.h"
#include "port.h"

enum {
    /* work RAM */
    CAMERA_LOW = 0x1E08, CAMERA_PAGE = 0x1E96, CAMERA_Y_LOW = 0x1E20, CAMERA_Y_PAGE = 0x1E8E,
    GRID = 0x1D00, GRID_SIZE = 256,                  /* which screens the level is made of */
    KINDS = 0x0750, X_HIGH = 0x0B70, X_LOW = 0x0BC8, Y_HIGH = 0x0C78, Y_LOW = 0x0CD0,
    MOST = 1024, WORLD = 512,                        /* cells, of 8 pixels */
    STREAMED = 8, SCREEN = 32,                       /* the map holds the level that far past the screen */
    KEPT = 40,                                       /* what is changed further out than that past the picture, and by nothing
                                                      * that is still there, is as it was when it comes back */
};

typedef struct { uint16_t cx, cy, entry; uint8_t slot, kind; } Change;
typedef struct { uint32_t stamp, count, level; Change list[MOST]; } Changes;
static Changes now, on_screen;                                           /* as the game has them; in the picture (both go with the save states) */
static uint32_t stamps;                                                  /* every list there ever was has its own */
static Pce *machine;

static int nearest(int to, int cell, int every) { return to + ((cell - to + every / 2) & (every - 1)) - every / 2; }
static int camera_x(void) { return (machine->wram[CAMERA_PAGE] & 15) << 5 | machine->wram[CAMERA_LOW] >> 3; }
static int camera_y(void) { return (machine->wram[CAMERA_Y_PAGE] & 15) << 5 | machine->wram[CAMERA_Y_LOW] >> 3; }

static Change *change_at(int cx, int cy)
{
    for (uint32_t i = 0; i < now.count; i++)
        if (now.list[i].cx == cx && now.list[i].cy == cy) return &now.list[i];
    return NULL;
}

uint16_t changes_cell(int cx, int cy, uint16_t entry)
{
    const Change *c = change_at(cx & (WORLD - 1), cy & (WORLD - 1));
    return c ? c->entry : entry;
}

static uint16_t shown[WORLD][WORLD];
static bool is_shown[WORLD][WORLD];
static struct { uint16_t cx, cy; } shown_at[MOST];
static uint32_t shown_count;

static void find_faster(void)
{
    for (uint32_t i = 0; i < shown_count; i++) is_shown[shown_at[i].cy][shown_at[i].cx] = false;
    for (uint32_t i = 0; i < on_screen.count; i++) {
        const Change *c = &on_screen.list[i];
        is_shown[c->cy][c->cx] = true;
        shown[c->cy][c->cx] = c->entry;
        shown_at[i].cx = c->cx;
        shown_at[i].cy = c->cy;
    }
    shown_count = on_screen.count;
}

void changes_show(void)
{
    if (on_screen.stamp == now.stamp) return;
    memcpy(&on_screen, &now, offsetof(Changes, list) + now.count * sizeof *now.list);
    find_faster();
}

uint16_t changes_shown(int cx, int cy, uint16_t entry)
{
    cx &= WORLD - 1;
    cy &= WORLD - 1;
    return is_shown[cy][cx] ? shown[cy][cx] : entry;
}

/* What no object has drawn: the game's lists of cells (decomp/src/level/tiles.c), or parts that aren't objects' work.
 * It isn't put back where the game draws the level anew. */
enum { ONLY_SEEN = 0xFF };                                               /* (the kind) */
void changes_seen(int cx, int cy, uint16_t entry, uint16_t plain)
{
    cx &= WORLD - 1;
    cy &= WORLD - 1;
    Change *c = change_at(cx, cy);
    if ((c ? c->entry : plain) == entry) return;
    if (!c) {
        if (now.count == MOST) return;
        c = &now.list[now.count++];
        *c = (Change){.cx = (uint16_t)cx, .cy = (uint16_t)cy, .kind = ONLY_SEEN};
    }
    c->entry = entry;
    now.stamp = ++stamps;
}

static bool only_told;                /* the map gets all of them, when the game puts them there */
static bool in_map(int across) { return across >= -STREAMED && across < SCREEN + STREAMED; }

/* An object in `slot` writes the map's cell at mx, my. True: not to the map. */
static bool drawn_by(int slot, int mx, int my, int wide, int high, uint16_t entry)
{
    const uint8_t *r = machine->wram;
    int x = (int16_t)(r[X_HIGH + slot] << 8 | r[X_LOW + slot]) >> 3, y = (int16_t)(r[Y_HIGH + slot] << 8 | r[Y_LOW + slot]) >> 3;
    /* The cell meant is the one closest to the object; to the game's screen, for one that is there. */
    if (in_map(x)) x = SCREEN / 2;
    if (in_map(y)) y = SCREEN / 2;
    int across = nearest(x, mx - camera_x(), wide), down = nearest(y, my - camera_y(), high);
    int cx = (camera_x() + across) & (WORLD - 1), cy = (camera_y() + down) & (WORLD - 1);
    Change *c = change_at(cx, cy);
    if (!c && now.count < MOST) c = &now.list[now.count++];
    if (!c) return false;
    *c = (Change){(uint16_t)cx, (uint16_t)cy, entry, (uint8_t)slot, r[KINDS + slot]};
    now.stamp = ++stamps;
    return !only_told && !in_map(across);
}

/* the place in video RAM of a cell of the level */
static uint16_t *in_vram(int cx, int cy)
{
    static const int WIDE[4] = {32, 64, 128, 128};
    Vdc *d = &machine->vdc;
    int wide = WIDE[d->reg[9] >> 4 & 3], high = d->reg[9] & 0x40 ? 64 : 32;
    return &d->vram[(cy & (high - 1)) * wide + (cx & (wide - 1))];
}

static uint32_t this_level(void)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < GRID_SIZE; i++) h = (h ^ machine->wram[GRID + i]) * 16777619u;
    return h;
}

void changes_room_starts(void)
{
    uint32_t level = this_level(), n = 0;
    for (uint32_t i = 0; i < now.count && level == now.level; i++) {
        const Change c = now.list[i];
        if (in_map(nearest(SCREEN / 2, c.cx - camera_x(), WORLD)) && *in_vram(c.cx, c.cy) == c.entry && c.entry != level_plain_cell(machine, c.cx, c.cy))
            now.list[n++] = c;
    }
    now.count = n;
    now.level = level;
    now.stamp = ++stamps;
}

void changes_at_blank(int left, int right)
{
    const uint8_t *r = machine->wram;
    for (uint32_t i = 0; i < now.count; i++) {
        Change *c = &now.list[i];
        int across = nearest(SCREEN / 2, c->cx - camera_x(), WORLD);
        if (r[KINDS + c->slot] != c->kind && (across < -(left >> 3) - KEPT || across >= SCREEN + (right >> 3) + KEPT)) {
            *c-- = now.list[--now.count];
            i--;
            now.stamp = ++stamps;
        } else if (in_map(across) && !only_told && c->kind != ONLY_SEEN) {
            /* (the game has drawn this part since, as the level has it) */
            uint16_t *cell = in_vram(c->cx, c->cy);
            if (*cell != c->entry && *cell == level_plain_cell(machine, c->cx, c->cy)) *cell = c->entry;
        }
    }
}

void changes_go_with_states(void)
{
    pce_add_state_extra(&now, sizeof now);
    pce_add_state_extra(&on_screen, sizeof on_screen);
}
void changes_loaded(void)
{
    if (now.count > MOST) now.count = 0;
    if (on_screen.count > MOST) on_screen.count = 0;
    if (stamps < now.stamp) stamps = now.stamp;
    find_faster();
}

void changes_keep(Pce *p, bool on, bool as_the_game)
{
    machine = p;
    only_told = as_the_game;
    decomp_object_draws = on ? drawn_by : NULL;
    if (!on) now.count = 0;
}

void changes_list(void (*tell)(int cx, int cy, uint16_t entry, int slot, int kind))
{
    for (uint32_t i = 0; i < now.count; i++) tell(now.list[i].cx, now.list[i].cy, now.list[i].entry, now.list[i].slot, now.list[i].kind);
}
