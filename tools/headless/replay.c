/* See replay.h. */
#include "replay.h"

#include <stdio.h>
#include <stdlib.h>

#include "pce/state.h"
#include "port.h"

static uint16_t *pads;               /* a run's: the pad, and bit 15 where the hero can't be hurt */
static uint32_t n_pads, at;
static bool open_frame;
static uint8_t held;

/* FTRACE=file: at each end of a frame of the game: its number, where the machine is, its RAM */
static void frame_trace(const Pce *p)
{
    static FILE *f; static int looked;
    if (!looked) { looked = 1; const char *n = getenv("FTRACE"); if (n) f = fopen(n, "wb"); }
    if (!f) return;
    uint32_t head[4] = {at, (uint32_t)p->frame, (uint32_t)p->line, 0};
    fwrite(head, 4, 4, f); fwrite(p->wram, 1, 0x2000, f); fflush(f);
}

/* the game's frame (port.h: decomp_frame): it begins, the pad is read, the frame is counted */
static void on_frame(Pce *p, bool starts)
{
    if (starts) {
        open_frame = true;
        p->pad = held = (uint8_t)(at < n_pads ? pads[at] : 0);
        if (at < n_pads && (pads[at] & 0x8000)) p->wram[0x13B0] = 0;
    } else if (open_frame) {
        open_frame = false;
        frame_trace(p);
        at++;
    }
}

/* the same where the CPU runs it */
static void on_step(Pce *p, void *ctx)
{
    uint16_t pc = p->cpu.pc;
    (void)ctx;
    if (p->cpu.mpr[2] != 0x69) return;
    if (pc == 0x41A1) on_frame(p, true);
    else if (pc == 0x4279) on_frame(p, false);
}

static uint32_t rd32(FILE *f)
{
    uint8_t b[4] = {0};
    return fread(b, 1, 4, f) == 4 ? (uint32_t)(b[0] | b[1] << 8 | b[2] << 16) | (uint32_t)b[3] << 24 : 0;
}

const char *replay_start(Pce *p, const char *state_path, const char *pads_path)
{
    uint8_t *state = calloc(1, pce_state_size());
    uint32_t head[2];
    FILE *f = fopen(state_path, "rb");
    bool good = f && fread(head, 4, 2, f) == 2 && fread(state, 1, pce_state_packed_size(), f) == pce_state_packed_size();
    if (f) fclose(f);
    if (!good) { free(state); return "can't read the state"; }
    pce_state_unpack(state);
    pce_state_restore(p, state);
    free(state);
    f = fopen(pads_path, "rb");
    if (!f) return "can't read the pads";
    fseek(f, 12, SEEK_SET);
    fseek(f, (long)rd32(f), SEEK_CUR);
    n_pads = rd32(f);
    pads = malloc(n_pads * 2 + 2);
    for (uint32_t i = 0; i < n_pads; i++) { int lo = fgetc(f), hi = fgetc(f); pads[i] = (uint16_t)(lo | hi << 8); }
    fclose(f);
    at = head[0];
    open_frame = head[1];
    p->on_step = on_step;
    decomp_frame = on_frame;
    return NULL;
}

void replay_keep(Pce *p, const char *state_path)
{
    uint8_t *state = calloc(1, pce_state_size());
    pce_state_capture(p, state);
    pce_state_pack(state);
    FILE *f = fopen(state_path, "wb");
    if (f) {
        fwrite((uint32_t[2]){at, open_frame}, 4, 2, f);
        fwrite(state, 1, pce_state_packed_size(), f);
        fclose(f);
    }
    free(state);
}

unsigned replay_frame(void) { return at; }
uint8_t replay_pad(void) { return held; }
