/* Symphony's heroes: their pictures, as symphony_disc.c took them from the player's own disc, and how they get into
 * Rondo's picture. See symphony.h. */
#include "symphony_kept.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/disc.h"
#include "pce/state.h"
#include "pce/video.h"

const SymphonyHero SYMPHONY[SY_HEROES] = {
    {"symphony_richter.bin", "Symphony's Richter", "BELMONT"},
    {"symphony_maria.bin", "Symphony's Maria", "RENARD"},
    {"symphony_alucard.bin", "Alucard", "ALUCARD"},
};

enum { COLORS = SYMPHONY_COLORS, PICTURES = SYMPHONY_PICTURES, LONGEST = SYMPHONY_LONGEST };

static struct {
    SymphonyKept kept;
    uint8_t *pixels;                 /* NULL: not loaded */
    SymphonyPicture picture[PICTURES];
} heroes[SY_HEROES];
_Static_assert(SY_HEROES * SYMPHONY_SETS <= VDC_PAINT_SETS, "the chip has too few sets of colors");
static VdcPainting paintings[SYMPHONY_PAINTINGS];
static VdcPaint paint;

/* ---- the file ---- */

static bool read_2_0(FILE *f, SymphonyKept *k)
{
    static SymphonyKept2_0 old;
    if (fread(&old, sizeof old, 1, f) != 1) return false;
    memset(k, 0, sizeof *k);
    k->hero = SY_RICHTER;
    k->pixels = old.pixels;
    memcpy(k->colors[0], old.colors, sizeof old.colors);
    memcpy(k->act, old.act, sizeof old.act);
    for (int n = 0; n < SYMPHONY_FRAMES_2_0; n++) {
        k->frame[n].x = old.frame[n].x;
        k->frame[n].y = old.frame[n].y;
        k->frame[n].w = old.frame[n].w;
        k->frame[n].h = old.frame[n].h;
        k->frame[n].at = old.frame[n].at;
    }
    return true;
}

static bool act_is_whole(const SymphonyStep *s)
{
    int i = 0;
    while (i < SYMPHONY_STEPS && s[i].frames != 0 && s[i].frames != SYMPHONY_STAYS && s[i].picture < PICTURES) i++;
    if (i == 0) return s[0].frames == 0 && s[0].picture == 0;                /* not there */
    return i < SYMPHONY_STEPS && (s[i].frames == SYMPHONY_STAYS || (s[i].frames == 0 && s[i].picture < i));
}

bool symphony_load(int hero, const char *dir)
{
    char file[1200], magic[8];
    snprintf(file, sizeof file, "%s%s", dir, SYMPHONY[hero].file);
    FILE *f = disc_fopen(file, "rb");
    if (!f) return false;
    static SymphonyKept k;
    uint8_t *px = NULL;
    bool ok = fread(magic, sizeof magic, 1, f) == 1 && fseek(f, 0, SEEK_SET) == 0;
    if (ok && hero == SY_RICHTER && !memcmp(magic, SYMPHONY_MAGIC_2_0, sizeof magic)) ok = read_2_0(f, &k);
    else ok = ok && !memcmp(magic, SYMPHONY_MAGIC, sizeof magic) && fread(&k, sizeof k, 1, f) == 1 && k.hero == (uint32_t)hero;
    ok = ok && k.pixels > 0 && k.pixels <= SYMPHONY_ROOM && (px = malloc(k.pixels)) && fread(px, 1, k.pixels, f) == k.pixels;
    for (int n = 0; ok && n < PICTURES; n++)
        ok = k.frame[n].w <= LONGEST && k.frame[n].h <= LONGEST && k.frame[n].set < SYMPHONY_SETS &&
             (uint64_t)k.frame[n].at + (uint32_t)k.frame[n].w * k.frame[n].h <= k.pixels;
    for (int a = 0; ok && a < SYMPHONY_ACTS; a++) ok = act_is_whole(k.act[a]);
    if (!ok) {
        fclose(f);
        free(px);
        return false;
    }
    symphony_voices_load(hero, f);
    fclose(f);
    vdc_set_paint(NULL);
    free(heroes[hero].pixels);
    heroes[hero].kept = k;
    heroes[hero].pixels = px;
    for (int n = 0; n < PICTURES; n++) {
        heroes[hero].picture[n] = (SymphonyPicture){k.frame[n].x, k.frame[n].y, k.frame[n].w, k.frame[n].h};
        paintings[symphony_painting(hero, n)] =
            (VdcPainting){k.frame[n].w, k.frame[n].h, false, (uint8_t)(hero * SYMPHONY_SETS + k.frame[n].set), k.frame[n].light != 0, px + k.frame[n].at};
    }
    paint.known = false;
    return true;
}

