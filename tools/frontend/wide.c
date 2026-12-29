/* See wide.h. */
#include "wide.h"

#include <string.h>

#include "game.h"
#include "pictures.h"
#include "widescreen.h"

/* ---- menus ------------------------------------------------------------------------ */

/* The menus (title, file select) are drawn on a map that holds nothing of theirs past the
 * 256 pixels, but their backgrounds are rows of a few tiles that join seamlessly (the file
 * select's waves: 144-147 and 148-149 in any order). Each row is carried on past both
 * edges with the tile that most often follows (precedes) its edge tile across the picture,
 * seen at least twice. Art that does not repeat (the title's clouds, story scenes) has no
 * such tile and stays 4:3. */
static uint16_t side_l[64 * VDC_SIDE_TILES], side_r[64 * VDC_SIDE_TILES];   /* drawn */
static uint16_t try_l[64 * VDC_SIDE_TILES], try_r[64 * VDC_SIDE_TILES];     /* worked out */

#define PAIRS 4096
static uint32_t pair_key[PAIRS];
static uint16_t pair_n[PAIRS];
static uint16_t pair_used[PAIRS], n_used;   /* the slots in use */

static void pair_add(uint16_t a, uint16_t b)
{
    uint32_t key = (uint32_t)a << 16 | b, i = (key * 2654435761u) >> 20;
    while (pair_n[i] && pair_key[i] != key) i = (i + 1) & (PAIRS - 1);
    if (!pair_n[i]) {
        if (n_used >= PAIRS / 2) return;   /* (a map has far fewer) */
        pair_used[n_used++] = (uint16_t)i;
    }
    pair_key[i] = key;
    if (pair_n[i] < 0xFFFF) pair_n[i]++;
}

/* the tile seen most often after a (before it: before = true), at least twice (at least
 * once: once = true); or none */
static uint16_t pair_next_n(uint16_t a, bool before, bool once)
{
    uint16_t best = VDC_SIDE_NONE;
    int n = once ? 0 : 1;
    for (int u = 0; u < n_used; u++) {
        int i = pair_used[u];
        uint16_t x = (uint16_t)(pair_key[i] >> 16), y = (uint16_t)pair_key[i];
        if ((before ? y : x) == a && pair_n[i] > n) {
            n = pair_n[i];
            best = before ? x : y;
        }
    }
    return best;
}
static uint16_t pair_next(uint16_t a, bool before) { return pair_next_n(a, before, false); }

/* Works out the side tiles for the last frame's picture (ext a side); true when nearly all
 * of them could be, and then they are the ones drawn. */
static bool menu_sides(Pce *p, int ext)
{
    static const int map_w[4] = {32, 64, 128, 128};
    const Vdc *d = &p->vdc;
    int mw = map_w[(d->reg[9] >> 4) & 3], mh = (d->reg[9] & 0x40) ? 64 : 32;
    int rows = d->fb_h < PCE_FB_MAX_H ? d->fb_h : PCE_FB_MAX_H;
    if (rows <= 0 || d->fb_w - 2 * d->fb_wide != 256) return false;
    /* one sideways scroll for the whole picture */
    const uint16_t *rs = vdc_row_scroll(), *my = vdc_row_map_y();
    for (int y = 1; y < rows; y++)
        if (rs[y] != rs[0]) return false;
    int first = rs[0] >> 3, last = (rs[0] + 255) >> 3;
    bool shown[64] = {false};
    for (int y = 0; y < rows; y++) shown[(my[y] & (mh * 8 - 1)) >> 3] = true;
#define TILE(r, c) d->vram[(r) * mw + ((c) & (mw - 1))]
    for (int u = 0; u < n_used; u++) pair_n[pair_used[u]] = 0;
    n_used = 0;
    for (int r = 0; r < mh; r++)
        if (shown[r])
            for (int c = first; c < last; c++) pair_add(TILE(r, c), TILE(r, c + 1));
    int need = (ext + 7) / 8 + 1, filled = 0, total = 0;
    if (need > VDC_SIDE_TILES) need = VDC_SIDE_TILES;
    for (int r = 0; r < 64; r++) {
        uint16_t *l = &try_l[r * VDC_SIDE_TILES], *rt = &try_r[r * VDC_SIDE_TILES];
        uint16_t a = r < mh ? TILE(r, first) : VDC_SIDE_NONE, b = r < mh ? TILE(r, last) : VDC_SIDE_NONE;
        for (int k = 0; k < VDC_SIDE_TILES; k++) {
            a = a == VDC_SIDE_NONE ? a : pair_next(a, true);
            b = b == VDC_SIDE_NONE ? b : pair_next(b, false);
            l[k] = a;
            rt[k] = b;
            if (r < mh && shown[r] && k < need) {
                total += 2;
                filled += (a != VDC_SIDE_NONE) + (b != VDC_SIDE_NONE);
            }
        }
    }
#undef TILE
    if (!total || filled * 100 < total * 97) return false;
    memcpy(side_l, try_l, sizeof side_l);
    memcpy(side_r, try_r, sizeof side_r);
    return true;
}

