/* Symphony's Richter among those to choose from: how he stands on a file's page (PLAYER SELECT) and the plate with his
 * name there. See symphony.h; when he is shown and which way the plate turns is with the page itself, in
 * decomp/src/scenes/third_hero.c.
 *
 * The page's own plates say RICHTER and MARIA, in marble with golden letters, straight and tilted each way for when they
 * turn over. His is put together from what is in video RAM with the page: the marble of the two plates where no
 * letter is on it, and the menu's font, which has the shapes of the plates' letters. */
#include "symphony.h"

#include <string.h>

#include "pce/video.h"

/* ---- how he stands ---- */

/* He waits as he stands in play; chosen, he throws out his arm and then folds his arms, as the other Richter has. */
static const struct { uint8_t until, picture; } CHOSEN[] = {
    {5, 164}, {30, 168}, {36, 164}, {44, 177}, {50, 176}, {56, 175}, {62, 174}, {68, 173}
};
enum { WAITS = 1, ARMS_FOLDED = 172 };

uint8_t symphony_stands(int frames)
{
    if (frames < 0) return WAITS;
    for (int n = 0; n < (int)(sizeof CHOSEN / sizeof *CHOSEN); n++)
        if (frames < CHOSEN[n].until) return CHOSEN[n].picture;
    return ARMS_FOLDED;
}

/* ---- his plate ---- */

enum { W = 64, H = 16, LETTERS = 8, GLYPH = 8, GLYPH_ROWS = 7, MOST_ROWS = 8 };
static const char NAME[LETTERS + 1] = "SYMPHONY";
static uint8_t plates[SYMPHONY_PLATES][H][W];

/* video RAM: the plates' two halves by pattern (32 by 16 each), RICHTER's and MARIA's; the font's A */
typedef struct { uint16_t left, right; } Halves;
static const struct { Halves plate[2]; uint8_t shadow_beside, shadow_below; uint8_t rows[MOST_ROWS]; } FROM[SYMPHONY_PLATES] = {
    {{{0x284, 0x2A4}, {0x290, 0x2B0}}, 9, 8, {0, 1, 2, 2, 3, 4, 5, 6}},
    {{{0x280, 0x2A0}, {0x28C, 0x2AC}}, 7, 0, {0, 1, 3, 4, 5, 6}},
    {{{0x288, 0x2A8}, {0x294, 0x2B4}}, 7, 0, {0, 1, 3, 4, 5, 6}},
};
enum { FONT_A = 0x121 };
/* a plate's colors: the marble's, and from which on they are the letters' */
enum { MARBLE_FROM = 2, MARBLE_TO = 6, GOLD = 10 };
static bool marble(uint8_t c) { return c >= MARBLE_FROM && c <= MARBLE_TO; }

static void read_half(const uint16_t *vram, uint16_t pattern, uint8_t to[H][W], int x0)
{
    for (int half = 0; half < 2; half++) {
        const uint16_t *planes = &vram[((pattern >> 1) + half) * 64];
        for (int y = 0; y < H; y++)
            for (int x = 0; x < 16; x++) {
                uint8_t c = 0;
                for (int k = 0; k < 4; k++) c |= (uint8_t)((planes[16 * k + y] >> (15 - x) & 1) << k);
                to[y][x0 + 16 * half + x] = c;
            }
    }
}

static void read_glyph(const uint16_t *vram, char letter, bool to[GLYPH_ROWS][GLYPH])
{
    const uint16_t *t = &vram[(FONT_A + letter - 'A') * 16];
    for (int y = 0; y < GLYPH_ROWS; y++) {
        uint8_t ink = (uint8_t)(t[y] | t[y] >> 8 | t[8 + y] | t[8 + y] >> 8);
        for (int x = 0; x < GLYPH; x++) to[y][x] = ink >> (7 - x) & 1;
    }
}

static int first_ink(bool row[GLYPH]) { int x = 0; while (x < GLYPH && !row[x]) x++; return x; }
static int last_ink(bool row[GLYPH]) { int x = GLYPH - 1; while (x >= 0 && !row[x]) x--; return x; }

/* In how many rows the second letter, `after` pixels behind the first, would touch it. */
static int touches(bool a[GLYPH_ROWS][GLYPH], bool b[GLYPH_ROWS][GLYPH], int after)
{
    int n = 0;
    for (int y = 0; y < GLYPH_ROWS; y++) n += last_ink(a[y]) >= 0 && first_ink(b[y]) < GLYPH && last_ink(a[y]) + 1 >= first_ink(b[y]) + after;
    return n;
}

