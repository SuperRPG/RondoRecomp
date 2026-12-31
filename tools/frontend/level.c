/* See level.h. */
#include "level.h"
#include "changes.h"
#include "pce/state.h"

#include <string.h>

enum {
    LAYERS = 8,
    /* work RAM: each scroll layer's place in the level, and what the raster splits show it with */
    X_LOW = 0x1E08, X_PAGE = 0x1E96, Y_LOW = 0x1E20, Y_PAGE = 0x1E8E,
    SHOWN_X_LOW = 0x1E39, SHOWN_X_HIGH = 0x1E42,
    BUSY = 0x33,                     /* the last frame's work is still going on */
    SUBSTATE = 0x31, LEAVING = 3,    /* through a door */
    ROOM = 0x83, AREA = 0xA2,
    GRID = 0x1D00,                   /* 16 x 16 screens: which one is where, 0 none */
    CODE_BANK = 0x6F, BLOCK_BANK = 0x73,
};

/* ---- the level's cells ------------------------------------------------------------------- */

/* The area's two tables, as offsets in its code's bank: a screen's 8 x 8 blocks, and a ninth bit for each.
 * Found by the end of the routine that works out a screen's place in them (6F:A80F in most areas). */
static bool find_tables(const Pce *p, int *blocks, int *bits)
{
    static const uint8_t code[] = {
        0x18, 0x69, 0, 0x85, 0x0C, 0xA5, 0x0D, 0x69, 0, 0x85, 0x0D, 0x68, 0x64, 0x05, 0xA0, 0x06, 0x0A, 0x26, 0x05, 0x88, 0xD0, 0xFA,
        0x18, 0x69, 0, 0x85, 0x04, 0xA5, 0x05, 0x69, 0, 0x85, 0x05, 0x60};
    enum { BITS_LOW = 2, BITS_HIGH = 8, BLOCKS_LOW = 24, BLOCKS_HIGH = 30, N = sizeof code };
    static uint32_t gen;
    static int at = -1;
    static bool looked;
    const uint8_t *b = p->page[CODE_BANK];
    if (!b) return false;
    if (gen != p->cpu.page_gen[CODE_BANK] || !looked) {
        gen = p->cpu.page_gen[CODE_BANK];
        looked = true;
        int from = at < 0 ? 0 : at;
        at = -1;
        for (int i = 0; i <= 0x2000 - N && at < 0; i++) {
            int s = (from + i) % (0x2000 - N + 1), k = 0;
            while (k < N && (b[s + k] == code[k] || k == BITS_LOW || k == BITS_HIGH || k == BLOCKS_LOW || k == BLOCKS_HIGH)) k++;
            if (k == N) at = s;
        }
    }
    if (at < 0) return false;
    *bits = (b[at + BITS_LOW] | b[at + BITS_HIGH] << 8) - 0xA000;
    *blocks = (b[at + BLOCKS_LOW] | b[at + BLOCKS_HIGH] << 8) - 0xA000;
    return *bits >= 0 && *blocks >= 0;
}

static uint16_t cell_in(const Pce *p, const uint8_t *grid, int cx, int cy)
{
    int blocks, bits;
    if (!find_tables(p, &blocks, &bits)) return VDC_SIDE_NONE;
    cx &= 511;
    cy &= 511;
    int screen = grid[(cy >> 5) * 16 + (cx >> 5)];
    if (!screen) return VDC_SIDE_NONE;
    int bx = (cx & 31) >> 2, by = (cy & 31) >> 2;
    blocks += screen * 64 + by * 8 + bx;
    bits += screen * 8 + by;
    if (blocks >= 0x2000 || bits >= 0x2000) return VDC_SIDE_NONE;
    const uint8_t *b = p->page[CODE_BANK], *t = p->page[BLOCK_BANK + (b[bits] >> bx & 1)];
    if (!t) return VDC_SIDE_NONE;
    t += b[blocks] * 32 + (cy & 3) * 8 + (cx & 3) * 2;
    return (uint16_t)(t[0] | t[1] << 8);
}

uint16_t level_plain_cell(const Pce *p, int cx, int cy) { return cell_in(p, p->wram + GRID, cx, cy); }
uint16_t level_cell(const Pce *p, int cx, int cy) { return changes_cell(cx, cy, level_plain_cell(p, cx, cy)); }

/* ---- the sides of a widened picture --------------------------------------------------------- */

static Pce *machine;
static uint8_t grid[256];                        /* the screens of the room in the picture: the next one's come while it is still shown */
static struct { uint8_t area, room; } where;     /* and which it is */
static struct { int x, y; } shown[LAYERS];       /* where each layer is in the picture being drawn */
static int8_t line_layer[PCE_FB_MAX_H];
const int8_t *level_line_layers(void) { return line_layer; }

