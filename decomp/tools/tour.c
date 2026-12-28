/* Plays a recorded part with the decompiled code and a widened picture, and takes pictures of it.
 *
 *   tour <game.cue> <key_NN.bin> <input> <pixels a side> <frames> <a picture every> <folder/name>
 *
 * Prints how many of the pictures' lines came from each scroll layer, and from the map in VRAM. With LISTS set
 * in the environment, also every room's list of what appears in it; with STATE, where things are every second;
 * with KEYS, writes a key_NN.bin at the start of each room and every 1,500 frames into that folder, and a
 * door_NN.bin when it is left; with ALL, pictures of what isn't play too. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* pads by logic frame, and no damage where the recording has none (lockstep.c) */
static void on_step(Pce *p, void *ctx)
{
    uint16_t pc = p->cpu.pc;
    uint8_t *w = p->wram;
    if (p->cpu.mpr[2] != 0x69) return;
    if (pc == 0x418B && w[0x33] == 0) {
        open_frame = true;
        p->pad = (uint8_t)(logic < n_pads ? pads[logic] : 0);
    } else if (pc == 0x41A1) {
        if (open_frame && logic < n_pads && (pads[logic] & 0x8000)) w[0x13B0] = 0;
    } else if (pc == 0x4279 && open_frame) {
        open_frame = false;
        logic++;
    }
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

static uint32_t rd32(FILE *f)
{
    uint8_t b[4] = {0};
    return fread(b, 1, 4, f) == 4 ? (uint32_t)(b[0] | b[1] << 8 | b[2] << 16) | (uint32_t)b[3] << 24 : 0;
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
    if (!pce_init(&m, argv[1], err, sizeof err) || !pce_boot(&m, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }
    pce_state_restore(&m, state);
    m.mute_cdda = true;
    m.on_step = on_step;
    logic = head[0];
    open_frame = head[1];
    pce_set_native(decomp_call);
    pce_set_patch_hook(decomp_patched);
    static long lines[9];
    static int16_t out[4096];
    for (int i = 0; i < frames && logic < n_pads; i++) {
        view_frame(&m, &(ViewOptions){.side = side});
        pce_run_frame(&m);
        pce_audio_render(&m, out, 737);
        bool playing = m.wram[0x30] == 5 && (m.wram[0x31] == 1 || getenv("ALL"));
        if (getenv("KEYS")) write_key();
        if (playing && getenv("LISTS")) print_list(&m);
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
        if (every && i % every == 0) {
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
