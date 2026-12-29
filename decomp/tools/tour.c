/* Plays a recorded part with the decompiled code and a widened picture, and takes pictures of it.
 *
 *   tour <game.cue> <key_NN.bin> <input> <pixels a side> <frames> <a picture every> <folder/name>
 *
 * Prints how many of the pictures' lines came from each scroll layer, and from the map in VRAM. With LISTS set
 * in the environment, also every room's list of what appears in it; with STATE, where things are every second;
 * with OBJECTS, what is in the room at each picture;
 * with WARP=part:room,entrance,l or r the area's room of that number (hex) in place of the recorded part;
 * with KEYS, writes a key_NN.bin at the start of each room and every 1,500 frames into that folder, and a
 * door_NN.bin when it is left; with ALL, pictures of what isn't play too; with POKE=frame:address=value (hex),
 * that written to work RAM then; with OPEN, open arenas; with CHANGED, the map's cells that aren't the level's;
 * with ROUTINES, which routine each kind of object has there;
 * with CROPS=folder, a picture of each kind of object there, by the area and the address of its routine;
 * with REDO=from:frames, that many played, then again from a save state of the first, and what isn't the same told. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "changes.h"
#include "level.h"
#include "pce/state.h"
#include "port.h"
#include "recomp/recomp.h"
#include "util/png.h"
#include "widescreen.h"

static Pce m;
static uint16_t *pads;
static uint32_t n_pads, logic;
static bool open_frame;

/* WARP=part:room,entrance[,l or r]: on into another room of the area, as that part of the stage has it, and
 * through it to the left or right; lb, rb: and after a while there and back */
static const char *warped;
static uint32_t warped_at;
static uint8_t walking(void)
{
    uint32_t t = logic - warped_at;
    const char *way = strrchr(warped, ',');
    if (t < 90 || !way) return 0;
    bool back = way[2] == 'b' && t >= 900 && (t - 900) / 200 % 2 == 0;
    uint8_t pad = way[1] == 'l' ? 0x80 : way[1] == 'r' ? 0x20 : 0;
    if (back) pad ^= 0xA0;
    return pad && t % 50 < 25 ? pad | 0x01 : pad;
}

/* pads by logic frame, and no damage where the recording has none (lockstep.c) */
static void frame_starts(Pce *p)
{
    open_frame = true;
    p->pad = (uint8_t)(warped ? walking() : logic < n_pads ? pads[logic] : 0);
    if (warped || (logic < n_pads && (pads[logic] & 0x8000))) p->wram[0x13B0] = 0;
}
static void on_frame(Pce *p, bool starts)
{
    if (starts) frame_starts(p);
    else if (open_frame) open_frame = false, logic++;
}
/* (the frame that the recorded state is from the middle of) */
static void on_step(Pce *p, void *ctx)
{
    uint16_t pc = p->cpu.pc;
    if (p->cpu.mpr[2] != 0x69) return;
    if (pc == 0x41A1) frame_starts(p);
}

/* the list the room's objects and events are made from: ten bytes each, FFFF at both ends */
static void print_list(Pce *p)
{
    static int last = -1;
    const uint8_t *w = p->wram;
    int room = w[0xA2] << 8 | w[0x83], at = w[0x06D0] | w[0x06D1] << 8, bank = w[0xDB] + 8, n = 0;
    /* (its bank: 6B:8A36 or a copy of it reads that from a table) */
    const uint8_t *code = p->page[0x6B];
    int k = 0xA36;
    while (code && k < 0xA50 && code[k] != 0xAD) k++;
    if (!code || k == 0xA50 || (code[k + 2] >> 5) != 5) return;
    bank = w[0xDB] + p->page[bank][(code[k + 1] | code[k + 2] << 8) & 0x1FFF];
    if (room == last || at < 0xA000 || at >= 0xE000) return;
    last = room;
#define AT(k) (p->page[bank + ((k) >= 0xC000)][(k) & 0x1FFF])
    while (at > 0xA000 + 10 && !(AT(at - 9) & 0x80) && n++ < 200) at -= 10;
    for (n = 0; n < 200 && !(AT(at + 1) & 0x80); n++, at += 10) {
        printf("LIST\t%02X_%02X\t%d\t%d", room >> 8, room & 255, w[0x06D2], AT(at) | AT(at + 1) << 8);
        for (int k = 2; k < 10; k++) printf("\t%02X", AT(at + k));
        printf("\n");
    }
}

