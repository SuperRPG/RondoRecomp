/* Symphony's Richter, taken from the player's own disc of Symphony of the Night: his pictures, his colors and the acts
 * they are shown in. See symphony.h, and symphony_kept.h for what is written.
 *
 * Two versions of the game are known, both with their files on an ordinary ISO 9660 disc:
 *
 * PlayStation, the American one: BIN/RIC.BIN is the program of his part, with everything he is drawn from; his palette
 * is with the common pictures in BIN/F_GAME2.BIN.
 *
 * Saturn: RICHTER.PRG is the program of his part, with the palette and the lists; his pictures are in RICHTER.CHR, each
 * packed on its own. They are the PlayStation's, but as this version shows 320 pixels a line instead of 256, each was
 * made 5/4 as wide by having every fifth column twice. Rondo shows 256 as well: those columns are left out again. The
 * acts are the same ones, step by step.
 *
 * The files are asked for by name, and the program has to be the one these places are known for. */
#include "symphony_kept.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/disc.h"

/* ---- where things are in the PlayStation's files ---- */
enum {
    LOADED_AT = 0x8013C000,          /* where the console has RIC.BIN: its pointers count from there */
    SPRITES = 0x20, SPRITES_N = 197, /* pointers to pictures: width, height, X, Y, then two pixels a byte */
    FRAMES = 0x170AC,                /* pointers to: which picture, X, Y */
    PALETTE = 0x40400,               /* in F_GAME2.BIN */
};
#define KNOWN 0xb3348209853ae73bull  /* FNV-1a of RIC.BIN */

/* the acts, in the order of enum SymphonyAct */
static const uint32_t ACT_AT[SY_ACTS] = {
    0x19394, 0x1939C, 0x193BC, 0x19488, 0x194B0, 0x194C0, 0x194C8, 0x194D0, 0x194E0,
    0x194F0, 0x1950C, 0x19528, 0x19534, 0x1955C, 0x19670, 0x19750, 0x1977C, 0x19788, 0x1979C,
    0x197D8,
};

/* ---- and in the Saturn's ---- */
enum {
    SATURN_LOADED_AT = 0x060A5000,   /* RICHTER.PRG */
    SATURN_PACKED = 0x1DFE8,         /* for each picture: where it is (counted from the first), how long */
    SATURN_PALETTE = 0x1B242,
    SATURN_FRAMES = 0x1B5A4,         /* one after the other: how many parts, then flags, X, Y and picture of each */
    SATURN_SIZES = 0x1C2EC, SATURN_SPRITES_N = 191,  /* half the width, half the height, where it is once unpacked */
    SATURN_ACTS_LATER = 0x1894,      /* the acts are as far apart as in RIC.BIN, but so much later */
};
#define SATURN_KNOWN 0x2776e8fe96e82e02ull /* FNV-1a of RICHTER.PRG */
#define SATURN_KNOWN_PICTURES 0x8ee142c160c5d87full /* and of RICHTER.CHR */

/* ---- the disc ---- */

enum { SECTOR = 2048 };
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

typedef struct { uint32_t at, size; } Place;

/* A name in a directory. */
static bool find(const Disc *disc, Place in, const char *name, Place *r)
{
    uint8_t s[SECTOR];
    size_t n = strlen(name);
    for (uint32_t k = 0; k < (in.size + SECTOR - 1) / SECTOR && k < 64; k++) {
        if (!disc_read_data(disc, (int)(in.at + k), 1, s)) return false;
        for (int o = 0; o + 34 <= SECTOR && s[o] >= 34 && o + s[o] <= SECTOR; o += s[o]) {
            int len = s[o + 32];
            if (o + 33 + len > SECTOR || (size_t)len < n || memcmp(s + o + 33, name, n)) continue;
            if ((size_t)len > n && s[o + 33 + n] != ';') continue;
            *r = (Place){le32(s + o + 2), le32(s + o + 10)};
            return true;
        }
    }
    return false;
}

