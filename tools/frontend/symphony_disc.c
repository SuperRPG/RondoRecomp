/* Symphony's heroes, taken from the player's own disc of Symphony of the Night: their pictures, their colors, the acts
 * they are shown in and their voices. See symphony.h, and symphony_kept.h for what is written.
 *
 * Two versions of the game are known, both with their files on an ordinary ISO 9660 disc:
 *
 * PlayStation, the American one: BIN/RIC.BIN is the program of Richter's part, with everything he is drawn from; his
 * palette is with the common pictures in BIN/F_GAME2.BIN. (Alucard: see read_alucard.)
 *
 * Saturn: each hero has a program (RICHTER.PRG and so on) with the palette and the lists, and the pictures in a file
 * beside it, each packed on its own. They are the PlayStation's, but as this version shows 320 pixels a line instead of
 * 256, each was made 5/4 as wide by having every fifth column twice. Rondo shows 256 as well: those columns are left out
 * again. The acts are the same ones, step by step.
 *
 * What the heroes say is in the sound files of each version (see "what they say", below).
 *
 * The files are asked for by name, and the program has to be the one these places are known for. */
#include "symphony_kept.h"
#include "symphony_acts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/disc.h"

/* the number a picture of the game's is kept with (symphony_acts.h) */
typedef uint8_t (*Numbers)(int n);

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

enum { PICTURES_OF_GAME = 512 };     /* numbers a picture can have there */

/* the kept number of each; 0: it isn't */
static void number_pictures(Numbers as, uint8_t to[PICTURES_OF_GAME])
{
    for (int n = 0; n < PICTURES_OF_GAME; n++) to[n] = n ? as(n) : 0;
}

static bool take_act(const uint8_t *b, uint32_t size, uint32_t at, uint16_t (*word)(const uint8_t *), const uint8_t *numbers, SymphonyStep *to)
{
    for (int i = 0;; i++, at += 4) {
        if (i == SYMPHONY_STEPS || at + 4 > size) return false;
        uint16_t frames = word(b + at), what = word(b + at + 2) & 0x1FF;
        if (frames >= 0xFFFE) {                             /* (it stays so, or goes over to standing still) */
            to[i] = (SymphonyStep){SYMPHONY_STAYS, 0};
            return true;
        }
        to[i] = (SymphonyStep){frames, frames == 0 ? what : numbers[what]};
        if (frames == 0) return true;
        if (numbers[what] == 0) return false;
    }
}

/* Both have five bits of each color, red lowest. The first stands for nothing there. */
static void take_colors(const uint8_t *b, uint16_t (*word)(const uint8_t *), uint32_t to[SYMPHONY_COLORS])
{
    to[0] = 0xFF000000u;
    for (int i = 1; i < SYMPHONY_COLORS; i++) {
        uint16_t c = word(b + 2 * i);
        uint32_t rd = c & 31, g = c >> 5 & 31, bl = c >> 10 & 31;
        to[i] = 0xFF000000u | rd * 255 / 31 << 16 | g * 255 / 31 << 8 | bl * 255 / 31;
    }
}

/* Room for one more picture; false: there is none, or it is too large. */
static bool new_picture(SymphonyKept *k, int n, int x, int y, int w, int h, int set)
{
    if (n <= 0 || n >= SYMPHONY_PICTURES || w <= 0 || h <= 0 || w > SYMPHONY_LONGEST || h > SYMPHONY_LONGEST) return false;
    if (k->pixels + (uint32_t)(w * h) > SYMPHONY_ROOM) return false;
    k->frame[n].x = (int16_t)x;
    k->frame[n].y = (int16_t)y;
    k->frame[n].w = (uint8_t)w;
    k->frame[n].h = (uint8_t)h;
    k->frame[n].set = (uint8_t)set;
    k->frame[n].at = k->pixels;
    return true;
}

static const char DAMAGED[] = "The disc image could not be read: it may be damaged.";
static const char ANOTHER_PLAYSTATION[] = "This is another version of Symphony of the Night. For the PlayStation it has to be the American one (SLUS-00067).";
static const char ANOTHER_SATURN[] = "This is another version of Symphony of the Night for the Saturn than the one that is known (T-9527G).";
static const char NOT_THE_GAME[] = "This is not a disc image of Symphony of the Night.";

/* ---- the PlayStation's Richter ---- */

enum {
    RIC_LOADED_AT = 0x8013C000,      /* where the console has RIC.BIN: its pointers count from there */
    RIC_SPRITES = 0x20, RIC_SPRITES_N = 197,                 /* pointers to pictures: width, height, X, Y, then two pixels a byte */
    RIC_FRAMES = 0x170AC, RIC_FRAMES_N = 213,                /* pointers to: which picture, X, Y */
    RIC_PALETTE = 0x40400,           /* in F_GAME2.BIN */
};
#define RIC_KNOWN 0xb3348209853ae73bull                       /* FNV-1a of RIC.BIN */

/* the acts, in the order of enum RichterAct */
static const uint32_t RICHTER_ACTS_AT[SY_RICHTER_ACTS] = {
    0x19394, 0x1939C, 0x193BC, 0x19488, 0x194B0, 0x194C0, 0x194C8, 0x194D0, 0x194E0,
    0x194F0, 0x1950C, 0x19528, 0x19534, 0x1955C, 0x19670, 0x19750, 0x1977C, 0x19788, 0x1979C,
    0x197D8,
};
enum { SATURN_LATER = 0x1894 };                              /* RICHTER.PRG has them as far apart, but so much later */

/* a pointer in the program, as a place in its file; 0: none */
static uint32_t pointer(const uint8_t *b, uint32_t size, uint32_t at)
{
    uint32_t to = le32(b + at) - (uint32_t)RIC_LOADED_AT;
    return to < size - 4 ? to : 0;
}