static void write_key(void)
{
    static int last = -1, now;
    static uint32_t at;
    int room = m.wram[0xA2] << 8 | m.wram[0x83], was = now;
    now = m.wram[0x31];
    bool leaves = now == 3 && was == 1;
    if (m.wram[0x30] != 5 || (!leaves && (now != 1 || (room == last && logic < at + 1500)))) return;
    last = room;
    at = logic;
    char path[600];
    snprintf(path, sizeof path, "%s/%s_%06u_%02X_%02X.bin", getenv("KEYS"), leaves ? "door" : "key", logic, room >> 8, room & 255);
    FILE *f = fopen(path, "wb");
    uint8_t *state = calloc(1, pce_state_size());
    pce_state_capture(&m, state);
    pce_state_pack(state);
    fwrite((uint32_t[2]){logic, open_frame}, 4, 2, f);
    fwrite(state, 1, pce_state_packed_size(), f);
    fclose(f);
    free(state);
}

static void print_row(const uint8_t *g) { for (int k = 0; k < 16; k++) printf(" %02X", g[k]); printf("\n"); }

/* where in the level a row of the map comes from */
static void find_row(int scroll, int map_y)
{
    int best = 0, bx = 0, by = 0, first = 0;
    const uint16_t *row = &m.vdc.vram[(map_y >> 3) * 64];
    for (int cy = 0; cy < 512; cy++) for (int cx = 0; cx < 512; cx++) {
        int n = 0;
        for (int i = 0; i < 32; i++) n += row[((scroll >> 3) + i) & 63] == level_cell(&m, cx + i, cy);
        if (n > best) best = n, bx = cx, by = cy;
    }
    for (int i = 0; i < 32; i++) first += row[((scroll >> 3) + i) & 63] == row[(scroll >> 3) & 63];
    printf("    map y %03X: %d of 32 cells are the level's at %03X, %03X (%d the same)\n", map_y, best, bx * 8, by * 8, first);
}

/* the whole level as its data has it, 4,096 pixels wide, one page of screens high */
static void draw_level(const char *path, int page)
{
    static uint32_t px[256 * 4096];
    for (int y = 0; y < 256; y++) for (int x = 0; x < 4096; x++) {
        uint16_t c = level_cell(&m, x >> 3, page * 32 + (y >> 3));
        uint32_t v = 0xFFFF00FF;
        if (c != VDC_SIDE_NONE) {
            const uint16_t *t = &m.vdc.vram[(c & 0x7FF) * 16 + (y & 7)];
            int b = 7 - (x & 7), i = (t[0] >> b & 1) | (t[0] >> (b + 8) & 1) << 1 | (t[8] >> b & 1) << 2 | (t[8] >> (b + 8) & 1) << 3;
            v = m.vce.argb[i ? (c >> 12) * 16 + i : 0];
        }
        px[y * 4096 + x] = v;
    }
    png_write_argb(path, px, 4096, 256, 4096);
}

/* 6B:866A, on to the next part: INC part, LDA part, TAY, LDA rooms,Y */
static bool next_part_at(const uint8_t *b, int q)
{
    return b[q] == 0xE6 && b[q + 1] == 0x82 && b[q + 2] == 0xA5 && b[q + 3] == 0x82 && b[q + 4] == 0xA8 && b[q + 5] == 0xB9;
}

static uint32_t rd32(FILE *f)
{
    uint8_t b[4] = {0};
    return fread(b, 1, 4, f) == 4 ? (uint32_t)(b[0] | b[1] << 8 | b[2] << 16) | (uint32_t)b[3] << 24 : 0;
}

