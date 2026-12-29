/* Symphony's Richter: his pictures, from the player's own disc. See symphony.h.
 *
 * On the disc (ISO 9660, sectors of 2352 bytes) he has a file of his own, BIN/RIC.BIN, the program of his part with
 * everything he is drawn from; its palette is with the common pictures in BIN/F_GAME2.BIN. Both are asked for by
 * name, and the program has to be the one these places are known for. */
#include "symphony.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/disc.h"
#include "pce/video.h"

/* ---- where things are in the American version's RIC.BIN ---- */
enum {
    LOADED_AT = 0x8013C000,          /* where the console has it: its pointers count from there */
    SPRITES = 0x20, SPRITES_N = 197, /* pointers to pictures: width, height, X, Y, then two pixels a byte */
    FRAMES = 0x170AC, FRAMES_N = 213,/* pointers to: which picture, X, Y */
    PALETTE = 0x40400, COLORS = 16,  /* in F_GAME2.BIN */
    STEPS = 64,                      /* of one act at most */
    LONGEST = 64,                    /* a picture's width and height */
};
#define KNOWN 0xb3348209853ae73bull  /* FNV-1a of the file */

/* the acts, in the order of enum SymphonyAct */
static const int ACT_AT[SY_ACTS] = {
    0x19394, 0x1939C, 0x193BC, 0x19488, 0x194B0, 0x194C0, 0x194C8, 0x194D0, 0x194E0,
    0x194F0, 0x1950C, 0x19528, 0x19534, 0x1955C, 0x19670, 0x19750, 0x1977C, 0x19788, 0x1979C,
    0x197D8,
};

/* ---- what is kept of it: this, as it is, is the file ---- */
#define MAGIC "RondoSy1"
typedef struct {
    char magic[8];
    uint32_t colors[COLORS];
    struct { int16_t x, y; uint8_t w, h, pad[2]; uint32_t at; } frame[FRAMES_N];
    SymphonyStep act[SY_ACTS][STEPS];
    uint32_t pixels;                 /* how many follow, a byte each: 0 nothing there, else the color */
} Kept;

static Kept kept;
static uint8_t *pixels;
static SymphonyPicture pictures[FRAMES_N];
static VdcPainting paintings[FRAMES_N];

/* ---- the disc ---- */

enum { SECTOR = 2048 };
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* A name in the directory at sector `at`: where it is, and how long. */
static bool find(const Disc *disc, uint32_t at, uint32_t size, const char *name, uint32_t *r_at, uint32_t *r_size)
{
    uint8_t s[SECTOR];
    size_t n = strlen(name);
    for (uint32_t k = 0; k < (size + SECTOR - 1) / SECTOR && k < 64; k++) {
        if (!disc_read_data(disc, (int)(at + k), 1, s)) return false;
        for (int o = 0; o + 34 <= SECTOR && s[o] >= 34 && o + s[o] <= SECTOR; o += s[o]) {
            int len = s[o + 32];
            if (o + 33 + len > SECTOR || (size_t)len < n || memcmp(s + o + 33, name, n)) continue;
            if ((size_t)len > n && s[o + 33 + n] != ';') continue;
            *r_at = le32(s + o + 2);
            *r_size = le32(s + o + 10);
            return true;
        }
    }
    return false;
}

static uint8_t *read_file(const Disc *disc, uint32_t at, uint32_t size)
{
    if (size == 0 || size > 0x800000) return NULL;
    uint32_t sectors = (size + SECTOR - 1) / SECTOR;
    uint8_t *b = malloc((size_t)sectors * SECTOR);
    if (b && !disc_read_data(disc, (int)at, (int)sectors, b)) {
        free(b);
        b = NULL;
    }
    return b;
}

static uint64_t hash(const uint8_t *b, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001b3ull;
    return h;
}

/* ---- his part of it ---- */

/* a pointer in the program, as a place in its file; 0: none */
static uint32_t pointer(const uint8_t *b, uint32_t size, uint32_t at)
{
    uint32_t to = le32(b + at) - (uint32_t)LOADED_AT;
    return to < size - 4 ? to : 0;
}

static bool take_frames(const uint8_t *b, uint32_t size, Kept *k, uint8_t *px, uint32_t room)
{
    for (int n = 0; n < FRAMES_N; n++) {
        uint32_t f = pointer(b, size, FRAMES + 4 * (uint32_t)n);
        if (f == 0) continue;
        uint16_t which = le16(b + f);
        if (!(which & 0x8000)) continue;                    /* (made of several: none of his moves here) */
        if ((which &= 0x7FFF) >= SPRITES_N) return false;
        uint32_t s = pointer(b, size, SPRITES + 4 * (uint32_t)which);
        if (s == 0) continue;
        int w = b[s], h = b[s + 1];
        if (w == 0 || h == 0 || w > LONGEST || h > LONGEST || s + 4 + (uint32_t)(w * h + 1) / 2 > size) return false;
        if (k->pixels + (uint32_t)(w * h) > room) return false;
        k->frame[n].x = (int16_t)((int16_t)le16(b + f + 2) + (int8_t)b[s + 2]);
        k->frame[n].y = (int16_t)((int16_t)le16(b + f + 4) + (int8_t)b[s + 3]);
        k->frame[n].w = (uint8_t)w;
        k->frame[n].h = (uint8_t)h;
        k->frame[n].at = k->pixels;
        for (int i = 0; i < w * h; i++) {
            uint8_t two = b[s + 4 + (uint32_t)i / 2];
            px[k->pixels++] = i & 1 ? two >> 4 : two & 15;
        }
    }
    return true;
}