static bool take_richter(const uint8_t *b, uint32_t size, SymphonyKept *k, uint8_t *px)
{
    uint8_t numbers[PICTURES_OF_GAME];
    number_pictures(richters_picture, numbers);
    for (int n = 1; n < (int)RIC_FRAMES_N; n++) {
        uint32_t f = pointer(b, size, RIC_FRAMES + 4 * (uint32_t)n);
        if (f == 0) continue;
        uint16_t which = le16(b + f);
        if (!(which & 0x8000)) continue;                    /* (made of several: none of his moves here) */
        if ((which &= 0x7FFF) >= RIC_SPRITES_N) return false;
        uint32_t s = pointer(b, size, RIC_SPRITES + 4 * (uint32_t)which);
        if (s == 0) continue;
        int w = b[s], h = b[s + 1];
        if (s + 4 + (uint32_t)(w * h + 1) / 2 > size) return false;
        if (!new_picture(k, numbers[n], (int16_t)le16(b + f + 2) + (int8_t)b[s + 2], (int16_t)le16(b + f + 4) + (int8_t)b[s + 3], w, h, 0)) return false;
        for (int i = 0; i < w * h; i++) {
            uint8_t two = b[s + 4 + (uint32_t)i / 2];
            px[k->pixels++] = i & 1 ? two >> 4 : two & 15;
        }
    }
    for (int a = 0; a < SY_RICHTER_ACTS; a++)
        if (!take_act(b, size, RICHTER_ACTS_AT[a], le16, numbers, k->act[a])) return false;
    return true;
}

/* Each of these reads one hero from one version: NULL, or why it couldn't. */
static const char *read_playstation_richter(const Disc *disc, Place root, Place bin, SymphonyKept *k, uint8_t *px)
{
    Place at, pal_at;
    if (!find(disc, bin, "RIC.BIN", &at) || !find(disc, bin, "F_GAME2.BIN", &pal_at)) return NOT_THE_GAME;
    uint8_t *ric = read_file(disc, at), *pal = read_file(disc, pal_at);
    const char *why = NULL;
    if (!ric || !pal || pal_at.size < RIC_PALETTE + 2 * SYMPHONY_COLORS) why = DAMAGED;
    else if (hash(ric, at.size) != RIC_KNOWN) why = ANOTHER_PLAYSTATION;
    else if (!take_richter(ric, at.size, k, px)) why = DAMAGED;
    else take_colors(pal + RIC_PALETTE, le16, k->colors[0]);
    free(ric);
    free(pal);
    return why;
}

/* ---- the PlayStation's Alucard ----
 *
 * His pictures are in BIN/ARC_F.BIN, as Richter's are; which picture is where, and his acts, in DRA.BIN, the program of
 * the game itself. His sword is one of the weapons in BIN/WEAPON0.BIN, each with a sheet of pictures and a program. */

enum {
    ARC_LOADED_AT = 0x8013C000, ARC_SPRITES = 0x20, ARC_SPRITES_N = 218,
    DRA_LOADED_AT = 0x800A0000, DRA_FRAMES = 0x2F324, DRA_FRAMES_N = 225,
    DRA_LISTS = 0x10594, DRA_LISTS_N = 29,                   /* ends that several acts share */
    ALUCARD_PALETTE = 0x40000,                               /* in F_GAME.BIN */
    ALUCARD_OUTLINE = 10,            /* this of his colors is a line around him that isn't seen */
};
#define ARC_KNOWN 0xd76d8c76047ee90full
#define DRA_KNOWN 0x9adb207dfabad1aeull
#define WEAPONS_KNOWN 0xcfd47d489e659f4dull

/* the acts, in the order of enum AlucardAct: in DRA.BIN, and in the Saturn's ALUCARD.PRG */
static const struct { uint32_t playstation, saturn; } ALUCARD_ACTS_AT[SY_ALUCARD_ACTS] = {
    {0xE2A8, 0xBA63}, {0xE2E4, 0xB769}, {0xE2C8, 0xB754}, {0xE374, 0xB7CC}, {0xE2DC, 0xB763}, {0xE394, 0xB7E4}, {0xE3D8, 0xB817},
    {0xE488, 0xB8BC}, {0xE3F8, 0xB841}, {0xE480, 0xB862}, {0xE4CC, 0xB922}, {0xE554, 0xB982}, {0xE5A4, 0xB9C4}, {0xE5C0, 0xD179},
    {0xE5F8, 0xB9D3}, {0xE604, 0xB9DC}, {0xE61C, 0xB9EE}, {0xE634, 0xBA00}, {0xE628, 0xB9F7}, {0xE640, 0xBA09}, {0xE654, 0xD167},
    {0xE66C, 0xBA18}, {0xE6C8, 0xD116}, {0xE6D4, 0xBB14}, {0xE708, 0xD191}, {0xEA1C, 0xD197}, {0xE778, 0xBB32}, {0xE53C, 0xD0E0},
    {0xEAD0, 0xBDE7}, {0xEB64, 0xBE68}, {0xEBC0, 0xBEA4}, {0xEBE0, 0xBEE0}, {0xEC10, 0xBEFE}, {0xEC40, 0xBF1C},
};

/* One of his: what comes after it is up to symphony_alucard.c. */
static bool take_alucards_act(const uint8_t *b, uint32_t size, uint32_t at, const uint8_t *numbers, SymphonyStep *to)
{
    enum { GOES_ON_WITH = 0xFFFD };
    int lists = 0;
    for (int i = 0; i < SYMPHONY_STEPS;) {
        if (at + 4 > size) return false;
        uint16_t frames = le16(b + at), what = le16(b + at + 2);
        if (frames == GOES_ON_WITH) {
            if (what >= DRA_LISTS_N || ++lists > 4) return false;
            at = le32(b + DRA_LISTS + 4 * what) - DRA_LOADED_AT;
            continue;
        }
        if (frames == 0 || frames > GOES_ON_WITH) {
            to[i] = (SymphonyStep){SYMPHONY_STAYS, 0};
            return i > 0;
        }
        to[i] = (SymphonyStep){frames, numbers[what & 0x1FF]};
        if (to[i++].picture == 0) return false;
        at += 4;
    }
    return false;
}