bool symphony_loaded(int hero) { return heroes[hero].pixels != NULL; }

const SymphonyPicture *symphony_picture(int hero, int n)
{
    return heroes[hero].pixels && n > 0 && n < PICTURES && heroes[hero].picture[n].w ? &heroes[hero].picture[n] : NULL;
}

const SymphonyStep *symphony_act(int hero, int act) { return heroes[hero].kept.act[act]; }

/* ---- their colors ----
 *
 * They have the sixteen of their own game, but the game they are in still has its way with them: it takes the screen to
 * black and back, turns them to stone, colors them blue in the water, flashes. All that it does to the hero's palette. So
 * each of their colors goes by the one of this game's Richter that is most like it: as that one is now to what it
 * usually is, so is theirs to its own (video.c). What the palette usually is the game's own table says. */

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

/* who plays: whose colors what is left of the game's Richter has (his pieces on stairs) */
static void match_colors(const Pce *p, int who)
{
    static int recolored_for = -1;
    uint32_t usual[COLORS];
    if (!usual_colors(p, usual) || (paint.known && who == recolored_for && !memcmp(usual, paint.usual, sizeof usual))) return;
    memcpy(paint.usual, usual, sizeof usual);
    for (int hero = 0; hero < SY_HEROES; hero++)
        for (int set = 0; set < SYMPHONY_SETS; set++) {
            VdcPaintColors *c = &paint.set[hero * SYMPHONY_SETS + set];
            for (int i = 1; i < COLORS; i++) c->like[i] = (uint8_t)nearest(c->own[i], usual);
        }
    for (int i = 1; i < COLORS; i++) paint.recolored[i] = heroes[who].kept.colors[0][nearest(usual[i], heroes[who].kept.colors[0])];
    recolored_for = who;
    paint.known = true;
}

/* ---- */

static unsigned ready_last;          /* symphony_frame's */
static bool run_last;
static void state_is_back(Pce *p)
{
    symphony_quiet();
    symphony_state_loaded(p);
    symphony_frame(p, ready_last, run_last);
}

void symphony_start(void)
{
    vdc_shades_go_with_states();
    symphony_moves_go_with_states();
    pce_state_tell(state_is_back);
}

void symphony_frame(Pce *p, unsigned ready, bool run_held)
{
    ready_last = ready;
    run_last = run_held;
    int who = symphony_who_plays(p) - SY_PLAYERS;
    for (int hero = 0; hero < SY_HEROES; hero++) {
        if (!symphony_loaded(hero)) ready &= ~(1u << hero);
        for (int set = 0; set < SYMPHONY_SETS; set++)
            memcpy(paint.set[hero * SYMPHONY_SETS + set].own, heroes[hero].kept.colors[set], sizeof paint.set[0].own);
        if (!(ready >> hero & 1) || p->wram[MODE] != FILE_MENU) continue;
        for (int n = 0; n < SYMPHONY_PLATES; n++)
            paintings[SYMPHONY_FIRST_PLATE + hero * SYMPHONY_PLATES + n] = (VdcPainting){64, 16, true, 0, false, symphony_plate(p, hero, n)};
    }
    if (ready) {
        paint.list = paintings;
        paint.n = SYMPHONY_PAINTINGS;
        match_colors(p, who < 0 ? 0 : who);
    }
    vdc_set_paint(ready ? &paint : NULL);
    symphony_moves_on(p, ready, run_held);
}
