/* Plays a recorded part with the decompiled code and a widened picture, and takes pictures of it.
 *
 *   tour <game.cue> <key_NN.bin> <input> <pixels a side> <frames> <a picture every> <folder/name>
 *
 * Prints how many of the pictures' lines came from each scroll layer, and from the map in VRAM. With LISTS set
 * in the environment, also every room's list of what appears in it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"
#include "pce/state.h"
#include "port.h"
#include "recomp/recomp.h"
#include "util/png.h"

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
    level_sides(&m, true);
    static long lines[9];
    static int16_t out[4096];
    for (int i = 0; i < frames && logic < n_pads; i++) {
        m.vdc.wide = side;
        m.vdc.wide_x0 = 0;
        m.vdc.wide_x1 = 256 + 2 * side;
        pce_run_frame(&m);
        pce_audio_render(&m, out, 737);
        bool playing = m.wram[0x30] == 5 && m.wram[0x31] == 1;
        if (playing && getenv("LISTS")) print_list(&m);
        if (!playing || !m.vdc.fb_wide) continue;
        for (int y = 0; y < m.vdc.fb_h; y++) lines[level_line_layers()[y] + 1]++;
        if (every && i % every == 0) {
            char path[600];
            snprintf(path, sizeof path, "%s_%u_%02X_%02X.png", argv[7], logic, m.wram[0xA2], m.wram[0x83]);
            png_write_argb(path, m.vdc.fb, m.vdc.fb_w, m.vdc.fb_h, PCE_FB_MAX_W);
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