static bool take_alucard(const uint8_t *arc, uint32_t arc_size, const uint8_t *dra, uint32_t dra_size, SymphonyKept *k, uint8_t *px)
{
    uint8_t numbers[PICTURES_OF_GAME];
    number_pictures(alucards_picture, numbers);
    for (int n = 1; n < (int)DRA_FRAMES_N; n++) {
        if (numbers[n] == 0) continue;
        uint32_t f = le32(dra + DRA_FRAMES + 4 * n) - DRA_LOADED_AT;
        if (f > dra_size - 8) return false;
        int which = le16(dra + f) & 0x7FFF;
        if (which >= (int)ARC_SPRITES_N) return false;
        uint32_t s = le32(arc + ARC_SPRITES + 4 * which) - ARC_LOADED_AT;
        if (s > arc_size - 4) return false;
        int w = arc[s], h = arc[s + 1];
        if (s + 4 + (uint32_t)(w * h + 1) / 2 > arc_size) return false;
        /* (his middle is a line higher over the ground than Richter's) */
        if (!new_picture(k, numbers[n], (int16_t)le16(dra + f + 2) + (int8_t)arc[s + 2], (int16_t)le16(dra + f + 4) + (int8_t)arc[s + 3] - 1, w, h, 0)) return false;
        for (int i = 0; i < w * h; i++) {
            int c = arc[s + 4 + (uint32_t)i / 2] >> (i & 1 ? 4 : 0) & 15;
            px[k->pixels++] = (uint8_t)(c == ALUCARD_OUTLINE ? 0 : c);
        }
    }
    for (int a = 0; a < SY_ALUCARD_ACTS; a++)
        if (!take_alucards_act(dra, dra_size, ALUCARD_ACTS_AT[a].playstation, numbers, k->act[a])) return false;
    return true;
}

/* His sword is light: it is added to what is behind it, so its black is nothing at all. Its pictures come in rows of
 * colors, a set each. */
enum { SWORD_ROWS = SYMPHONY_SETS - 1 };
static void drop_black(SymphonyKept *k, int n, uint8_t *px)
{
    const uint32_t *colors = k->colors[k->frame[n].set];
    k->frame[n].light = 1;
    for (uint32_t i = k->frame[n].at; i < k->pixels; i++)
        if (colors[px[i]] == 0xFF000000u) px[i] = 0;
}

static bool take_sword(const uint8_t *weapons, uint32_t size, SymphonyKept *k, uint8_t *px)
{
    enum { SWORD = 43, ONE = 0x7000, PROGRAM = 0x4000, PROGRAM_SIZE = 0x3000, PICTURES = 0x40, COLORS = 0xA44, SHEET_W = 256, SHEET_H = 128 };
    enum { CUT_RIGHT = 4, CUT_BELOW = 8, CUT_LEFT = 16, CUT_ABOVE = 32 };                    /* a line of it isn't shown */
    if (size < (SWORD + 1) * ONE) return false;
    const uint8_t *sheet = weapons + SWORD * ONE, *program = sheet + PROGRAM;
    for (int row = 0; row < SWORD_ROWS; row++) take_colors(program + COLORS + 32 * row, le16, k->colors[1 + row]);
    for (int n = 1; n <= AL_SWORDS; n++) {
        uint32_t at = le32(program + PICTURES + 4 * n) - 0x8017A000u;
        if (at > PROGRAM_SIZE - 20 || le16(program + at) != 1) return false;
        const uint8_t *p = program + at + 2;
        int flags = le16(p), x = (int16_t)le16(p + 2), y = (int16_t)le16(p + 4), w = le16(p + 6), h = le16(p + 8), row = le16(p + 10), part = le16(p + 12);
        int u = le16(p + 14) + (part & 1 ? 128 : 0), v = le16(p + 16) + (part & 2 ? 128 : 0);
        if (flags & CUT_LEFT) x++, u++, w--;
        if (flags & CUT_ABOVE) y++, v++, h--;
        w -= (flags & CUT_RIGHT) != 0;
        h -= (flags & CUT_BELOW) != 0;
        if (row >= SWORD_ROWS || u + w > SHEET_W || v + h > SHEET_H || !new_picture(k, AL_SWORD + n, x, y - 1, w, h, 1 + row)) return false;
        for (int i = 0; i < w * h; i++) {
            int across = u + i % w;
            px[k->pixels++] = sheet[(v + i / w) * SHEET_W / 2 + across / 2] >> (across & 1 ? 4 : 0) & 15;
        }
        drop_black(k, AL_SWORD + n, px);
    }
    return true;
}

static const char *read_playstation_alucard(const Disc *disc, Place root, Place bin, SymphonyKept *k, uint8_t *px)
{
    Place arc_at, dra_at, pal_at, weapons_at;
    if (!find(disc, bin, "ARC_F.BIN", &arc_at) || !find(disc, root, "DRA.BIN", &dra_at) || !find(disc, bin, "F_GAME.BIN", &pal_at) ||
        !find(disc, bin, "WEAPON0.BIN", &weapons_at)) return NOT_THE_GAME;
    uint8_t *arc = read_file(disc, arc_at), *dra = read_file(disc, dra_at), *pal = read_file(disc, pal_at), *weapons = read_file(disc, weapons_at);
    const char *why = NULL;
    if (!arc || !dra || !pal || !weapons || pal_at.size < ALUCARD_PALETTE + 2 * SYMPHONY_COLORS) why = DAMAGED;
    else if (hash(arc, arc_at.size) != ARC_KNOWN || hash(dra, dra_at.size) != DRA_KNOWN || hash(weapons, weapons_at.size) != WEAPONS_KNOWN) why = ANOTHER_PLAYSTATION;
    else if (!take_alucard(arc, arc_at.size, dra, dra_at.size, k, px)) why = DAMAGED;
    else {
        take_colors(pal + ALUCARD_PALETTE, le16, k->colors[0]);
        if (!take_sword(weapons, weapons_at.size, k, px)) why = DAMAGED;
    }
    free(arc);
    free(dra);
    free(pal);
    free(weapons);
    return why;
}