/* (rows are counted from the room's top: the map row shown at the top of the picture. The
 * room is known by `mark`: map entries it has at those places, as rooms are numbered by the
 * way in: Stage 1's house is room 4 from a save state and room 1 walking in from the start.) */

/* Scrolling into the hall through the statue room's door, the camera comes in from the right
 * with the picture wide: left of the hall's wall the map was blank until the hall started and
 * its sides came in all at once. So while the hall's wall is in the picture, outside the hall
 * itself, its left side is drawn into the map beside it by place (vdc_set_map_fill, entries
 * flipped as the side is: VDC_FILL_FLIP), coming in with the scroll. */
static uint16_t hall_fill[64 * VDC_FILL_W];

/* The ending's credits (a story scene, $30 = 09, in the throne room's area and room): Richter
 * rides past sky, mountains and forest that loop round the whole 512-pixel map, each band at
 * its own speed, over grass that stands still and fills only the map's first 256 pixels (its
 * other half blank). Shown wide: the map as it is, and the grass's blank half filled with the
 * grass mirrored at both of its edges (into hall_fill, by map position). The scenes before
 * it (the castle's tower, its front, Richter on the cliff as it falls) are pictures of 256
 * pixels with nothing beside them: zoomed to fill the screen (Wide.zoom: by the host, at the
 * screen's size, so their pixels stay even), the sprites and flashes in them with it. ENDING_* for what it is, or 0. */
enum { ENDING_WIDE = 1, ENDING_ZOOM = 2 };
static int credits_fill(Pce *p)
{
    enum { STAGE = 0x81, LAST_STAGE = 0x10 };
    static const int map_w[4] = {32, 64, 128, 128};
    const Vdc *d = &p->vdc;
    const uint8_t *r = p->wram;
    int mw = map_w[(d->reg[9] >> 4) & 3], mh = (d->reg[9] & 0x40) ? 64 : 32;
    if (game_state(p) != RONDO_SCENE || r[STAGE] != LAST_STAGE || mw != 64 || mh != 64) return 0;
    int grass = 0, full = 0;
    for (int q = 0; q < 64 * VDC_FILL_W; q++) hall_fill[q] = VDC_SIDE_NONE;
    /* (the scene's rows, 0-31: the credits' names are written below them; the grass is the
     * half-filled rows below the last full one, the forest's foot, not the clouds above) */
    int half[32] = {0};
    for (int row = 0; row < 32; row++) {
        const uint16_t *m = &d->vram[row * mw];
        bool blank = true, own = false;
        /* (Maria's grass goes on for one cell) */
        for (int c = 33; c < 64; c++) if (m[c] != m[47]) blank = false;
        for (int c = 0; c < 32; c++) if (m[c] != m[47]) own = true;
        if (own && !blank) full = row + 1;
        half[row] = blank && own;
    }
    for (int row = full; row < 32; row++) {
        const uint16_t *m = &d->vram[row * mw];
        if (!half[row]) continue;
        grass++;
        for (int k = 0; k < 16; k++) {
            hall_fill[row * VDC_FILL_W + 32 + k] = m[31 - k] | VDC_FILL_FLIP;
            hall_fill[row * VDC_FILL_W + 63 - k] = m[k] | VDC_FILL_FLIP;
        }
    }
    /* (the scene's own map: mountains and forest all across it, the grass's half) */
    if (grass >= 4 && grass <= 12 && full >= 16) return ENDING_WIDE;
    /* ... and THE END after it (the credits faded out): its words in the first 256 pixels of
     * a map blank all round them, shown wide as it is (blank beside them, as above them); the
     * scenes' pictures likewise in the first 256 pixels, but filling them (zoomed); and the
     * black between them wide too, so the picture keeps its size */
    /* (the fire before them: flames all across the map, shown wide as they are) */
    if (full >= 20 && !grass) return ENDING_WIDE;
    if (full) return 0;
    for (int q = 0; q < 64 * VDC_FILL_W; q++) hall_fill[q] = VDC_SIDE_NONE;   /* (no words mirrored) */
    uint16_t blank = d->vram[32];
    int words = 0;
    for (int row = 0; row < 32; row++)
        for (int c = 0; c < 64; c++) {
            uint16_t e = d->vram[row * mw + c];
            if (e != blank && c >= 32) return 0;
            words += e != blank;
        }
    return words >= 24 * 24 ? ENDING_ZOOM : ENDING_WIDE;
}

