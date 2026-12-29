/* Symphony's Richter: his pictures, as symphony_disc.c took them from the player's own disc, and how they get into
 * Rondo's picture. See symphony.h. */
#include "symphony_kept.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/disc.h"
#include "pce/video.h"

enum { THIRD_PLATE_AT = 0xF0 };      /* the number of his plates' pictures (view.h, THIRD_PLATE) */
enum { FRAMES_N = SYMPHONY_FRAMES, COLORS = SYMPHONY_COLORS, STEPS = SYMPHONY_STEPS, LONGEST = SYMPHONY_LONGEST };

static SymphonyKept kept;
static uint8_t *pixels;
static SymphonyPicture pictures[FRAMES_N];
static VdcPainting paintings[THIRD_PLATE_AT + SYMPHONY_PLATES];

/* ---- the file ---- */

bool symphony_load(const char *file)
{
    FILE *f = disc_fopen(file, "rb");
    if (!f) return false;
    static SymphonyKept k;
    uint8_t *px = NULL;
    bool ok = fread(&k, sizeof k, 1, f) == 1 && !memcmp(k.magic, SYMPHONY_MAGIC, sizeof k.magic) && k.pixels > 0 &&
              k.pixels <= SYMPHONY_ROOM && (px = malloc(k.pixels)) && fread(px, 1, k.pixels, f) == k.pixels;
    fclose(f);
    for (int n = 0; ok && n < FRAMES_N; n++)
        ok = k.frame[n].w <= LONGEST && k.frame[n].h <= LONGEST && k.frame[n].at + (uint32_t)k.frame[n].w * k.frame[n].h <= k.pixels;
    for (int a = 0; ok && a < SY_ACTS; a++) {
        int i = 0;
        while (i < STEPS && k.act[a][i].frames != 0 && k.act[a][i].frames != SYMPHONY_STAYS && k.act[a][i].picture < FRAMES_N) i++;
        ok = i > 0 && i < STEPS && (k.act[a][i].frames == SYMPHONY_STAYS || (k.act[a][i].frames == 0 && k.act[a][i].picture < i));
    }
    if (!ok) {
        free(px);
        return false;
    }
    vdc_set_paint(NULL);
    free(pixels);
    kept = k;
    pixels = px;
    for (int n = 0; n < FRAMES_N; n++) {
        pictures[n] = (SymphonyPicture){kept.frame[n].x, kept.frame[n].y, kept.frame[n].w, kept.frame[n].h};
        paintings[n] = (VdcPainting){kept.frame[n].w, kept.frame[n].h, false, pixels + kept.frame[n].at};
    }
    return true;
}

bool symphony_loaded(void) { return pixels != NULL; }

const SymphonyPicture *symphony_picture(int n)
{
    return pixels && n > 0 && n < FRAMES_N && pictures[n].w ? &pictures[n] : NULL;
}

const SymphonyStep *symphony_act(int act) { return kept.act[act]; }

/* ---- his colors ----
 *
 * He has the sixteen of his own game, but the game he is in still has its way with him: it takes the screen to black
 * and back, turns him to stone, colors him blue in the water, flashes. All that it does to the hero's palette. So
 * each of his colors goes by the one of this game's Richter that is most like it: as that one is now to what it
 * usually is, so is his to its own (video.c). What the palette usually is the game's own table says. */

enum { COLORS_BANK = 0x6C, ANIMATIONS = 0x1400, AS_USUAL = 9, FIRST_OF_HERO = 0x100 };
/* In the file menu the bank has the menu's: a list with all the background's palettes and all the sprites', of which
 * the third is Richter's on a file's page when he is the one chosen. */
enum { MODE = 0x30, FILE_MENU = 4, MENU_COLORS = 0x0E, RICHTERS = 2 };

static bool usual_colors(const Pce *p, uint32_t out[COLORS])
{
    const uint8_t *b = p->page[COLORS_BANK];
    if (!b) return false;
    bool menu = p->wram[MODE] == FILE_MENU;
    int second = menu ? 4 : 0, first = menu ? 2 * RICHTERS : 0;
    /* (addresses there are from $8000) */
#define BYTE(at) b[(at) & 0x1FFF]
#define WORD(at) (BYTE(at) | BYTE((at) + 1) << 8)
#define INSIDE(at) ((at) >= 0x8000 && (at) < 0x9FC0)
    int lists = WORD(ANIMATIONS);
    if (!INSIDE(lists)) return false;
    int list = WORD(lists + 2 * (menu ? MENU_COLORS : AS_USUAL));
    if (!INSIDE(list) || WORD(list + second + 2) != FIRST_OF_HERO || BYTE(list + second + 6) != 0xFF) return false;
    int packed = WORD(list + second + 4);
    if (!INSIDE(packed) || (menu ? BYTE(packed) < first + COLORS / 8 - 1 : BYTE(packed) != COLORS / 8 - 1)) return false;
    for (int i = 0; i < COLORS; i++) {
        int eight = packed + 9 * (first + i / 8);
        int low = BYTE(eight + 2 + i % 8), ninth = BYTE(eight + 1) >> (7 - i % 8) & 1;
        uint32_t r = low >> 3 & 7, g = low >> 6 | ninth << 2, bl = low & 7;
        out[i] = 0xFF000000u | r * 255 / 7 << 16 | g * 255 / 7 << 8 | bl * 255 / 7;
    }
    return true;
}

static int apart(uint32_t a, uint32_t b)
{
    int d = 0;
    for (int s = 0; s < 24; s += 8) {
        int c = (int)(a >> s & 0xFF) - (int)(b >> s & 0xFF);
        d += c * c;
    }
    return d;
}

static int nearest(uint32_t to, const uint32_t *of)
{
    int best = 1;
    for (int i = 2; i < COLORS; i++)
        if (apart(to, of[i]) < apart(to, of[best])) best = i;
    return best;
}

static VdcPaint paint;

static void match_colors(const Pce *p)
{
    uint32_t usual[COLORS];
    if (!usual_colors(p, usual) || (paint.known && !memcmp(usual, paint.usual, sizeof usual))) return;
    memcpy(paint.usual, usual, sizeof usual);
    for (int i = 1; i < COLORS; i++) {
        paint.like[i] = (uint8_t)nearest(kept.colors[i], usual);
        paint.recolored[i] = kept.colors[nearest(usual[i], kept.colors)];
    }
    paint.known = true;
}

/* ---- */

void symphony_start(void)
{
    vdc_shades_go_with_states();
    symphony_moves_go_with_states();
}

void symphony_frame(Pce *p, bool ready, bool run_held)
{
    ready = ready && pixels != NULL;
    if (ready) {
        memcpy(paint.own, kept.colors, sizeof paint.own);
        paint.list = paintings;
        paint.n = THIRD_PLATE_AT + SYMPHONY_PLATES;
        if (p->wram[MODE] == FILE_MENU)
            for (int n = 0; n < SYMPHONY_PLATES; n++) paintings[THIRD_PLATE_AT + n] = (VdcPainting){64, 16, true, symphony_plate(p, n)};
        match_colors(p);
    }
    vdc_set_paint(ready ? &paint : NULL);
    symphony_moves_on(p, ready, run_held);
}