/* Where each letter goes, a pixel between them; where that is too wide, those stand closer that touch least. */
static void set_letters(bool glyph[LETTERS][GLYPH_ROWS][GLYPH], int x[LETTERS])
{
    int apart[LETTERS - 1], width, last = 0;
    for (int n = 0; n < LETTERS - 1; n++) {
        apart[n] = 0;
        while (apart[n] < GLYPH + 1 && touches(glyph[n], glyph[n + 1], apart[n])) apart[n]++;
    }
    for (int y = 0; y < GLYPH_ROWS; y++)
        if (last_ink(glyph[LETTERS - 1][y]) >= last) last = last_ink(glyph[LETTERS - 1][y]) + 1;
    bool closer[LETTERS - 1] = {false};
    for (;;) {
        width = last;
        for (int n = 0; n < LETTERS - 1; n++) width += apart[n];
        if (width <= W - 3) break;
        int best = -1, least = GLYPH_ROWS + 1;
        for (int n = 0; n < LETTERS - 1; n++) {
            int t = touches(glyph[n], glyph[n + 1], apart[n] - 1);
            if (!closer[n] && t < least) {
                best = n;
                least = t;
            }
        }
        if (best < 0) break;
        closer[best] = true;
        apart[best]--;
    }
    x[0] = 1 + (W - 2 - width) / 2;
    for (int n = 1; n < LETTERS; n++) x[n] = x[n - 1] + apart[n - 1];
}

static void make_plate(const uint16_t *vram, int which, bool glyph[LETTERS][GLYPH_ROWS][GLYPH], const int at[LETTERS])
{
    uint8_t from[2][H][W], (*out)[W] = plates[which];
    for (int n = 0; n < 2; n++) {
        read_half(vram, FROM[which].plate[n].left, from[n], 0);
        read_half(vram, FROM[which].plate[n].right, from[n], W / 2);
    }
    memcpy(out, from[0], sizeof from[0]);
    /* the lines with letters, and what gold each has most of */
    int first = -1, rows = 0;
    uint8_t gold[MOST_ROWS];
    for (int y = 0; y < H && rows < MOST_ROWS; y++) {
        int n[16] = {0}, most = GOLD, all = 0;
        for (int x = 1; x < W - 1; x++) n[from[0][y][x] & 15]++;
        for (int c = GOLD; c < 16; c++) {
            all += n[c];
            if (n[c] > n[most]) most = c;
        }
        if (all < W / 8) continue;
        if (first < 0) first = y;
        gold[rows++] = (uint8_t)most;
    }
    if (rows == 0) return;
    /* the letters off: marble from the other plate, or from further along */
    bool below = FROM[which].shadow_below != 0;
    for (int y = first - below; y < first + rows + 2 * below && y < H; y++)
        for (int x = 1; y >= 0 && x < W - 1; x++)
            for (int k = 0; k < W - 2; k++) {
                int there = 1 + (x - 1 + 7 * k) % (W - 2);
                uint8_t c = marble(from[0][y][there]) ? from[0][y][there] : from[1][y][there];
                if (!marble(c)) continue;
                out[y][x] = c;
                break;
            }
    /* and his on, their shadows first */
    for (int pass = 0; pass < 2; pass++)
        for (int n = 0; n < LETTERS; n++)
            for (int r = 0; r < rows; r++)
                for (int c = 0; c < GLYPH; c++) {
                    if (!glyph[n][FROM[which].rows[r]][c]) continue;
                    int x = at[n] + c, y = first + r;
                    if (pass) {
                        out[y][x] = gold[r];
                        continue;
                    }
                    if (x > 1) out[y][x - 1] = FROM[which].shadow_beside;
                    if (x < W - 2) out[y][x + 1] = below ? FROM[which].shadow_below : FROM[which].shadow_beside;
                    if (!below || y + 1 >= H) continue;
                    out[y + 1][x] = FROM[which].shadow_below;
                    if (x < W - 2) out[y + 1][x + 1] = FROM[which].shadow_below;
                }
}

/* Made again when what they are made of has changed (another disc's font). */
const uint8_t *symphony_plate(const Pce *p, int which)
{
    enum { SPRITES = 0x280 / 2 * 64, SPRITES_N = (0x2B8 - 0x280) / 2 * 64, FONT = FONT_A * 16, FONT_N = 26 * 16 };
    static uint16_t made_of[SPRITES_N + FONT_N];
    static bool made;
    const uint16_t *vram = p->vdc.vram;
    if (!made || memcmp(made_of, vram + SPRITES, SPRITES_N * 2) || memcmp(made_of + SPRITES_N, vram + FONT, FONT_N * 2)) {
        memcpy(made_of, vram + SPRITES, SPRITES_N * 2);
        memcpy(made_of + SPRITES_N, vram + FONT, FONT_N * 2);
        made = true;
        static bool glyph[LETTERS][GLYPH_ROWS][GLYPH];
        int at[LETTERS];
        for (int n = 0; n < LETTERS; n++) read_glyph(vram, NAME[n], glyph[n]);
        set_letters(glyph, at);
        for (int n = 0; n < SYMPHONY_PLATES; n++) make_plate(vram, n, glyph, at);
    }
    return plates[which][0];
}