static const char NOT_THERE[] = "On the PlayStation Maria could not be played, so that disc doesn't have her.\nShe needs the Saturn version (T-9527G).";
static const char *playstation_has_no_maria(const Disc *disc, Place root, Place bin, SymphonyKept *k, uint8_t *px) { return NOT_THERE; }

typedef const char *(*ReadPlayStation)(const Disc *disc, Place root, Place bin, SymphonyKept *k, uint8_t *px);
static const ReadPlayStation PLAYSTATION[SY_HEROES] = {
    [SY_RICHTER] = read_playstation_richter, [SY_MARIA] = playstation_has_no_maria, [SY_ALUCARD] = read_playstation_alucard,
};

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

/* One hero's part of that game */
enum { SATURN_FIRST = 0x232000 };    /* where the first picture of each is, as the lists have it */
typedef struct {
    const char *prg, *chr;
    uint64_t prg_known, chr_known;   /* FNV-1a of the files */
    uint32_t palette;
    uint32_t frames;                 /* one after the other: how many parts, then flags, X, Y and picture of each */
    uint32_t frames_n;
    uint32_t sizes, sizes_n;         /* half the width, half the height, where it is once unpacked */
    uint32_t packed;                 /* for each picture: where it is (counted from the first of the file), how long */
    Numbers number;
    bool (*act)(const uint8_t *b, uint32_t size, int act, const uint8_t *numbers, SymphonyStep *to);
    int acts_n;
    const char *(*more)(const Disc *disc, Place root, SymphonyKept *k, uint8_t *px);     /* what is in other files */
} SaturnHero;

/* A picture with its columns doubled, around a place from the hero's middle: as the PlayStation has it. */
static bool take_wide(SymphonyKept *k, uint8_t *px, const uint8_t *wide, int w, int h, int number, int mid_x, int mid_y, int set)
{
    int twice = doubled(wide, w, h), narrow = 0;
    for (int x = 0; x < w; x++) narrow += x % 5 != twice;
    /* (this version stands a line lower) */
    if (!new_picture(k, number, four_fifths(mid_x - w / 2), mid_y - h / 2 - 1, narrow, h, set)) return false;
    for (int i = 0; i < w * h; i++)
        if (i % w % 5 != twice) px[k->pixels++] = wide[i];
    return true;
}

static bool take_packed(const uint8_t *b, const SaturnHero *s, const uint8_t *chr, uint32_t chr_size, uint32_t which, SymphonyKept *k, uint8_t *px,
                        int number, int mid_x, int mid_y, int set)
{
    enum { WIDEST = 160, HIGHEST = 128, BYTES = WIDEST * HIGHEST / 2 };
    static uint8_t packed[BYTES + 32], wide[WIDEST * HIGHEST];
    if (which >= s->sizes_n) return false;
    const uint8_t *size = b + s->sizes + 4 * which, *where = b + s->packed + 8 * which;
    int w = 2 * size[0], h = 2 * size[1];
    uint32_t bytes = 8u * (uint32_t)(be16(size + 6) - be16(size + 2)), at = be32(where) - SATURN_FIRST, long_ = be32(where + 4);
    if (w == 0 || h == 0 || w > WIDEST || h > HIGHEST || bytes > sizeof packed || (uint32_t)(w * h / 2) > bytes) return false;
    if (at > chr_size || long_ > chr_size - at || !unpack(chr + at, long_, packed, bytes)) return false;
    for (int i = 0; i < w * h; i++) wide[i] = i & 1 ? packed[i / 2] & 15 : packed[i / 2] >> 4;
    return take_wide(k, px, wide, w, h, number, mid_x, mid_y, set);
}

static bool take_saturn_hero(const uint8_t *b, uint32_t size, const SaturnHero *s, const uint8_t *chr, uint32_t chr_size, SymphonyKept *k, uint8_t *px)
{
    uint8_t numbers[PICTURES_OF_GAME];
    number_pictures(s->number, numbers);
    uint32_t f = s->frames;
    for (uint32_t n = 0; n < s->frames_n; n++) {
        if (f + 4 > size) return false;
        int parts = b[f];
        f += 4 + 8 * (uint32_t)parts;
        if (f > size) return false;
        if (parts != 1 || numbers[n] == 0) continue;        /* (the first has none) */
        const uint8_t *part = b + f - 8;
        if (!take_packed(b, s, chr, chr_size, be16(part + 6), k, px, numbers[n], (int16_t)be16(part + 2), (int16_t)be16(part + 4), 0)) return false;
    }
    for (int a = 0; a < s->acts_n; a++)
        if (!s->act(b, size, a, numbers, k->act[a])) return false;
    return true;
}

/* Richter's are kept as on the PlayStation, the others' are shorter: frames, picture, box, a byte each. */
static bool take_richters_saturn_act(const uint8_t *b, uint32_t size, int act, const uint8_t *numbers, SymphonyStep *to)
{
    return take_act(b, size, RICHTER_ACTS_AT[act] + SATURN_LATER, be16, numbers, to);
}

static bool take_short_act(const uint8_t *b, uint32_t size, uint32_t at, const uint8_t *numbers, SymphonyStep *to)
{
    enum { ENDS = 0xFF };
    for (int i = 0; i < SYMPHONY_STEPS; i++, at += 3) {
        if (at + 3 > size) return false;
        if (b[at] == ENDS) {
            to[i] = (SymphonyStep){SYMPHONY_STAYS, 0};
            return i > 0;
        }
        to[i] = (SymphonyStep){b[at], numbers[b[at + 1]]};
        if (to[i].frames == 0 || to[i].picture == 0) return false;
    }
    return false;
}