static uint16_t drawn_cell(int cx, int cy) { return cell_in(machine, grid, cx, cy); }

/* (level.h) The game hands the layers' places on to the raster splits first thing in its vertical blank interrupt,
 * then moves them on for the next picture. */
void level_at_blank(Pce *p)
{
    const uint8_t *r = p->wram;
    if (r[BUSY]) return;
    memcpy(grid, r + GRID, sizeof grid);
    where.area = r[AREA] & 0xFE;
    where.room = r[ROOM];
    changes_show();
    for (int k = 0; k < LAYERS; k++) {
        shown[k].x = (r[X_PAGE + k] & 15) << 8 | r[X_LOW + k];
        shown[k].y = (r[Y_PAGE + k] & 15) << 8 | r[Y_LOW + k];
    }
}

/* Which layer a line shows can't be told by its place while two of them are at the same one. So each layer's horizontal
 * scroll, which the raster splits hand to the video chip, brings its number along, in the bits the chip has no use for. */
enum { OF_LAYER = 3, HIGH_BITS = 7 };
void level_at_top(Pce *p)
{
    for (int k = 0; k < LAYERS; k++) {
        uint8_t *high = &p->wram[SHOWN_X_HIGH + k];
        *high = (uint8_t)((*high & HIGH_BITS) | (k + 1) << OF_LAYER);
    }
}

/* (a picture moved over by all its extra width at a room's end reaches twice as far on one side) */
enum { REACH = 2 * VDC_WIDE_MAX, CELLS = (256 + 2 * REACH) / 8 + 2, NEAR = 32 };

/* how many of the 32 cells the picture shows from the map's row are the level's (as objects have changed it) for a
 * layer whose left edge is at world x, y */
static int agreeing(const Vdc *d, int layer, int mw, int bxr, int map_y, int x, int y)
{
    const uint16_t *row = &d->vram[(map_y >> 3) * mw];
    int n = 0;
    for (int i = 0; i < 32; i++) {
        uint16_t c = drawn_cell((x >> 3) + i, y >> 3);
        n += row[((bxr >> 3) + i) & (mw - 1)] == (layer ? c : changes_shown((x >> 3) + i, y >> 3, c));
    }
    return n;
}

/* ---- scenery past its ends ---- */

static bool screen_at(int sx, int page) { return grid[(page & 15) * 16 + (sx & 15)] != 0; }

/* The game leaves out what its own screen never comes to: the scenery of a slower layer can have empty screens, and
 * then go on. So where a layer's rows have an empty screen, or none, they show what the ones a whole number of
 * screens away do, by how far apart the same ones are. (Not where the game does show it empty.) */
typedef struct { uint64_t rows; int page, every; uint32_t gen, grid; bool filled[16]; } Screens;

/* (nearly: the rows at a layer's edges can be half another's) */
static bool same_rows(int page, uint64_t rows, int a, int b)       /* do screens a and b show the same there? */
{
    int n = 0, same = 0;
    for (int r = 0; r < 64; r++) {
        if (!(rows >> r & 1) || r >> 5 != (page & 1)) continue;
        for (int i = 0; i < 32; i++, n++) same += drawn_cell(a * 32 + i, page * 32 + (r & 31)) == drawn_cell(b * 32 + i, page * 32 + (r & 31));
    }
    return same * 8 >= n * 7;
}

static bool has_something(int page, uint64_t rows, int s)
{
    int n = 0, filled = 0;
    for (int r = 0; r < 64; r++) {
        if (!(rows >> r & 1) || r >> 5 != (page & 1)) continue;
        int first = drawn_cell(s * 32, page * 32 + (r & 31)), i = 1;
        while (i < 32 && drawn_cell(s * 32 + i, page * 32 + (r & 31)) == first) i++;
        n++;
        filled += i < 32;
    }
    return filled * 4 > n;
}

/* and is a block's column at cell a like the one at b? */
static bool same_column(int page, uint64_t rows, int a, int b)
{
    for (int r = 0; r < 64; r++) {
        if (!(rows >> r & 1) || r >> 5 != (page & 1)) continue;
        for (int i = 0; i < 4; i++) if (drawn_cell(a + i, page * 32 + (r & 31)) != drawn_cell(b + i, page * 32 + (r & 31))) return false;
    }
    return true;
}