/* (REDO) after each frame */
static void redo(int i, const char *name)
{
    static struct { uint64_t picture; uint8_t ram[0x2000]; } *had;
    static int from = -1, frames, again, other_pictures, other_ram;
    static uint32_t logic_then;
    static bool open_then;
    char path[600], err[200];
    if (from < 0) {
        sscanf(getenv("REDO"), "%d:%d", &from, &frames);
        had = calloc((size_t)frames + 1, sizeof *had);
    }
    snprintf(path, sizeof path, "%s_redo.state", name);
    if (i == from) {
        if (!pce_state_save(&m, path, 1, err, sizeof err)) printf("%s\n", err);
        logic_then = logic;
        open_then = open_frame;
        return;
    }
    int n = i - from - again * frames;
    if (i < from || again > 1 || n < 1) return;
    uint64_t h = 14695981039346656037ull;
    for (int y = 0; y < m.vdc.fb_h; y++) for (int x = 0; x < m.vdc.fb_w; x++) h = (h ^ m.vdc.fb[y * PCE_FB_MAX_W + x]) * 1099511628211ull;
    if (!again) {
        had[n].picture = h;
        if (n < 4) {
            snprintf(path, sizeof path, "%s_first%d.png", name, n);
            png_write_argb(path, m.vdc.fb, m.vdc.fb_w, m.vdc.fb_h, PCE_FB_MAX_W);
        }
        memcpy(had[n].ram, m.wram, sizeof m.wram);
    } else {
        bool other = memcmp(had[n].ram, m.wram, sizeof m.wram);
        if (had[n].picture != h && ++other_pictures <= 6 && n < 4) {
            snprintf(path, sizeof path, "%s_again%d.png", name, n);
            png_write_argb(path, m.vdc.fb, m.vdc.fb_w, m.vdc.fb_h, PCE_FB_MAX_W);
        }
        if (had[n].picture != h && other_pictures <= 6) printf("REDO room %02X_%02X frame %d (%u): another picture\n", m.wram[0xA2], m.wram[0x83], n, logic);
        if (other && ++other_ram <= 2) {
            printf("REDO room %02X_%02X frame %d (%u): another RAM:", m.wram[0xA2], m.wram[0x83], n, logic);
            for (int k = 0, told = 0; k < 0x2000 && told < 12; k++)
                if (had[n].ram[k] != m.wram[k]) printf(" %04X %02X>%02X", 0x2000 + k, had[n].ram[k], m.wram[k]), told++;
            printf("\n");
        }
    }
    if (n < frames) return;
    if (again++) {
        printf("REDO %d frames again: %d other pictures, %d with other RAM\n", frames, other_pictures, other_ram);
        return;
    }
    if (!pce_state_load(&m, path, 1, err, sizeof err)) printf("%s\n", err);
    logic = logic_then;
    open_frame = open_then;
}

static void tell_change(int cx, int cy, uint16_t entry, int slot, int kind)
{
    printf(" %X,%X:%04X (%02X,%02X)%s", cx, cy, entry, slot, kind, entry == level_plain_cell(&m, cx, cy) ? "=" : "");
}

/* where the area's table of the objects' routines is (70:A313), and a kind's routine */
static int routines(void)
{
    const uint8_t *b = m.page[0x70];
    return b && b[0x31B] == 0xB9 ? b[0x31C] | b[0x31D] << 8 : 0;
}
static int routine_of(int kind)
{
    int at = routines() + (kind - 1) * 2;
    const uint8_t *b = m.page[0x70];
    return at < 0xA000 ? 0 : b[(at + 1) & 0x1FFF] << 8 | b[at & 0x1FFF];
}