static bool take_alucards_saturn_act(const uint8_t *b, uint32_t size, int act, const uint8_t *numbers, SymphonyStep *to)
{
    return take_short_act(b, size, ALUCARD_ACTS_AT[act].saturn, numbers, to);
}

/* The sword: the same pictures under the same numbers, with the columns doubled, but not packed. */
static const char *read_saturn_sword(const Disc *disc, Place root, SymphonyKept *k, uint8_t *px)
{
    enum { PROGRAM = 0x81000, SIZES = 0xC44, PICTURES = 0x1024, COLORS = 0x116A, SHEET = 0xAC000, WIDEST = 160, HIGHEST = 128, OUTLINE = ALUCARD_OUTLINE };
    static uint8_t wide[WIDEST * HIGHEST];
    Place prg_at, chr_at;
    for (uint32_t i = 0; i < k->pixels; i++)                 /* (first the line around him) */
        if (px[i] == OUTLINE) px[i] = 0;
    if (!find(disc, root, "WEAPON0.PRG", &prg_at) || !find(disc, root, "WEAPON0.CHR", &chr_at)) return NOT_THE_GAME;
    uint8_t *prg = read_file(disc, prg_at), *chr = read_file(disc, chr_at);
    const char *why = !prg || !chr ? DAMAGED : hash(prg, prg_at.size) != 0x63435b925b2c717cull || hash(chr, chr_at.size) != 0x1175b9633879aa25ull ? ANOTHER_SATURN : NULL;
    for (int row = 0; !why && row < SWORD_ROWS; row++) take_colors(prg + PROGRAM + COLORS + 32 * row, be16, k->colors[1 + row]);
    for (int n = 1; !why && n <= AL_SWORDS; n++) {
        why = DAMAGED;
        uint32_t at = be32(prg + PROGRAM + PICTURES + 4 * n) - 0x060D6000u;
        if (at > 0x3000 - 12) break;
        const uint8_t *p = prg + PROGRAM + at, *size = prg + PROGRAM + SIZES + 4 * be16(p + 10);
        int row = p[4], w = 2 * size[0], h = 2 * size[1];
        uint32_t from = SHEET + 8u * be16(size + 2);
        if (row >= SWORD_ROWS || w > WIDEST || h > HIGHEST || from + (uint32_t)(w * h / 2) > chr_at.size) break;
        for (int i = 0; i < w * h; i++) wide[i] = chr[from + (uint32_t)i / 2] >> (i & 1 ? 0 : 4) & 15;
        if (!take_wide(k, px, wide, w, h, AL_SWORD + n, (int16_t)be16(p + 6), (int16_t)be16(p + 8), 1 + row)) break;
        drop_black(k, AL_SWORD + n, px);
        why = NULL;
    }
    free(prg);
    free(chr);
    return why;
}

/* Maria's acts, in the order of enum MariaAct; when she shoots, without the first three steps, which that game leaves out
 * too. */
static const uint32_t MARIA_ACTS_AT[MA_BALL] = {
    0x1D8E8, 0x1D9B0, 0x1DA18, 0x1DA40, 0x1DAB0, 0x1DAA8, 0x1DBEC, 0x1DB18, 0x1DADC, 0x1DB38,
    0x1DBB8, 0x1DB04, 0x1DE4C, 0x1DE64, 0x1DF8C, 0x1E720, 0x1E704, 0x1DE04, 0x1DE20,
    0x1DE34, 0x1DFA4, 0x1DFC8, 0x1E080, 0x1E09C, 0x1E734, 0x1DF18, 0x1DF48, 0x1DF54,
    0x1E760 + 12, 0x1E164, 0x1E0B0 + 12, 0x1E0EC + 12, 0x1E114 + 12,
};
static bool take_marias_act(const uint8_t *b, uint32_t size, int act, const uint8_t *numbers, SymphonyStep *to)
{
    return take_act(b, size, MARIA_ACTS_AT[act], be16, numbers, to);
}

/* What she shoots: balls of light. The small ones are as wide here as there; the large ones have their columns doubled
 * and look to the left. */