static const Screens *screens_of(int layer, int page, uint64_t rows)
{
    static Screens known[LAYERS];
    Screens *q = &known[layer];
    uint32_t gen = machine->cpu.page_gen[CODE_BANK], these = 0;
    for (int s = 0; s < 16; s++) these = these * 31 + grid[(page & 15) * 16 + s];
    if (q->gen == gen && q->grid == these && q->page == page && q->rows == rows) return q;
    *q = (Screens){.rows = rows, .page = page, .gen = gen, .grid = these};
    for (int s = 0; s < 16; s++) q->filled[s] = screen_at(s, page) && has_something(page, rows, s);
    for (int d = 1; d < 8 && !q->every; d++) {
        int same = 0, other = 0;
        for (int s = 0; s + d < 16; s++)
            if (q->filled[s] && q->filled[s + d]) *(same_rows(page, rows, s, s + d) ? &same : &other) += 1;
        if (same && !other) q->every = d;
    }
    return q;
}

/* Where no two of a layer's screens are the same, what there is of it is repeated: from the part of it whose beginning looks most like what the end is followed by.
 * One answer for all rows a layer shows, so that they stay together. */
typedef struct { uint64_t rows; int from, to, lo, hi, page, back, on; uint32_t gen; uint64_t since; } Repeat;      /* screens; cells */
static uint64_t layer_rows[LAYERS], layer_rows_now[LAYERS];       /* level rows (mod 64) each shows: last picture's, this one's */

static Repeat repeats[LAYERS];

static const Repeat *repeat_of(int layer, int x, int cy, const Screens *k)
{
    Repeat *q = &repeats[layer];
    int page = cy >> 5, lo = (x >> 8) + ((x & 255) >= 128 ? 1 : 0), hi;
    if (!screen_at(lo, page)) lo = x >> 8;
    if (!screen_at(lo, page)) return NULL;
    bool filled = k->filled[lo & 15];
#define GOES_ON(s) (filled ? (s) >= 0 && (s) < 16 && k->filled[s] : screen_at(s, page))
    hi = lo + 1;
    while (hi - lo < 16 && GOES_ON(lo - 1)) lo--;
    while (hi - lo < 16 && GOES_ON(hi)) hi++;
#undef GOES_ON
    uint64_t rows = layer_rows[layer] | 1ull << (cy & 63);
    uint32_t gen = machine->cpu.page_gen[CODE_BANK];
    if (q->gen == gen && q->from == lo && q->to == hi && q->page == page && (q->rows & rows) == rows && q->back) return q;
    /* (more rows shown than before, as when the picture shakes: the answer stays, as long as it does for them too) */
    bool again = q->gen == gen && q->from == lo && q->to == hi && q->page == page && q->back;
    uint64_t since = again ? q->since : machine->frame;
    again = again && machine->frame > since + 4;                  /* (the first picture's rows come one by one) */
    int old_back = again ? q->back : 0, old_on = again ? q->on : 0, was_back = -1, was_on = -1;
    *q = (Repeat){.rows = rows, .from = lo, .to = hi, .page = page, .gen = gen, .since = since};
    /* (its last screen, or first, can be left empty from some block on: like the empty one next to it) */
    int first = lo * 32, end = hi * 32;
    if (filled && screen_at(hi, page) && hi < 16) while (end > first + 32 && same_column(page, rows, end - 4, hi * 32)) end -= 4;
    if (filled && lo > 0 && screen_at(lo - 1, page)) while (first < end - 32 && same_column(page, rows, first, lo * 32 - 4)) first += 4;
    q->lo = first;
    q->hi = end;
    enum { SEEN = 8 };
    int n = end - first, best_back = -1, best_on = -1;
    for (int p = 8; p <= n; p += 2) {
        int back = 0, on = 0;
        for (int r = 0; r < 64; r++) {
            if (!(rows >> r & 1)) continue;
            int y = (page << 5 & ~63) + r;
            if (y >> 5 != page) continue;
            for (int i = 0; i < SEEN; i++) {
                if (p + i < n) back += drawn_cell(first + i, y) == drawn_cell(first + p + i, y);
                if (n - p - 1 - i >= 0) on += drawn_cell(end - 1 - i, y) == drawn_cell(end - 1 - p - i, y);
            }
        }
        /* (the longer the better, as long as it fits as well) */
        if (back >= best_back) best_back = back, q->back = p;
        if (on >= best_on) best_on = on, q->on = p;
        if (p == old_back) was_back = back;
        if (p == old_on) was_on = on;
    }
    if (was_back * 2 >= best_back) q->back = old_back;
    if (was_on * 2 >= best_on) q->on = old_on;
    return q;
}