static uint8_t *read_file(const Disc *disc, Place file)
{
    if (file.size == 0 || file.size > 0x800000) return NULL;
    uint32_t sectors = (file.size + SECTOR - 1) / SECTOR;
    uint8_t *b = malloc((size_t)sectors * SECTOR);
    if (b && !disc_read_data(disc, (int)file.at, (int)sectors, b)) {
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

/* ---- the same in both ---- */

static bool take_acts(const uint8_t *b, uint32_t size, uint32_t later, uint16_t (*word)(const uint8_t *), SymphonyKept *k)
{
    for (int a = 0; a < SY_ACTS; a++)
        for (int i = 0;; i++) {
            uint32_t at = ACT_AT[a] + later + 4 * (uint32_t)i;
            if (i == SYMPHONY_STEPS || at + 4 > size) return false;
            uint16_t frames = word(b + at), what = word(b + at + 2);
            if (frames >= 0xFFFE) {                         /* (it stays so, or goes over to standing still) */
                k->act[a][i] = (SymphonyStep){SYMPHONY_STAYS, 0};
                break;
            }
            k->act[a][i] = (SymphonyStep){frames, what & 0x1FF};
            if (frames == 0) break;
            if ((what & 0x1FF) >= SYMPHONY_FRAMES) return false;
        }
    return true;
}

/* Both have five bits of each color, red lowest. The first stands for nothing there. */
static void take_colors(const uint8_t *b, uint16_t (*word)(const uint8_t *), SymphonyKept *k)
{
    k->colors[0] = 0xFF000000u;
    for (int i = 1; i < SYMPHONY_COLORS; i++) {
        uint16_t c = word(b + 2 * i);
        uint32_t rd = c & 31, g = c >> 5 & 31, bl = c >> 10 & 31;
        k->colors[i] = 0xFF000000u | rd * 255 / 31 << 16 | g * 255 / 31 << 8 | bl * 255 / 31;
    }
}

/* ---- the PlayStation's ---- */

/* a pointer in the program, as a place in its file; 0: none */
static uint32_t pointer(const uint8_t *b, uint32_t size, uint32_t at)
{
    uint32_t to = le32(b + at) - (uint32_t)LOADED_AT;
    return to < size - 4 ? to : 0;
}

static bool take_frames(const uint8_t *b, uint32_t size, SymphonyKept *k, uint8_t *px)
{
    for (int n = 0; n < SYMPHONY_FRAMES; n++) {
        uint32_t f = pointer(b, size, FRAMES + 4 * (uint32_t)n);
        if (f == 0) continue;
        uint16_t which = le16(b + f);
        if (!(which & 0x8000)) continue;                    /* (made of several: none of his moves here) */
        if ((which &= 0x7FFF) >= SPRITES_N) return false;
        uint32_t s = pointer(b, size, SPRITES + 4 * (uint32_t)which);
        if (s == 0) continue;
        int w = b[s], h = b[s + 1];
        if (w == 0 || h == 0 || w > SYMPHONY_LONGEST || h > SYMPHONY_LONGEST) return false;
        if (s + 4 + (uint32_t)(w * h + 1) / 2 > size || k->pixels + (uint32_t)(w * h) > SYMPHONY_ROOM) return false;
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

/* Each of these reads one version: NULL, or why it couldn't. */
static const char DAMAGED[] = "The disc image could not be read: it may be damaged.";
static const char NOT_THE_GAME[] = "This is not a disc image of Symphony of the Night.";

static const char *read_playstation(const Disc *disc, Place bin, SymphonyKept *k, uint8_t *px)
{
    Place at, pal_at;
    if (!find(disc, bin, "RIC.BIN", &at) || !find(disc, bin, "F_GAME2.BIN", &pal_at)) return NOT_THE_GAME;
    uint8_t *ric = read_file(disc, at), *pal = read_file(disc, pal_at);
    const char *why = NULL;
    if (!ric || !pal || pal_at.size < PALETTE + 2 * SYMPHONY_COLORS) why = DAMAGED;
    else if (hash(ric, at.size) != KNOWN)
        why = "This is another version of Symphony of the Night. For the PlayStation it has to be the American one (SLUS-00067).";
    else if (!take_frames(ric, at.size, k, px) || !take_acts(ric, at.size, 0, le16, k)) why = DAMAGED;
    else take_colors(pal + PALETTE, le16, k);
    free(ric);
    free(pal);
    return why;
}

/* ---- the Saturn's ---- */

/* A packed picture: eight steps to a byte of flags, lowest first. Set: a byte as it is. Else two bytes: 3 to 34 bytes
 * again out of the last 1024, from a place in a ring that is filled from 0x3DE on. False: not as long as it should be. */
static bool unpack(const uint8_t *b, uint32_t size, uint8_t *to, uint32_t room)
{
    uint8_t ring[1024] = {0};
    uint32_t at = 0, n = 0, in = 0x3DE;
    while (at < size) {
        int flags = b[at++];
        for (int i = 0; i < 8 && at < size; i++, flags >>= 1) {
            uint32_t from = in, times = 1;
            if (flags & 1) ring[in] = b[at++];
            else {
                if (at + 2 > size) return false;
                from = b[at] | (uint32_t)(b[at + 1] & 0xE0) << 3;
                times = (b[at + 1] & 31) + 3u;
                at += 2;
            }
            while (times--) {
                if (n == room) return false;
                to[n++] = ring[in] = ring[from++ & 1023];
                in = (in + 1) & 1023;
            }
        }
    }
    return n == room;
}

/* Which column of five is there twice: the one most like the column before it. */
static int doubled(const uint8_t *px, int w, int h)
{
    int best = 0, fewest = w * h + 1;
    for (int c = 0; c < 5; c++) {
        int differ = 0;
        for (int x = c; x < w; x += 5)
            for (int y = 0; y < h; y++) differ += px[y * w + x] != (x ? px[y * w + x - 1] : 0);
        if (differ < fewest) {
            fewest = differ;
            best = c;
        }
    }
    return best;
}

static int four_fifths(int x) { return x >= 0 ? x * 4 / 5 : -((-x * 4 + 4) / 5); }

static bool take_saturn_frames(const uint8_t *b, uint32_t size, const uint8_t *chr, uint32_t chr_size, SymphonyKept *k, uint8_t *px)
{
    enum { WIDEST = 160, HIGHEST = 64, BYTES = WIDEST * HIGHEST / 2 };
    static uint8_t packed[BYTES + 32], wide[WIDEST * HIGHEST];
    uint32_t f = SATURN_FRAMES, first = be32(b + SATURN_PACKED);
    for (int n = 0; n < SYMPHONY_FRAMES; n++) {
        if (f + 4 > size) return false;
        int parts = b[f];
        f += 4 + 8 * (uint32_t)parts;
        if (parts != 1) continue;                           /* (the first has none) */
        if (f > size) return false;
        const uint8_t *part = b + f - 8;
        int which = be16(part + 6);
        if (which >= SATURN_SPRITES_N) return false;
        const uint8_t *s = b + SATURN_SIZES + 4 * which, *where = b + SATURN_PACKED + 8 * which;
        int w = 2 * s[0], h = 2 * s[1];
        uint32_t bytes = 8u * (uint32_t)(be16(s + 6) - be16(s + 2)), at = be32(where) - first, long_ = be32(where + 4);
        if (w == 0 || h == 0 || w > WIDEST || h > HIGHEST || bytes > sizeof packed || (uint32_t)(w * h / 2) > bytes) return false;
        if (at > chr_size || long_ > chr_size - at || !unpack(chr + at, long_, packed, bytes)) return false;
        for (int i = 0; i < w * h; i++) wide[i] = i & 1 ? packed[i / 2] & 15 : packed[i / 2] >> 4;
        int twice = doubled(wide, w, h), narrow = 0;
        for (int x = 0; x < w; x++) narrow += x % 5 != twice;
        if (narrow > SYMPHONY_LONGEST || k->pixels + (uint32_t)(narrow * h) > SYMPHONY_ROOM) return false;
        k->frame[n].x = (int16_t)four_fifths((int16_t)be16(part + 2) - w / 2);
        k->frame[n].y = (int16_t)((int16_t)be16(part + 4) - h / 2 - 1);   /* (this version stands a line lower) */
        k->frame[n].w = (uint8_t)narrow;
        k->frame[n].h = (uint8_t)h;
        k->frame[n].at = k->pixels;
        for (int i = 0; i < w * h; i++)
            if (i % w % 5 != twice) px[k->pixels++] = wide[i];
    }
    return true;
}

static const char *read_saturn(const Disc *disc, Place at, Place chr_at, SymphonyKept *k, uint8_t *px)
{
    uint8_t *prg = read_file(disc, at), *chr = read_file(disc, chr_at);
    const char *why = NULL;
    if (!prg || !chr) why = DAMAGED;
    else if (hash(prg, at.size) != SATURN_KNOWN || hash(chr, chr_at.size) != SATURN_KNOWN_PICTURES)
        why = "This is another version of Symphony of the Night for the Saturn than the one that is known (T-9527G).";
    else if (!take_saturn_frames(prg, at.size, chr, chr_at.size, k, px) || !take_acts(prg, at.size, SATURN_ACTS_LATER, be16, k)) why = DAMAGED;
    else take_colors(prg + SATURN_PALETTE, be16, k);
    free(prg);
    free(chr);
    return why;
}

/* ---- */

bool symphony_read_disc(const char *path, const char *file, char *err, int err_len)
{
    static Disc disc;
    uint8_t s[SECTOR];
    if (!disc_open(&disc, path, err, err_len)) return false;
    SymphonyKept *k = calloc(1, sizeof *k);
    uint8_t *px = malloc(SYMPHONY_ROOM);
    const DiscTrack *t = disc_track(&disc, 1);
    const char *why = NOT_THE_GAME;
    if (k && px && t && t->data && disc_read_data(&disc, t->lba + 16, 1, s) && !memcmp(s + 1, "CD001", 5)) {
        Place root = {le32(s + 156 + 2), le32(s + 156 + 10)}, bin, prg, chr;
        if (find(&disc, root, "RICHTER.PRG", &prg) && find(&disc, root, "RICHTER.CHR", &chr)) why = read_saturn(&disc, prg, chr, k, px);
        else if (find(&disc, root, "BIN", &bin)) why = read_playstation(&disc, bin, k, px);
    }
    if (!why) {
        why = "His pictures could not be written to the profile folder.";
        memcpy(k->magic, SYMPHONY_MAGIC, sizeof k->magic);
        FILE *f = disc_fopen(file, "wb");
        if (f) {
            bool ok = fwrite(k, sizeof *k, 1, f) == 1 && fwrite(px, 1, k->pixels, f) == k->pixels;
            if (fclose(f) == 0 && ok) why = NULL;
        }
    }
    disc_close(&disc);
    if (why) snprintf(err, (size_t)err_len, "%s", why);
    free(px);
    free(k);
    return !why;
}