static const char *read_marias_shots(const Disc *disc, Place root, SymphonyKept *k, uint8_t *px)
{
    enum { SMALL_N = MA_SHOT_BIG - 1, GREEN = 16, MIRRORED = 16, UPSIDE_DOWN = 32, WIDEST = 48, HIGHEST = 32, TWICE = 4, LOADED_AT = 0x060A5000 };
    static const struct { uint32_t pixels, sizes, frames, colors; } SMALL = {0xD360, 0x2156C, 0x21524, 0x2154A}, LARGE = {0, 0x20CF8, 0x20A18, 0x20AF6};
    static const uint8_t SETS[] = {2, 3, 0, 4};              /* of the large ones' colors these are used */
    Place prg_at, chr_at;
    if (!find(disc, root, "MARIA.PRG", &prg_at) || !find(disc, root, "MAR_W.CHR", &chr_at)) return NOT_THE_GAME;
    uint8_t *prg = read_file(disc, prg_at), *chr = read_file(disc, chr_at);
    const char *why = !prg || !chr ? DAMAGED : hash(chr, chr_at.size) != 0x76d5dfad9eaf4091ull ? ANOTHER_SATURN : NULL;
    if (!why) take_colors(prg + SMALL.colors, be16, k->colors[1]);
    for (int row = 0; !why && row < 4; row++)
        if (SETS[row]) take_colors(prg + LARGE.colors + 32 * row, be16, k->colors[SETS[row]]);
    for (int n = 1; !why && n <= MA_SHOTS; n++) {
        bool large = n > SMALL_N;
        int number = n == MA_SHOT_GREEN ? GREEN : large ? n - SMALL_N : n;
        uint32_t pixels = large ? LARGE.pixels : SMALL.pixels, sizes = large ? LARGE.sizes : SMALL.sizes;
        why = DAMAGED;
        uint32_t at = be32(prg + (large ? LARGE.frames : SMALL.frames) + 4 * number) - LOADED_AT;
        if (at > prg_at.size - 12 || prg[at] != 1) break;
        int flags = be16(prg + at + 4), mid_x = (int16_t)be16(prg + at + 6), mid_y = (int16_t)be16(prg + at + 8), set = large ? flags >> 8 : 0;
        const uint8_t *size = prg + sizes + 4 * be16(prg + at + 10);
        int w = 2 * size[0], h = 2 * size[1], narrow = 0;
        pixels += 8u * be16(size + 2);
        if (w > WIDEST || h > HIGHEST || set > 3 || pixels + (uint32_t)(w * h / 2) > chr_at.size) break;
        uint8_t column[WIDEST];                              /* where each of the picture's comes from */
        for (int x = 0; x < w; x++)
            if (!large || x % 5 != TWICE) column[narrow++] = x;
        /* (its place is its middle: how the heroes' pictures lie to theirs is taken back) */
        if (!new_picture(k, MA_SHOT + n, (large ? -four_fifths(mid_x) : mid_x) - narrow / 2 - 1, mid_y - h / 2 + 2, narrow, h, large ? SETS[set] : 1)) break;
        bool turned = large != ((flags & MIRRORED) != 0);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < narrow; x++) {
                int from = (flags & UPSIDE_DOWN ? h - 1 - y : y) * w + column[turned ? narrow - 1 - x : x];
                px[k->pixels++] = chr[pixels + (uint32_t)from / 2] >> (from & 1 ? 0 : 4) & 15;
            }
        drop_black(k, MA_SHOT + n, px);
        why = NULL;
    }
    for (int i = 0; i < 4; i++) {
        k->act[MA_BALL][i] = (SymphonyStep){4, MA_SHOT + MA_SHOT_BALL + i};
        k->act[MA_BALL_SLANTING][i] = (SymphonyStep){4, MA_SHOT + MA_SHOT_SLANTING + i};
        k->act[MA_DISC][2 * i] = (SymphonyStep){2, MA_SHOT + MA_SHOT_DISC + i};
        k->act[MA_DISC][2 * i + 1] = (SymphonyStep){1, MA_SHOT + MA_SHOT_GREEN};
    }
    for (int i = 0; i < 8; i++) k->act[MA_BIG_BALL][i] = (SymphonyStep){1, MA_SHOT + MA_SHOT_BIG + i};
    free(prg);                                               /* (the step after each is 0: all over again) */
    free(chr);
    return why;
}

static const SaturnHero SATURN[SY_HEROES] = {
    [SY_RICHTER] = {
        "RICHTER.PRG", "RICHTER.CHR", 0x2776e8fe96e82e02ull, 0x8ee142c160c5d87full, .palette = 0x1B242, .frames = 0x1B5A4, .frames_n = 213,
        .sizes = 0x1C2EC, .sizes_n = 191, .packed = 0x1DFE8, .number = richters_picture, .act = take_richters_saturn_act, .acts_n = SY_RICHTER_ACTS,
    },
    [SY_MARIA] = {
        "MARIA.PRG", "MARIA.CHR", 0x0b41b0138cb1dd44ull, 0x90ab30467e65c264ull, .palette = 0x1E98E, .frames = 0x1E9D0, .frames_n = 382,
        .sizes = 0x201A8, .sizes_n = 346, .packed = 0x21E4C, .number = marias_picture, .act = take_marias_act, .acts_n = MA_BALL,
        .more = read_marias_shots,
    },
    [SY_ALUCARD] = {
        "ALUCARD.PRG", "ALUCARD.CHR", 0xa05ec15e4e302923ull, 0x84af5e7fd121a36full, .palette = 0x2397E, .frames = 0x23B80, .frames_n = 225,
        .sizes = 0x24990, .sizes_n = 221, .packed = 0x26ED8 + 3 * 8, .number = alucards_picture, .act = take_alucards_saturn_act, .acts_n = SY_ALUCARD_ACTS,
        .more = read_saturn_sword,
    },
};


static const char *read_saturn(const Disc *disc, Place root, int hero, SymphonyKept *k, uint8_t *px)
{
    const SaturnHero *s = &SATURN[hero];
    Place prg_at, chr_at;
    if (!find(disc, root, s->prg, &prg_at) || !find(disc, root, s->chr, &chr_at)) return NOT_THE_GAME;
    uint8_t *prg = read_file(disc, prg_at), *chr = read_file(disc, chr_at);
    const char *why = NULL;
    if (!prg || !chr) why = DAMAGED;
    else if (hash(prg, prg_at.size) != s->prg_known || hash(chr, chr_at.size) != s->chr_known) why = ANOTHER_SATURN;
    else if (!take_saturn_hero(prg, prg_at.size, s, chr, chr_at.size, k, px)) why = DAMAGED;
    else take_colors(prg + s->palette, be16, k->colors[0]);
    free(prg);
    free(chr);
    if (!why && s->more) why = s->more(disc, root, k, px);
    return why;
}

/* ---- what they say ----
 *
 * A disc whose sound files are others than these (some players have put the voices of one version into another) is no
 * reason to refuse it: what can't be made sense of is left out, and without any of it the hero has no voice. */

/* Room for one more; NULL: there is none. */
static int16_t *new_voice(SymphonyKeptVoices *v, int16_t *samples, int what, uint32_t n, uint32_t rate)
{
    if (n == 0 || v->samples + n > SYMPHONY_VOICES_ROOM) return NULL;
    v->voice[what].at = v->samples;
    v->voice[what].n = n;
    v->voice[what].rate = rate;
    v->samples += n;
    return samples + v->voice[what].at;
}

/* The Saturn: a bank of samples for each hero (behind the notes that play them), signed bytes; the longer ones are one
 * after the other in a file of their own, bytes as well. */