/* Scenery that is there once, at its layer's end: what is past that is made of a part of the layer without it. */
static const struct { uint8_t area, room, layer; int end, from, to; } ONCE[] = {
    {0x0E, 0, 1, 64, 2, 32}, {0x0E, 0, 2, 46, 42, 46}, {0x0E, 0, 3, 40, 38, 40},          /* Stage 1's castle and its gate */
};

/* wraps: past the end of the layer's screens the game shows its map once more from the start */
static uint16_t cell_of(int layer, int x, int cx, int cy, bool wraps)
{
    uint16_t c = drawn_cell(cx, cy);
    if (!layer) return changes_shown(cx, cy, c);
    for (size_t i = 0; i < sizeof ONCE / sizeof ONCE[0]; i++)
        if (ONCE[i].area == where.area && ONCE[i].room == where.room && ONCE[i].layer == layer && cx >= ONCE[i].end)
            return drawn_cell(ONCE[i].from + (cx - ONCE[i].end) % (ONCE[i].to - ONCE[i].from), cy);
    int page = cy >> 5, s = cx >> 5;
    const Screens *k = screens_of(layer, page, layer_rows[layer] | 1ull << (cy & 63));
    bool filled = s >= 0 && s < 16 && k->filled[s];
    if (wraps && !filled) {
        enum { MAP = 2 };                                         /* screens */
        for (int n = MAP; n < 16; n += MAP)
            for (int way = -1; way <= 1; way += 2) {
                int t = s + way * n;
                if (t >= 0 && t < 16 && k->filled[t]) return drawn_cell(t * 32 + (cx & 31), cy);
            }
    }
    if (k->every) {
        if (filled || (c != VDC_SIDE_NONE && x < s * 256 + 256 - 8 && x + 256 > s * 256 + 8)) return c;       /* (shown empty) */
        for (int n = 1; n < 16; n++)
            for (int way = -1; way <= 1; way += 2) {
                int t = s + way * n * k->every;
                if (t >= 0 && t < 16 && k->filled[t]) return drawn_cell(t * 32 + (cx & 31), cy);
            }
    }
    const Repeat *q = repeat_of(layer, x, cy, k);
    if (!q || (cx >= q->lo && cx < q->hi)) return c;
    if (c != VDC_SIDE_NONE && (!k->filled[q->lo >> 5] || (cx < q->lo ? x < q->lo * 8 - 8 : x + 256 > q->hi * 8 + 8))) return c;
    if (filled && s != q->lo >> 5 && s != (q->hi - 1) >> 5) return c;
    while (cx < q->lo) cx += q->back;
    while (cx >= q->hi) cx -= q->on;
    return drawn_cell(cx, cy);
}

/* Is there a cell on the game's screen that the layer has nothing for, but the one a map's width before it has? */
static bool wraps_round(const Vdc *d, int mw, int bxr, int map_y, int layer, int x, int y)
{
    const uint16_t *row = &d->vram[(map_y >> 3) * mw];
    int cy = y >> 3;
    const Screens *k = screens_of(layer, cy >> 5, layer_rows[layer] | 1ull << (cy & 63));
    for (int i = 0; i < 32; i++) {
        int cx = (x >> 3) + i, s = cx >> 5;
        if (s >= 0 && s < 16 && k->filled[s]) continue;
        uint16_t shows = row[((bxr >> 3) + i) & (mw - 1)];
        if (shows != drawn_cell(cx, cy) && (shows == drawn_cell(cx - mw, cy) || shows == drawn_cell(cx + mw, cy))) return true;
    }
    return false;
}

static struct { bool on; int lo, hi, at; } round_map;

void level_runs_round(bool on, int lo, int hi, int at)
{
    round_map.on = on;
    round_map.lo = lo;
    round_map.hi = hi;
    round_map.at = at;
}

static bool past_ends;
void level_past_ends(bool on) { past_ends = on; }

