/* See level.h. */
#include "level.h"

#include <string.h>

enum {
    LAYERS = 8,
    /* work RAM: each scroll layer's place in the level, and what the raster splits show it with */
    X_LOW = 0x1E08, X_PAGE = 0x1E96, Y_LOW = 0x1E20, Y_PAGE = 0x1E8E,
    SHOWN_X_LOW = 0x1E39, SHOWN_X_HIGH = 0x1E42,
    BUSY = 0x33,                     /* the last frame's work is still going on */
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

uint16_t level_cell(const Pce *p, int cx, int cy)
{
    int blocks, bits;
    if (!find_tables(p, &blocks, &bits)) return VDC_SIDE_NONE;
    cx &= 511;
    cy &= 511;
    int screen = p->wram[GRID + (cy >> 5) * 16 + (cx >> 5)];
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

/* ---- the sides of a widened picture --------------------------------------------------------- */

static Pce *machine;
static struct { int x, y; } shown[LAYERS];       /* where each layer is in the picture being drawn */
static int8_t line_layer[PCE_FB_MAX_H];
const int8_t *level_line_layers(void) { return line_layer; }

/* The game hands the layers' places on to the raster splits first thing in its vertical blank interrupt,
 * then moves them on for the next picture. */
static void at_blank(Pce *p)
{
    const uint8_t *r = p->wram;
    if (r[BUSY]) return;
    for (int k = 0; k < LAYERS; k++) {
        shown[k].x = (r[X_PAGE + k] & 15) << 8 | r[X_LOW + k];
        shown[k].y = (r[Y_PAGE + k] & 15) << 8 | r[Y_LOW + k];
    }
}

enum { CELLS = PCE_FB_MAX_W / 8 + 2, NEAR = 32 };

/* how many of the 32 cells the picture shows from the map's row are the level's for a layer whose left edge
 * is at world x, y */
static int agreeing(const Vdc *d, int mw, int bxr, int map_y, int x, int y)
{
    const uint16_t *row = &d->vram[(map_y >> 3) * mw];
    int n = 0;
    for (int i = 0; i < 32; i++) n += row[((bxr >> 3) + i) & (mw - 1)] == level_cell(machine, (x >> 3) + i, y >> 3);
    return n;
}

static bool beside(const Vdc *d, int line, int bxr, int map_y, VdcSideLine *out)
{
    static const int map_w[4] = {32, 64, 128, 128};
    static uint16_t cells[CELLS];
    static struct { int bxr, row, layer, x, y; } last;
    int mw = map_w[(d->reg[9] >> 4) & 3];
    if (line == 0) last.layer = LEVEL_MAP, last.row = -1;
    if (last.row != map_y >> 3 || last.bxr != bxr) {
        const uint8_t *r = machine->wram;
        int best = 32 / 2, layer = LEVEL_MAP, wx = 0, wy = 0;
        for (int k = 0; k < LAYERS; k++) {
            /* (a row can be moved about a layer's place: waves, a shaking picture) */
            int off = ((bxr - (r[SHOWN_X_LOW + k] | r[SHOWN_X_HIGH + k] << 8) + 256) & 511) - 256;
            if (off < -NEAR || off > NEAR) continue;
            int at = ((bxr - shown[k].x + 256) & 511) - 256;
            if (at < -NEAR || at > NEAR) continue;
            int x = shown[k].x + at, dy = (map_y - shown[k].y) & 511, y = shown[k].y + (dy >= 384 ? dy - 512 : dy);
            int n = agreeing(d, mw, bxr, map_y, x, y) * 2 + (off == 0) + (k == last.layer);
            if (n > best) best = n, layer = k, wx = x, wy = y;
        }
        if (best < 32) layer = LEVEL_MAP;       /* (half the cells at least) */
        last.bxr = bxr;
        last.row = map_y >> 3;
        last.layer = layer;
        last.x = wx;
        last.y = wy & ~7;
        if (layer != LEVEL_MAP) {
            int first = (wx - VDC_WIDE_MAX) >> 3;
            for (int i = 0; i < CELLS; i++) cells[i] = level_cell(machine, first + i, wy >> 3);
        }
    }
    line_layer[line] = (int8_t)last.layer;
    if (last.layer == LEVEL_MAP) return false;
    out->cells = cells;
    out->n = CELLS;
    out->x = ((last.x - VDC_WIDE_MAX) >> 3) * 8 - last.x;
    out->row = map_y & 7;
    return true;
}

void level_sides(Pce *p, bool on)
{
    machine = p;
    pce_set_blank_hook(on ? at_blank : NULL);
    vdc_set_side_source(on ? beside : NULL);
}