typedef struct {
    uint8_t what;                    /* enum SymphonyVoice */
    uint8_t program, note;           /* in the bank */
    uint16_t rate;                   /* in the other file: not 0 */
    uint32_t at, n;
} SaturnVoice;
static const struct { const char *bank, *more; SaturnVoice voice[SV_VOICES]; } SATURN_VOICES[SY_HEROES] = {
    [SY_RICHTER] = {"SD_LIH.CRT", "SDD1.PCM", {
        {SV_ATTACK_A, 0, 59}, {SV_ATTACK_B, 1, 59}, {SV_ATTACK_C, 2, 59}, {SV_CRASH, 3, 59},
        {SV_CRASH_WATER, .rate = 7200, .at = 5012, .n = 11020}, {SV_CRASH_CROSS, .rate = 7200, .at = 16044, .n = 10244},
        {SV_HURT_A, 4, 59}, {SV_HURT_B, 5, 59}, {SV_THROWN, .rate = 7200, .at = 26276, .n = 4648}, {SV_DEATH, 6, 59},
    }},
    [SY_MARIA] = {"SD_MARI.CRT", "SDE7.PCM", {
        {SV_ATTACK_A, 0, 60}, {SV_ATTACK_B, 1, 60}, {SV_ATTACK_C, 2, 60}, {SV_ATTACK_D, 3, 60},
        {SV_CRASH, .rate = 11025, .at = 48552, .n = 6148}, {SV_HURT_A, .rate = 11025, .at = 79520, .n = 1992},
        {SV_HURT_B, .rate = 11025, .at = 89532, .n = 3808}, {SV_HURT_C, .rate = 11025, .at = 85068, .n = 4464},
        {SV_THROWN, .rate = 11025, .at = 93340, .n = 6148}, {SV_DEATH, 5, 60}, {SV_DIVE, .rate = 11025, .at = 0, .n = 4424},
    }},
    [SY_ALUCARD] = {"SD_ALK.CRT", "SDD0.PCM", {
        {SV_ATTACK_A, 8, 60}, {SV_ATTACK_B, 9, 59}, {SV_ATTACK_C, 10, 59}, {SV_ATTACK_D, 11, 59},
        {SV_HURT_A, 0, 59}, {SV_HURT_B, 1, 59}, {SV_HURT_C, 2, 59}, {SV_HURT_D, 3, 59}, {SV_HURT_E, 4, 59},
        {SV_THROWN, 6, 59}, {SV_DEATH, 7, 59}, {SV_CURSED, .rate = 6400, .at = 27044, .n = 4716},
    }},
};

/* A bank: after its first four words, where each program is; a program: a byte more than it has layers, at 2, and from
 * 4 on the first layer: its sample's place and how it is stored, its length, and the note at which it is 44100 Hz. */
static bool find_in_bank(const uint8_t *b, uint32_t size, int program, int note, uint32_t *at, uint32_t *n, uint32_t *rate)
{
    enum { BANK = 0x878, PROGRAMS = 8, LAYER = 4, IS_BYTES = 0x10, SAMPLE = 2, LENGTH = 8, BASE = 25 };
    /* 44100 Hz so many semitones lower */
    static const uint16_t LOWER[] = {44100, 41625, 39289, 37084, 35002, 33038, 31183, 29433, 27781, 26222, 24751, 23362};
    if (size < BANK + PROGRAMS + 2u * program + 2 || be16(b + BANK) < PROGRAMS + 2 * program + 2) return false;
    uint32_t layer = BANK + be16(b + BANK + PROGRAMS + 2 * program) + LAYER;
    if (layer + 32 > size || !(b[layer + 3] & IS_BYTES)) return false;
    int down = b[layer + BASE] - note;
    if (down < 0 || down >= 48) return false;
    *at = BANK + ((b[layer + 3] & 15u) << 16 | be16(b + layer + SAMPLE + 2));
    *n = be16(b + layer + LENGTH);
    *rate = LOWER[down % 12] >> down / 12;
    return true;
}

static void read_saturn_voices(const Disc *disc, Place root, int hero, SymphonyKeptVoices *v, int16_t *samples)
{
    Place dir, bank_at, more_at;
    if (!find(disc, root, "SD", &dir) || !find(disc, dir, SATURN_VOICES[hero].bank, &bank_at) || !find(disc, dir, SATURN_VOICES[hero].more, &more_at)) return;
    uint8_t *bank = read_file(disc, bank_at), *more = read_file(disc, more_at);
    for (int i = 0; bank && more && i < SV_VOICES; i++) {
        const SaturnVoice *s = &SATURN_VOICES[hero].voice[i];
        uint32_t at = s->at, n = s->n, rate = s->rate;
        if (rate == 0 && (s->note == 0 || !find_in_bank(bank, bank_at.size, s->program, s->note, &at, &n, &rate))) continue;
        if ((uint64_t)at + n > (s->rate ? more_at.size : bank_at.size)) continue;
        const uint8_t *from = (s->rate ? more : bank) + at;
        int16_t *to = new_voice(v, samples, s->what, n, rate);
        for (uint32_t k = 0; to && k < n; k++) to[k] = (int16_t)((int8_t)from[k] * 256);
    }
    free(bank);
    free(more);
}

/* The PlayStation: VAB/SD_ALK.VH and the like have what is in the .VB beside them, one sample after the other, in the
 * console's own ADPCM; all of them are played at the same speed. Which sample each voice is (0: there is none): */
static const uint8_t PLAYSTATION_VOICES[SY_HEROES][SV_VOICES] = {
    [SY_RICHTER] = {[SV_ATTACK_A] = 5, 6, 7, [SV_CRASH] = 8, [SV_CRASH_WATER] = 10, [SV_CRASH_CROSS] = 11, [SV_HURT_A] = 12, 13,
                    [SV_THROWN] = 14, [SV_DEATH] = 9},
    [SY_ALUCARD] = {[SV_ATTACK_A] = 8, 9, 10, 11, [SV_HURT_A] = 2, 3, 4, 5, 6, [SV_THROWN] = 7, [SV_DEATH] = 16, [SV_CURSED] = 14},
};