static bool beside(const Vdc *d, int line, int bxr, int map_y, VdcSideLine *out)
{
    static const int map_w[4] = {32, 64, 128, 128};
    static uint16_t cells[CELLS];
    static struct { int bxr, row, layer, x, y, told, from, to; } last;
    out->from = 0;
    out->to = 256;
    int mw = map_w[(d->reg[9] >> 4) & 3];
    if (line == 0) {
        last.layer = LEVEL_MAP, last.row = -1;
        memcpy(layer_rows, layer_rows_now, sizeof layer_rows);
        memset(layer_rows_now, 0, sizeof layer_rows_now);
    }
    if (round_map.on) {
        line_layer[line] = LEVEL_MAP;
        last.row = -1;
        if (map_y < round_map.lo || map_y >= round_map.hi) return false;
        for (int i = 0; i < 32; i++) cells[i] = drawn_cell(i, map_y >> 3);
        *out = (VdcSideLine){.cells = cells, .n = 32, .x = round_map.at, .row = map_y & 7, .to = 256};
        return true;
    }
    int told = (d->reg[7] >> (8 + OF_LAYER) & 15) - 1;
    if (last.row != map_y >> 3 || last.bxr != bxr || last.told != told) {
        const uint8_t *r = machine->wram;
        int best = 32 / 2 * 4 - 1, layer = LEVEL_MAP, wx = 0, wy = 0;
        /* (the layer it says it is; one that doesn't say: the one that agrees most) */
        bool says = told >= 0 && told < LAYERS;
        for (int i = 0; i < (says ? LAYERS + 1 : LAYERS) && !(says && i == 1 && layer == told); i++) {
            int k = !says ? i : i == 0 ? told : i - 1;
            /* (a row can be moved about a layer's place: waves, a shaking picture) */
            int off = ((bxr - (r[SHOWN_X_LOW + k] | r[SHOWN_X_HIGH + k] << 8) + 256) & 511) - 256;
            if (off < -NEAR || off > NEAR) continue;
            /* (the high byte of its place isn't brought along by what shakes the picture; and the map is two
             * screens high, where a room that doesn't scroll down can be in either: what agrees most) */
            int at = ((bxr - shown[k].x + 128) & 255) - 128, by = shown[k].y + line;
            if (at < -NEAR || at > NEAR) continue;
            int x = shown[k].x + at, y = by + ((map_y - by + 128) & 255) - 128;
            for (int dx = (x ^ bxr) & 256 ? -256 : 0; dx <= 256; dx += 512)
                for (int dy = -256; dy <= 256; dy += 256) {
                    int n = agreeing(d, k, mw, bxr, map_y, x + dx, y + dy) * 4 + (off == 0) + (k == last.layer) + (dy == 0);
                    if (n > best) best = n, layer = k, wx = x + dx, wy = y + dy;
                }
        }
        last.bxr = bxr;
        last.told = told;
        last.row = map_y >> 3;
        last.layer = layer;
        last.x = wx;
        last.y = wy & ~7;
        last.from = 0;
        last.to = 256;
        if (layer != LEVEL_MAP) {
            enum { WORLD = 4096 };
            if (past_ends && layer && wx > WORLD - 512) last.x = wx -= WORLD;             /* (before the level's start) */
            int first = (wx - REACH) >> 3;
            bool wraps = layer && best < 32 * 4 && wraps_round(d, mw, bxr, map_y, layer, wx, wy);
            for (int i = 0; i < CELLS; i++) cells[i] = cell_of(layer, wx, first + i, wy >> 3, wraps);
            /* (a line that doesn't say what it shows has to be the level's for the most part) */
            enum { MOST_OF_IT = 20 };
            bool sure = layer == 0 && r[SUBSTATE] != LEAVING && (says ? told == 0 : best >= MOST_OF_IT * 4);
            for (int i = 0; i < 32 && sure; i++) {
                int cx = (wx >> 3) + i, cy = wy >> 3;
                uint16_t shows = d->vram[(map_y >> 3) * mw + (((bxr >> 3) + i) & (mw - 1))];
                if (shows != cells[cx - first]) changes_seen(cx, cy, shows, drawn_cell(cx, cy));
            }
            if (past_ends && layer) {
                while (last.from < 256 && drawn_cell((wx + last.from) >> 3, wy >> 3) == VDC_SIDE_NONE) last.from += 8 - ((wx + last.from) & 7);
                while (last.to > last.from && drawn_cell((wx + last.to - 1) >> 3, wy >> 3) == VDC_SIDE_NONE) last.to -= ((wx + last.to - 1) & 7) + 1;
            }
            layer_rows_now[layer] |= 1ull << (wy >> 3 & 63);
        }
    }
    line_layer[line] = (int8_t)last.layer;
    if (last.layer == LEVEL_MAP) return false;
    out->cells = cells;
    out->n = CELLS;
    out->x = ((last.x - REACH) >> 3) * 8 - last.x;
    out->row = map_y & 7;
    out->from = last.from;
    out->to = last.to;
    return true;
}

void level_goes_with_states(void)
{
    pce_add_state_extra(grid, sizeof grid);
    pce_add_state_extra(&where, sizeof where);
    pce_add_state_extra(shown, sizeof shown);
    pce_add_state_extra(layer_rows_now, sizeof layer_rows_now);
    pce_add_state_extra(repeats, sizeof repeats);
}

void level_sides(Pce *p, bool on)
{
    machine = p;
    vdc_set_side_source(on ? beside : NULL);
}