/* (CROPS) up to four pictures of each: 96 pixels round its place, half a second apart at least */
static void crop_objects(const char *folder)
{
    enum { SIZE = 96, MOST = 4 };
    static struct { int area, kind, type, n; uint32_t at; } had[4096];
    static int n_had;
    static uint32_t px[SIZE * SIZE];
    const uint8_t *w = m.wram;
    for (int k = 0; k < 0x54; k++) {
        int kind = w[0x0750 + k], type = w[0x0A10 + k], x = (int16_t)(w[0x0B70 + k] << 8 | w[0x0BC8 + k]), y = (int16_t)(w[0x0C78 + k] << 8 | w[0x0CD0 + k]), i = 0;
        if (!kind || !w[0x0A68 + k] || x < 24 || x > 232 || y < 24 || y > 216 || w[0x0B18 + k] & 0x10) continue;
        while (i < n_had && (had[i].area != w[0xA2] || had[i].kind != kind || had[i].type != type)) i++;
        if (i == n_had) {
            if (n_had == 4096) return;
            had[n_had].area = w[0xA2], had[n_had].kind = kind, had[n_had].type = type, had[n_had].at = 0, had[n_had++].n = 0;
        }
        if (had[i].n >= MOST || (had[i].n && logic < had[i].at + 30)) continue;
        for (int v = 0; v < SIZE; v++) for (int u = 0; u < SIZE; u++) {
            int sx = x - SIZE / 2 + u + (m.vdc.fb_w - 256) / 2, sy = y - SIZE / 2 + v;
            bool mark = (u == SIZE / 2 || v == SIZE / 2) && abs(u - SIZE / 2) + abs(v - SIZE / 2) < 4;
            px[v * SIZE + u] = mark ? 0xFFFF00FF : sx < 0 || sx >= m.vdc.fb_w || sy < 0 || sy >= m.vdc.fb_h ? 0xFF202020 : m.vdc.fb[sy * PCE_FB_MAX_W + sx];
        }
        char path[600];
        snprintf(path, sizeof path, "%s/%02X_%02X_%02X_%04X_%04X_%02X_%u.png", folder, kind, w[0xA2], w[0x83], routines(), k < 16 ? 0 : routine_of(kind), type, logic);
        png_write_argb(path, px, SIZE, SIZE, SIZE);
        had[i].at = logic;
        had[i].n++;
    }
}