/* 28 samples from 16 bytes: how much each is shifted, and how it goes on from the two before */
static void take_adpcm(const uint8_t *b, int blocks, int16_t *to)
{
    static const int8_t BEFORE[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};     /* 64ths */
    int one = 0, two = 0;
    for (; blocks > 0; blocks--, b += 16) {
        int shift = b[0] & 15, way = b[0] >> 4 < 5 ? b[0] >> 4 : 0;
        for (int i = 0; i < 28; i++) {
            int four = b[2 + i / 2] >> (i & 1 ? 4 : 0) & 15;
            int s = ((four ^ 8) - 8) * 4096 / (1 << (shift > 12 ? 9 : shift)) + (one * BEFORE[way][0] + two * BEFORE[way][1]) / 64;
            s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
            two = one;
            one = s;
            *to++ = (int16_t)s;
        }
    }
}

static void read_playstation_voices(const Disc *disc, Place root, int hero, SymphonyKeptVoices *v, int16_t *samples)
{
    enum { PROGRAMS_N = 18, AFTER_PROGRAMS = 32 + 128 * 16, TONES = 512, SAMPLES = 256, RATE = 10406 };
    static const char *const FILES[SY_HEROES][2] = {[SY_RICHTER] = {"SD_RIH.VH", "SD_RIH.VB"}, [SY_ALUCARD] = {"SD_ALK.VH", "SD_ALK.VB"}};
    Place dir, what_at, all_at;
    if (!FILES[hero][0] || !find(disc, root, "VAB", &dir) || !find(disc, dir, FILES[hero][0], &what_at) || !find(disc, dir, FILES[hero][1], &all_at)) return;
    uint8_t *what = read_file(disc, what_at), *all = read_file(disc, all_at);
    uint32_t sizes = what && what_at.size > AFTER_PROGRAMS ? AFTER_PROGRAMS + (uint32_t)TONES * le16(what + PROGRAMS_N) : UINT32_MAX;
    if (all && sizes != UINT32_MAX && sizes + 2 * SAMPLES <= what_at.size && !memcmp(what, "pBAV", 4))
        for (int n = 0; n < SV_VOICES; n++) {
            uint32_t at = 0, size = 0;
            int which = PLAYSTATION_VOICES[hero][n];
            if (which == 0) continue;
            for (int i = 0; i <= which; i++) {
                at += size;
                size = 8u * le16(what + sizes + 2 * i);      /* (the first says 0: they are counted from 1) */
            }
            if (at + size > all_at.size) continue;
            int blocks = 0;
            enum { LAST = 1 };                               /* a flag in the second byte */
            while ((uint32_t)blocks < size / 16)
                if (all[at + 16u * blocks++ + 1] & LAST) break;
            int16_t *to = new_voice(v, samples, n, 28u * blocks, RATE);
            if (to) take_adpcm(all + at, blocks, to);
        }
    free(what);
    free(all);
}

/* ---- */

static bool write_voices(const SymphonyKeptVoices *v, const int16_t *samples, FILE *f)
{
    return v->samples == 0 || (fwrite(v, sizeof *v, 1, f) == 1 && fwrite(samples, sizeof *samples, v->samples, f) == v->samples);
}

static const char *write_kept(const SymphonyKept *k, const uint8_t *px, const SymphonyKeptVoices *v, const int16_t *samples, const char *dir, int hero)
{
    char file[1200];
    snprintf(file, sizeof file, "%s%s", dir, SYMPHONY[hero].file);
    FILE *f = disc_fopen(file, "wb");
    bool ok = f && fwrite(k, sizeof *k, 1, f) == 1 && fwrite(px, 1, k->pixels, f) == k->pixels && write_voices(v, samples, f);
    if (f && fclose(f) != 0) ok = false;
    return ok ? NULL : "The hero could not be written to the profile folder.";
}

unsigned symphony_read_disc(const char *path, const char *dir, int wanted, char *err, int err_len)
{
    static Disc disc;
    uint8_t s[SECTOR];
    unsigned got = 0;
    if (!disc_open(&disc, path, err, err_len)) return 0;
    SymphonyKept *k = malloc(sizeof *k);
    uint8_t *px = malloc(SYMPHONY_ROOM);
    static SymphonyKeptVoices voices;
    int16_t *samples = malloc(SYMPHONY_VOICES_ROOM * sizeof *samples);
    const DiscTrack *t = disc_track(&disc, 1);
    const char *why = NOT_THE_GAME;
    if (k && px && samples && t && t->data && disc_read_data(&disc, t->lba + 16, 1, s) && !memcmp(s + 1, "CD001", 5)) {
        Place root = {le32(s + 156 + 2), le32(s + 156 + 10)}, bin, prg;
        bool saturn = find(&disc, root, "RICHTER.PRG", &prg), playstation = !saturn && find(&disc, root, "BIN", &bin);
        for (int hero = 0; (saturn || playstation) && hero < SY_HEROES; hero++) {
            memset(k, 0, sizeof *k);
            memcpy(k->magic, SYMPHONY_MAGIC, sizeof k->magic);
            k->hero = (uint32_t)hero;
            const char *not = saturn ? read_saturn(&disc, root, hero, k, px) : PLAYSTATION[hero](&disc, root, bin, k, px);
            memset(&voices, 0, sizeof voices);
            memcpy(voices.magic, SYMPHONY_VOICES_MAGIC, sizeof voices.magic);
            if (!not) (saturn ? read_saturn_voices : read_playstation_voices)(&disc, root, hero, &voices, samples);
            if (!not) not = write_kept(k, px, &voices, samples, dir, hero);
            if (!not) got |= 1u << hero;
            if (hero == wanted) why = not;
        }
    }
    disc_close(&disc);
    snprintf(err, (size_t)err_len, "%s", why ? why : "");
    free(px);
    free(samples);
    free(k);
    return got;
}