static bool take_acts(const uint8_t *b, uint32_t size, Kept *k)
{
    for (int a = 0; a < SY_ACTS; a++)
        for (int i = 0;; i++) {
            uint32_t at = (uint32_t)(ACT_AT[a] + 4 * i);
            if (i == STEPS || at + 4 > size) return false;
            uint16_t frames = le16(b + at), what = le16(b + at + 2);
            if (frames >= 0xFFFE) {                         /* (it stays so, or goes over to standing still) */
                k->act[a][i] = (SymphonyStep){SYMPHONY_STAYS, 0};
                break;
            }
            k->act[a][i] = (SymphonyStep){frames, what & 0x1FF};
            if (frames == 0) break;
            if ((what & 0x1FF) >= FRAMES_N) return false;
        }
    return true;
}

static void take_colors(const uint8_t *b, Kept *k)
{
    for (int i = 0; i < COLORS; i++) {
        uint16_t c = le16(b + PALETTE + 2 * i);
        uint32_t rd = c & 31, g = c >> 5 & 31, bl = c >> 10 & 31;
        k->colors[i] = 0xFF000000u | rd * 255 / 31 << 16 | g * 255 / 31 << 8 | bl * 255 / 31;
    }
}

bool symphony_read_disc(const char *path, const char *file, char *err, int err_len)
{
    static Disc disc;
    uint32_t at, size, dir, dir_size, pal_at, pal_size;
    uint8_t s[SECTOR], *ric = NULL, *pal = NULL, *px = NULL;
    enum { ROOM = FRAMES_N * LONGEST * LONGEST };
    Kept *k = calloc(1, sizeof *k);
    bool ok = false;
    if (!disc_open(&disc, path, err, err_len)) {
        free(k);
        return false;
    }
    const DiscTrack *t = disc_track(&disc, 1);
    const char *why = "This is not a disc image of Symphony of the Night for the PlayStation.";
    if (!k || !t || !t->data || !disc_read_data(&disc, t->lba + 16, 1, s) || memcmp(s + 1, "CD001", 5)) goto done;
    if (!find(&disc, le32(s + 156 + 2), le32(s + 156 + 10), "BIN", &dir, &dir_size) ||
        !find(&disc, dir, dir_size, "RIC.BIN", &at, &size) || !find(&disc, dir, dir_size, "F_GAME2.BIN", &pal_at, &pal_size)) goto done;
    why = "The disc image could not be read: it may be damaged.";
    ric = read_file(&disc, at, size);
    pal = read_file(&disc, pal_at, pal_size);
    px = malloc(ROOM);
    if (!ric || !pal || !px || pal_size < PALETTE + 2 * COLORS) goto done;
    why = "This is another version of Symphony of the Night. It has to be the American one for the PlayStation (SLUS-00067).";
    if (hash(ric, size) != KNOWN) goto done;
    memcpy(k->magic, MAGIC, sizeof k->magic);
    if (!take_frames(ric, size, k, px, ROOM) || !take_acts(ric, size, k)) goto done;
    take_colors(pal, k);
    why = "His pictures could not be written to the profile folder.";
    FILE *f = disc_fopen(file, "wb");
    if (!f) goto done;
    ok = fwrite(k, sizeof *k, 1, f) == 1 && fwrite(px, 1, k->pixels, f) == k->pixels;
    ok = fclose(f) == 0 && ok;
done:
    disc_close(&disc);
    if (!ok) snprintf(err, (size_t)err_len, "%s", why);
    free(ric);
    free(pal);
    free(px);
    free(k);
    return ok;
}

/* ---- the file ---- */

bool symphony_load(const char *file)
{
    FILE *f = disc_fopen(file, "rb");
    if (!f) return false;
    static Kept k;
    uint8_t *px = NULL;
    bool ok = fread(&k, sizeof k, 1, f) == 1 && !memcmp(k.magic, MAGIC, sizeof k.magic) && k.pixels > 0 &&
              k.pixels <= FRAMES_N * LONGEST * LONGEST && (px = malloc(k.pixels)) && fread(px, 1, k.pixels, f) == k.pixels;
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
        paintings[n] = (VdcPainting){kept.frame[n].w, kept.frame[n].h, pixels + kept.frame[n].at};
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

static bool usual_colors(const Pce *p, uint32_t out[COLORS])
{
    const uint8_t *b = p->page[COLORS_BANK];
    if (!b) return false;
    /* (addresses there are from $8000) */
#define BYTE(at) b[(at) & 0x1FFF]
#define WORD(at) (BYTE(at) | BYTE((at) + 1) << 8)
#define INSIDE(at) ((at) >= 0x8000 && (at) < 0x9FC0)
    int lists = WORD(ANIMATIONS);
    if (!INSIDE(lists)) return false;
    int list = WORD(lists + 2 * AS_USUAL);
    if (!INSIDE(list) || WORD(list + 2) != FIRST_OF_HERO || BYTE(list + 6) != 0xFF) return false;
    int packed = WORD(list + 4);
    if (!INSIDE(packed) || BYTE(packed) != COLORS / 8 - 1) return false;
    for (int i = 0; i < COLORS; i++) {
        int eight = packed + 9 * (i / 8);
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

void symphony_frame(Pce *p, bool on, bool run_held)
{
    on = on && pixels != NULL;
    if (on) {
        memcpy(paint.own, kept.colors, sizeof paint.own);
        paint.list = paintings;
        paint.n = FRAMES_N;
        match_colors(p);
    }
    vdc_set_paint(on ? &paint : NULL);
    symphony_moves_on(p, on, run_held);
}