int main(int argc, char **argv)
{
    if (argc < 8) { fprintf(stderr, "usage: see the head of tour.c\n"); return 2; }
    char err[256];
    uint8_t *state = calloc(1, pce_state_size());
    uint32_t head[2];
    FILE *f = fopen(argv[2], "rb");
    if (!f || fread(head, 4, 2, f) != 2 || fread(state, 1, pce_state_packed_size(), f) != pce_state_packed_size()) { fprintf(stderr, "%s: can't read\n", argv[2]); return 1; }
    fclose(f);
    pce_state_unpack(state);
    recomp_set_enabled(false);
    f = fopen(argv[3], "rb");
    fseek(f, 12, SEEK_SET);
    fseek(f, (long)rd32(f), SEEK_CUR);
    n_pads = rd32(f);
    pads = malloc(n_pads * 2 + 2);
    for (uint32_t i = 0; i < n_pads; i++) { int lo = fgetc(f), hi = fgetc(f); pads[i] = (uint16_t)(lo | hi << 8); }
    fclose(f);
    int side = atoi(argv[4]), frames = atoi(argv[5]), every = atoi(argv[6]);
    view_start();
    if (!pce_init(&m, argv[1], err, sizeof err) || !pce_boot(&m, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }
    pce_state_restore(&m, state);
    m.mute_cdda = true;
    m.on_step = on_step;
    decomp_frame = on_frame;
    logic = head[0];
    open_frame = head[1];
    pce_set_program(&decomp_program);
    static long lines[9];
    static int16_t out[4096];
    if (getenv("PEEK")) {                            /* bank,address,bytes */
        int bank = 0, at = 0, n = 0;
        sscanf(getenv("PEEK"), "%x,%x,%d", (unsigned *)&bank, (unsigned *)&at, &n);
        for (int k = 0; m.page[bank] && k < n; k++) printf("%02X%c", m.page[bank][(at + k) & 0x1FFF], k % 32 == 31 || k == n - 1 ? '\n' : ' ');
    }
    const char *warp = getenv("WARP");
    int to_step = -1, to_room = 0, to_way = 0;
    if (warp) sscanf(warp, "%x:%x,%d", (unsigned *)&to_step, (unsigned *)&to_room, &to_way);
    for (int i = 0; i < frames && (warped || logic < n_pads); i++) {
        static bool on_the_way;
        if (on_the_way && m.wram[0x31] == 1) on_the_way = false;
        if (warp && !warped && !on_the_way && m.wram[0x30] == 5 && m.wram[0x31] == 1 && i > 2) {
            uint8_t *w = m.wram;
            if (to_step >= 0) {
                /* as the part before it has ended (6B:8654) */
                const uint8_t *b = m.page[0x6B];
                int q = 0;
                while (q < 0x1FF0 && !next_part_at(b, q)) q++;
                w[0x39] = 2;
                w[0x1510] = w[0x0740] = w[0x1568] = w[0x0A68] = w[0x84] = w[0x85] = w[0x8C] = 0;
                w[0x82] = (uint8_t)to_step;
                w[0x83] = q < 0x1FF0 ? b[(b[q + 6] | (b[q + 7] & 0x1F) << 8) + to_step] : 0;
                w[0x31] = 3;
                to_step = -1;
                on_the_way = true;
                if (w[0x83] == to_room) warped = warp, warped_at = logic;
            } else {
                /* what a door does (6B:8AB9) */
                w[0x83] = (uint8_t)to_room;
                w[0x87] = (uint8_t)to_way;
                w[0x8C] = 0;
                w[0x38] = 2;
                w[0x0D80] = w[0x0DD8] = 0;
                warped = warp;
                warped_at = logic;
            }
        }
        const char *poke = getenv("POKE");
        unsigned at, value, when;
        if (poke && sscanf(poke, "%u:%x=%x", &when, &at, &value) == 3 && (unsigned)i == when) m.wram[at & 0x1FFF] = (uint8_t)value;
        view_frame(&m, &(ViewOptions){.side = side, .open_arenas = getenv("OPEN")});
        pce_run_frame(&m);
        pce_audio_render(&m, out, 737);
        if (getenv("REDO")) redo(i, argv[7]);
        bool playing = m.wram[0x30] == 5 && (m.wram[0x31] == 1 || getenv("ALL"));
        if (getenv("KEYS")) write_key();
        if (playing && getenv("ROUTINES") && i == 8) {      /* the area's table of the objects' routines */
            printf("ROUTINES %02X %02X %04X", m.wram[0xA2], m.wram[0x81], routines());
            for (int k = 1; k < 0x60; k++) printf(" %04X", routine_of(k));
            printf("\nCODE %02X %02X ", m.wram[0xA2], m.wram[0x81]);
            for (int k = 0; k < 0x4000; k++) printf("%02X", m.page[0x70 + (k >> 13)][k & 0x1FFF]);
            printf("\n");
        }
        if (playing && getenv("CROPS")) crop_objects(getenv("CROPS"));
        if (playing && getenv("LISTS")) print_list(&m);
        if (playing && getenv("JUMPS")) {
            static int16_t at[0x58];
            static uint8_t kinds[0x58];
            const uint8_t *w = m.wram;
            for (int k = 0x10; k < 0x54; k++) {
                int x = (int16_t)(w[0x0B70 + k] << 8 | w[0x0BC8 + k]), d = x - at[k];
                if (w[0x0750 + k] && w[0x0750 + k] == kinds[k] && (d >= 200 || d <= -200))
                    printf("JUMP %02X_%02X kind %02X type %02X frame %02X param %02X flags %02X layer %d: %d\n", w[0xA2], w[0x83], w[0x0750 + k], w[0x0A10 + k], w[0x0A68 + k],
                           w[0x1040 + k], w[0x10F0 + k], w[0x0F38 + k] & 0x7F, d < 0 ? -((-d + 8) & ~15) : (d + 8) & ~15);
                at[k] = (int16_t)x;
                kinds[k] = w[0x0750 + k];
            }
        }
        if (playing && getenv("KINDS")) {
            static uint8_t seen[1 << 16];
            const uint8_t *w = m.wram, *b = m.page[0x70];
            if (i == 0 || w[0xA2] != seen[65535]) memset(seen, 0, sizeof seen), seen[65535] = w[0xA2];
            for (int k = 0x10; k < 0x54 && b; k++) {
                int kind = w[0x0750 + k], at = kind << 8 | (w[0x0A10 + k] & 15) << 4;
                if (!kind || seen[at]++) continue;
                printf("KIND %02X_%02X kind %02X type %02X:", w[0xA2], w[0x83], kind, w[0x0A10 + k]);
                for (int q = 0x0200; q < 0x0500; q++)        /* (its table's place is different in every area) */
                    if (b[q] == 0xBD && b[q + 1] == 0x50 && b[q + 2] == 0x27) while (q < 0x0500) if (b[++q] == 0xB9) {
                        int e = (b[q + 1] | (b[q + 2] & 0x1F) << 8) + (kind - 1) * 2;
                        printf(" %02X%02X", b[e + 1], b[e]);
                        break;
                    }
                printf("\n");
            }
        }
        if (playing && getenv("MOVES")) {
            static uint8_t was[8];
            static int n, moved[8], room = -1;
            const uint8_t *w = m.wram;
            int now = w[0xA2] << 8 | w[0x83] | (w[0x1EBE] == w[0x1EC6] && !w[0x1EC7]) << 16;
            if ((now != room || i + 1 == frames) && n > 60) {
                printf("MOVES %02X_%02X %s %d frames:", room >> 8 & 255, room & 255, room >> 16 ? "one screen" : "wider", n);
                for (int k = 0; k < 8; k++) printf(" %d", moved[k]);
                printf("\n");
            }
            if (now != room) memset(moved, 0, sizeof moved), n = 0, room = now;
            else for (int k = 0; k < 8; k++) moved[k] += w[0x1E08 + k] != was[k];
            n++;
            memcpy(was, w + 0x1E08, 8);
        }
        if (warp && getenv("FOUND") && i == 0) {
            const uint8_t *b = m.page[0x6B];
            for (int q = 0; b && q < 0x1FF0; q++) {
                if (b[q] != 0xA5 || b[q + 1] != 0x83 || b[q + 2] != 0x0A || b[q + 3] != 0xA8 || b[q + 4] != 0xB9 || b[q + 7] != 0x85) continue;
                int t = b[q + 5] | (b[q + 6] & 0x1F) << 8, least = 0x2000, n = 0;      /* (the rooms' heads follow their table) */
                for (; t + n * 2 < least && n < 64; n++) {
                    int at = b[t + n * 2] | (b[t + n * 2 + 1] & 0x1F) << 8;
                    if (at > t && at < least) least = at;
                }
                printf("ROOMS %02X: %d\n", m.wram[0xA2], n);
                break;
            }
            int steps = 0;                           /* (its parts: a grid of screens for each) */
            for (int q = 0; b && q < 0x1FF0 && !steps; q++) {
                if (b[q] != 0xA5 || b[q + 1] != 0x82 || b[q + 2] != 0x0A || (b[q + 3] & 0xFD) != 0xA8 || (b[q + 4] & 0xFB) != 0xB9 || b[q + 7] != 0x85 || b[q + 8] != 0) continue;
                int t = b[q + 5] | (b[q + 6] & 0x1F) << 8, least = 0x2000;
                for (; t + steps * 2 < least && steps < 64; steps++) {
                    int at = b[t + steps * 2] | (b[t + steps * 2 + 1] & 0x1F) << 8;
                    if (at > t && at < least) least = at;
                }
            }
            for (int q = 0; b && q < 0x1FF0; q++)
                if (next_part_at(b, q)) {
                    printf("PARTS %02X, now %02X in room %02X:", m.wram[0xA2], m.wram[0x82], m.wram[0x83]);
                    for (int s = 0; s < steps; s++) printf(" %02X", b[(b[q + 6] | (b[q + 7] & 0x1F) << 8) + s]);
                    printf("\n");
                    break;
                }
        }
        if (warped && getenv("FOUND") && i == frames - 1)
            printf("FOUND %02X %s at %02X, state %02X/%02X, limits %02X-%02X%02X, screen %s\n", m.wram[0xA2], warp, m.wram[0x83], m.wram[0x30], m.wram[0x31], m.wram[0x1EBE], m.wram[0x1EC6], m.wram[0x1EC7],
                   m.wram[0x1D00 + (m.wram[0x1E8E] & 15) * 16 + (m.wram[0x1E96] & 15)] ? "there" : "none");
        if (warped && getenv("FOUND")) {
            static int here;
            if (playing && m.wram[0x83] == to_room) {
                const uint8_t *w = m.wram, *row = w + 0x1D00 + (w[0x1E8E] & 15) * 16;
                bool all = w[0x1EBE] <= w[0x1EC6] && w[0x1EC6] < 16;
                for (int k = w[0x1EBE]; all && k <= w[0x1EC6]; k++) all = row[k] != 0;
                here += all;
            }
            if (i == frames - 1) printf("HERE %d\n", here);
        }
        if (!playing || !m.vdc.fb_wide) continue;
        for (int y = 0; y < m.vdc.fb_h; y++) lines[level_line_layers()[y] + 1]++;
        if (getenv("STATE") && i % 60 == 0) {
            const uint8_t *w = m.wram;
            int slots = 0, sprites = 0;
            ViewPlace v = view_place();
            for (int k = 0; k < 0x58; k++) slots += w[0x0750 + k] != 0;
            for (int k = 0; k < 64; k++) sprites += (m.vdc.satb[k * 4] & 0x3FF) != 0;
            printf("%u limits %02X00-%02X%02X room %02X_%02X state %02X hero %d life %02X slots %d sprites %d left %d walls %d-%d picture %d side %d\n", logic, w[0x1EBE], w[0x1EC6], w[0x1EC7], w[0xA2], w[0x83], w[0x31],
                   (int16_t)(w[0x0B70] << 8 | w[0x0BC8]), w[0x13B0], slots, sprites, w[0x17], v.wall_left, v.wall_right, v.picture_left, v.side);
        }
        if (getenv("FLICKER")) {
            /* places beside the game's screen that look different for one frame only, when few on it do */
            static uint32_t old[2][PCE_FB_MAX_H][PCE_FB_MAX_W];
            static int w_was[2], n_seen;
            int blocks = 0, within = 0, bx = 0, by = 0, at = view_place().side;
            if (w_was[0] == m.vdc.fb_w && w_was[1] == m.vdc.fb_w)
                for (int y = 32; y + 16 <= m.vdc.fb_h; y += 16) for (int x = 0; x + 16 <= m.vdc.fb_w; x += 16) {
                    int odd = 0;
                    bool beside = x + 16 <= at || x >= at + 256;
                    for (int k = 0; k < 256; k++) {
                        uint32_t c = m.vdc.fb[(y + k / 16) * PCE_FB_MAX_W + x + k % 16];
                        odd += c == old[0][y + k / 16][x + k % 16] && c != old[1][y + k / 16][x + k % 16];
                    }
                    if (odd <= 100) continue;
                    if (beside) blocks++, bx = x, by = y;
                    else within++;
                }
            if (blocks >= 6 && within * 4 < blocks && n_seen++ < 40) {
                printf("FLICKER %u room %02X_%02X: %d blocks, one at %d, %d\n", logic, m.wram[0xA2], m.wram[0x83], blocks, bx, by);
                if (n_seen <= 2) {
                    char path[600];
                    snprintf(path, sizeof path, "%s_flicker%d_%u_%02X_%02X.png", argv[7], n_seen, logic, m.wram[0xA2], m.wram[0x83]);
                    png_write_argb(path, old[1][0], m.vdc.fb_w, m.vdc.fb_h, PCE_FB_MAX_W);
                }
            }
            memcpy(old[0], old[1], sizeof old[0]);
            memcpy(old[1], m.vdc.fb, sizeof old[1]);
            w_was[0] = w_was[1];
            w_was[1] = m.vdc.fb_w;
        }
        unsigned from = 0, to = ~0u;     /* ONLY=from:to: pictures of these frames alone */
        if (getenv("ONLY")) sscanf(getenv("ONLY"), "%u:%u", &from, &to);
        if (every && i % every == 0 && logic >= from && logic <= to) {
            char path[600];
            snprintf(path, sizeof path, "%s_%u_%02X_%02X.png", argv[7], logic, m.wram[0xA2], m.wram[0x83]);
            png_write_argb(path, m.vdc.fb, m.vdc.fb_w, m.vdc.fb_h, PCE_FB_MAX_W);
            if (getenv("ALL")) printf("state %02X side %d walls %d-%d limits %02X00-%02X%02X camera %02X%02X\n", m.wram[0x31], view_place().side, view_place().wall_left, view_place().wall_right, m.wram[0x1EBE], m.wram[0x1EC6], m.wram[0x1EC7], m.wram[0x1E96], m.wram[0x1E08]);
            if (getenv("SPRITES")) {
                for (int k = 0; k < 64; k++) {
                    const uint16_t *s = &m.vdc.satb[k * 4];
                    if (s[0] | s[1]) printf("sprite %d at %d, %d pattern %03X attr %04X\n", k, (s[1] & 0x3FF) - 32, (s[0] & 0x3FF) - 64, s[2], s[3]);
                }
                printf("walls %d-%d of %d\n", m.vdc.wide_x0, m.vdc.wide_x1, m.vdc.fb_w);
            }
            if (getenv("LEVEL")) {
                static int done[256];
                for (int k = 0; k < 8; k++) {
                    int page = m.wram[0x1E8E + k] & 15;
                    if (done[m.wram[0x83]] >> page & 1) continue;
                    done[m.wram[0x83]] |= 1 << page;
                    snprintf(path, sizeof path, "%s_level_%02X_%02X_page%X.png", argv[7], m.wram[0xA2], m.wram[0x83], page);
                    draw_level(path, page);
                }
            }
            if (getenv("OBJECTS")) {
                const uint8_t *w = m.wram;
                printf("%u: layers", logic);
                for (int k = 0; k < 8; k++) printf(" %X%02X (%02X%02X)", w[0x1E96 + k] & 15, w[0x1E08 + k], w[0x1E42 + k], w[0x1E39 + k]);
                printf("\n");
                for (int k = 0; k < 0x58; k++)
                    if (w[0x0750 + k] || w[0x0A68 + k])
                        printf("  %02X: kind %02X type %02X state %02X frame %02X x %d y %d layer %d flags %02X p %02X\n", k, w[0x0750 + k], w[0x0A10 + k], w[0x07A8 + k], w[0x0A68 + k],
                               (int16_t)(w[0x0B70 + k] << 8 | w[0x0BC8 + k]), (int16_t)(w[0x0C78 + k] << 8 | w[0x0CD0 + k]), w[0x0F38 + k], w[0x10F0 + k], w[0x1040 + k]);
            }
            if (getenv("LINES")) {
                const uint8_t *w = m.wram;
                for (int k = 0; k < 8; k++) printf("layer %d: x %03X y %03X shown %03X; grid row:", k, (w[0x1E96 + k] & 15) << 8 | w[0x1E08 + k], (w[0x1E8E + k] & 15) << 8 | w[0x1E20 + k], w[0x1E39 + k] | w[0x1E42 + k] << 8),
                    print_row(w + 0x1D00 + (w[0x1E8E + k] & 15) * 16);
                for (int y = 0, z; y < m.vdc.fb_h; y = z) {
                    for (z = y + 1; z < m.vdc.fb_h && level_line_layers()[z] == level_line_layers()[y] && vdc_row_scroll()[z] == vdc_row_scroll()[y]; z++) {}
                    printf("  lines %d-%d layer %d scroll %03X map y %03X\n", y, z - 1, level_line_layers()[y], vdc_row_scroll()[y], vdc_row_map_y()[y]);
                    if (level_line_layers()[y] == LEVEL_MAP) find_row(vdc_row_scroll()[(y + z) / 2], vdc_row_map_y()[(y + z) / 2]);
                }
            }
            if (getenv("CHANGED")) {        /* what objects have drawn, and the map's cells that are neither that nor the level's (layer 0) */
                const uint8_t *w = m.wram;
                static const int width[4] = {32, 64, 128, 128};
                int wide = width[m.vdc.reg[9] >> 4 & 3], high = m.vdc.reg[9] & 0x40 ? 64 : 32;
                int x = (w[0x1E96] & 15) << 8 | w[0x1E08], y = (w[0x1E8E] & 15) << 8 | w[0x1E20];
                printf("%u: drawn by objects, camera %03X %03X, map %dx%d:", logic, x, y, wide, high);
                changes_list(tell_change);
                printf("\n%u: other cells:", logic);
                for (int cy = y >> 3; cy < (y >> 3) + 28; cy++) for (int cx = (x >> 3) - 8; cx < (x >> 3) + 40; cx++) {
                    uint16_t is = m.vdc.vram[(cy & (high - 1)) * wide + (cx & (wide - 1))], was = level_cell(&m, cx, cy);
                    if (is != was) printf(" %X,%X:%04X>%04X", cx, cy, was, is);
                }
                printf("\n");
            }
            int n = 0;
            for (int y = 0; y < m.vdc.fb_h; y++) n += level_line_layers()[y] == LEVEL_MAP;
            printf("%s: %d lines from the map\n", path, n);
        }
    }
    printf("TOTAL");
    for (int k = 0; k < 9; k++) printf("\t%ld", lines[k]);
    printf("\n");
    return 0;
}