/* ---- scenery ------------------------------------------------------------------------ */

static bool menu_wide(Wide *w, Pce *p, uint8_t s, int ext)
{
    /* menus (title, file select): wide once the sides have filled for a few frames in a
     * row; then kept, with the last sides that filled, through a while they do not (a page
     * of the menu sliding over: its frames reach the edges), so it does not flick back */
    bool menu = false;
    if (w->menus && (s == RONDO_TITLE || s == RONDO_SAVE_MENU || s == RONDO_GAME_OVER)) {
        bool good = menu_sides(p, ext);
        if (good) {
            w->menu_good = w->menu_good < MENU_FRAMES ? w->menu_good + 1 : MENU_FRAMES;
            /* (the continue screen comes straight from the wide level: wide at once, not
             * after MENU_FRAMES of 4:3) */
            if (s == RONDO_GAME_OVER) w->menu_good = MENU_FRAMES;
            w->menu_bad = 0;
        } else if (w->menu_good >= MENU_FRAMES && ++w->menu_bad > MENU_HOLD) {
            w->menu_good = 0;
        } else if (w->menu_good < MENU_FRAMES) {
            w->menu_good = 0;
        }
        menu = w->menu_good >= MENU_FRAMES;
    } else {
        w->menu_good = w->menu_bad = 0;
    }
    return menu;
}

static void menu_slides(Wide *w, bool menu)
{
    /* a menu sliding over to another page (its scroll moved in the last few frames): the
     * pages themselves across the whole picture (vdc_set_side_slide) */
    static uint16_t ground[64 * VDC_SIDE_TILES];
    static bool known;
    {
        int bxr = vdc_row_scroll()[0];
        if (bxr != w->menu_bxr) w->menu_moved = 0;
        else if (w->menu_moved < 255) w->menu_moved++;
        w->menu_bxr = bxr;
    }
    bool slides = menu && w->menu_moved < 4;
    if (!menu) known = false;
    if (menu && !slides && (vdc_row_scroll()[0] & 255) == 0) {
        memcpy(ground, side_l, sizeof ground);
        known = true;
    }
    vdc_set_side_slide(slides && known ? ground : NULL);
}

void wide_screens(Wide *w, Pce *p)
{
    uint8_t s = game_state(p);
    int ext = w->want;
    /* (demos are played 4:3) */
    bool want = ext > 0 && s != RONDO_TITLE && s != RONDO_PLAYING;
    bool menu = want && menu_wide(w, p, s, ext);
    if (!want) w->menu_good = w->menu_bad = 0;
    int ending = want && !menu ? credits_fill(p) : 0;
    vdc_set_side_tiles(menu ? side_l : NULL, menu ? side_r : NULL);
    vdc_set_hide_corner(menu || (want && (s == RONDO_SAVE_MENU || s == RONDO_GAME_OVER)));
    menu_slides(w, menu);
    vdc_set_map_fill(ending ? hall_fill : NULL);
    /* (wider than 16:9, zooming would cut off half of them) */
    enum { ZOOM_TO = 56 };
    if (ending == ENDING_ZOOM && ext > ZOOM_TO) ending = 0;
    w->zoom = ending == ENDING_ZOOM;
    if (view_in_play(p)) return;         /* (widescreen.h; GAME OVER over the level too) */
    vdc_set_side_source(NULL);           /* (the level's) */
    bool sprites = false, picture = ext > 0 && !menu && !ending && pictures_wide(p, ext, w->room_sides, &sprites);
    if (sprites || (menu && w->menu_moved < 4)) view_of_scene(ext);
    if (!menu && !ending && !picture) ext = 0;
    p->vdc.wide = w->active = ext;
    p->vdc.wide_x0 = 0;
    p->vdc.wide_x1 = 256 + 2 * ext;
    vdc_set_wide_shift(0);
}
