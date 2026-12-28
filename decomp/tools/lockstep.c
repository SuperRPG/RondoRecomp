/* Plays the game twice at once from a recorded machine state with the same pads: the original code on the
 * interpreter, and with the decompiled code in its place (decomp_call), and compares the two machines after
 * every logic frame.
 *
 *   lockstep <game.cue> <key_NN.bin or boot> --input FILE [FRAMES]
 *   lockstep <game.cue> <key_NN.bin> --auto STEP SEED FRAMES [maria]
 *
 * With TIMES set in the environment, also how long the original takes for each function the C runs, with how often
 * the C goes to memory for it (times.py makes config/time.tsv of that).
 *
 * The original is given all the CPU time it needs right at the blank, as the C takes none. Where they differ
 * the original's machine is copied over, so that each difference is reported once, and play goes on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/state.h"
#include "functions.h"
#include "port.h"
#include "recomp/recomp.h"
#include "util/png.h"

static Pce m[2];                              /* the original, the decompiled */
static uint16_t *pads;
static uint32_t n_pads, logic[2];
static bool open_frame[2], automatic;
static int force_step[2] = {-1, -1};
static uint8_t auto_pad, auto_maria;
static uint64_t in_c, interpreted;

/* the machine at the end of a logic frame: the original gets there later than the C, up to a frame */
typedef struct {
    uint32_t logic;
    uint8_t wram[0x2000], cdram[0x10000], superram[0x30000], adpcm[0x10000];
    uint16_t vram[0x8000], satb[256], reg[32], pal[512];
} Snap;
static Snap at[2][4];

/* ---- how long the original takes (TIMES) ---- */

typedef struct { int fn; long n; } Took;             /* of the original: cycles; of the C: accesses, and in `other` transfers' cycles */
typedef struct { Took of[2000]; long other[2000]; int n; } Calls;
static Calls now_done[2][2], frames_done[2][2][4];   /* machine, in an interrupt, frame */
static double (*sums)[6];                            /* by function: calls, cycles, accesses, their products */
static bool timing;

static void took(int k, bool irq, int fn, long n, long other)
{
    Calls *q = &now_done[k][irq];
    if (q->n < 2000) q->of[q->n] = (Took){fn, n}, q->other[q->n++] = other;
}
static void c_took(int fn, long n, long transfers) { took(1, (G->cpu.p & HU_FI) != 0, fn, n, transfers); }

static void pair_up(uint32_t frame)
{
    for (int irq = 0; irq < 2; irq++) {
        const Calls *a = &frames_done[0][irq][frame & 3], *b = &frames_done[1][irq][frame & 3];
        for (int i = 0, j = 0; j < b->n; j++) {
            int at = i;
            while (at < a->n && a->of[at].fn != b->of[j].fn) at++;
            if (at == a->n) continue;                /* (the machine has done that one for the C too) */
            i = at + 1;
            double t = a->of[at].n - b->other[j], n = b->of[j].n, *s = sums[b->of[j].fn];
            s[0]++, s[1] += t, s[2] += n, s[3] += t * n, s[4] += n * n, s[5] += t * t;
        }
    }
}

enum { OBJECTS = 0xA000, WORK = 0xA313, MOST = 8 };  /* the objects' loop; where it goes to one's work (port.c) */
typedef struct { int fn; uint8_t s; bool irq; uint64_t from, irqs, objects; } Running;
static Running outer[MOST], work = {.fn = -1};
static int depth, work_depth;                        /* interrupts in interrupts: the game's whole frame is in the blank's */
static struct { uint8_t s; uint64_t from; } came[MOST];
static uint64_t in_irqs[MOST], in_objects;           /* cycles, at each depth */

static uint64_t took_since(const Running *r, int d, uint64_t now) { return now - r->from - (in_irqs[d] - r->irqs); }
static void time_step(Pce *p)
{
    static uint8_t s_before;
    static int waits_for_work = -1;
    HuC6280 *c = &p->cpu;
    uint64_t now = c->cycles;
    while (depth && c->s > came[depth - 1].s) depth--, outer[depth + 1].fn = -1, in_irqs[depth] += now - came[depth].from;
    if ((uint8_t)(s_before - c->s) == 3 && c->p & HU_FI && depth < MOST - 1) {
        came[depth].s = c->s;
        came[depth++].from = now;
        outer[depth].fn = -1;
    }
    s_before = c->s;
    Running *r = &outer[depth];
    if (depth == work_depth && work.fn >= 0 && c->s > work.s) {
        uint64_t t = took_since(&work, depth, now);
        took(0, work.irq, work.fn, (long)t, 0);
        in_objects += t;
        work.fn = -1;
    }
    if (r->fn >= 0 && c->s > r->s) {
        took(0, r->irq, r->fn, (long)(took_since(r, depth, now) - (depth == work_depth ? in_objects - r->objects : 0)), 0);
        r->fn = -1;
    }
    if (c->pc == WORK && r->fn >= 0 && functions[r->fn].code == (void *)objects_all_work) { waits_for_work = c->s; work_depth = depth; return; }
    if (waits_for_work < 0 || depth != work_depth) return;
    if (c->s > waits_for_work) { waits_for_work = -1; return; }
    if (c->pc > WORK && c->pc < WORK + 0x20) return;
    const Place *k = place_at(c->pc);
    if (!k || !k->run) return;
    work = (Running){k->function, (uint8_t)waits_for_work, (c->p & HU_FI) != 0, now, in_irqs[depth], 0};
    waits_for_work = -1;
}

/* where decomp_call would run something */
static int time_entry(Pce *p)
{
    HuC6280 *c = &p->cpu;
    if (c->pc >= 0xE000 || outer[depth].fn >= 0) return -1;
    G = p;
    ram = p->wram;
    const Place *k = place_at(c->pc);
    if (k && k->run && (functions[k->function].code == (void *)objects_all_work || !(functions[k->function].flags & (FN_WAITS | FN_RTI))))
        outer[depth] = (Running){k->function, c->s, (c->p & HU_FI) != 0, c->cycles, in_irqs[depth], in_objects};
    return -1;
}

static void snap(int k)
{
    if (timing) for (int irq = 0; irq < 2; irq++) {
        frames_done[k][irq][logic[k] & 3] = now_done[k][irq];
        now_done[k][irq].n = 0;
    }
    Snap *q = &at[k][logic[k] & 3];
    const Pce *p = &m[k];
    q->logic = logic[k];
    memcpy(q->wram, p->wram, sizeof q->wram);
    memcpy(q->cdram, p->cdram, sizeof q->cdram);
    memcpy(q->superram, p->superram, sizeof q->superram);
    memcpy(q->adpcm, p->adpcm, sizeof q->adpcm);
    memcpy(q->vram, p->vdc.vram, sizeof q->vram);
    memcpy(q->satb, p->vdc.satb, sizeof q->satb);
    memcpy(q->reg, p->vdc.reg, sizeof q->reg);
    memcpy(q->pal, p->vce.pal, sizeof q->pal);
}

/* as trace.c's: pads by logic frame, and no damage where the recording has none */
static void on_step(Pce *p, void *ctx)
{
    int k = p == &m[1];
    uint16_t pc = p->cpu.pc;
    if (timing && !k) time_step(p);
    interpreted += k;
    uint8_t *w = p->wram;
    if (p->cpu.mpr[2] != 0x69) return;
    if (pc == 0x6D7C && force_step[k] >= 0 && p->cpu.mpr[3] == 0x6A) { w[0x81] = (uint8_t)force_step[k]; force_step[k] = -1; }
    if (pc == 0x418B && w[0x33] == 0) {
        open_frame[k] = true;
        p->pad = automatic ? auto_pad : (uint8_t)(logic[k] < n_pads ? pads[logic[k]] : 0);
    } else if (pc == 0x41A1) {
        if (open_frame[k] && (automatic || (logic[k] < n_pads && (pads[logic[k]] & 0x8000)))) w[0x13B0] = 0;
    } else if (pc == 0x4279 && open_frame[k]) {
        open_frame[k] = false;
        logic[k]++;
        snap(k);
    }
}

static bool tracing;                          /* TRACE_C set: every call in the first frames */
static int call(Pce *p)
{
    uint16_t pc = p->cpu.pc;
    uint8_t s = p->cpu.s, bank = p->cpu.mpr[pc >> 13];
    static int watched = -1;                 /* WATCH=2051: that byte of the C's RAM, at every call it changed by */
    static uint8_t was;
    if (watched < 0) watched = getenv("WATCH") ? (int)strtol(getenv("WATCH"), NULL, 16) & 0x1FFF : 0;
    if (tracing && watched && p->wram[watched] != was) printf("%04X is %02X before %02X:%04X\n", 0x2000 + watched, was = p->wram[watched], bank, pc);
    int n = decomp_call(p);
    if (tracing && watched && p->wram[watched] != was) printf("%04X is %02X after %02X:%04X\n", 0x2000 + watched, was = p->wram[watched], bank, pc);
    in_c += n >= 0;
    if (tracing && n < 0) {
        const Place *q = place_at(pc);
        if (q) printf("%02X:%04X stays: %s, flags %d\n", bank, pc, functions[q->function].name, functions[q->function].flags);
    }
    if (tracing && n >= 0) printf("%02X:%04X stack %02X -> %02X:%04X stack %02X\n", bank, pc, s, p->cpu.mpr[p->cpu.pc >> 13], p->cpu.pc, p->cpu.s);
    return n;
}

static void frame(int k)
{
    static int16_t out[4096];
    pce_set_extra_cpu(k ? 0 : 263);
    pce_set_extra_at_blank(true);
    pce_set_native(k ? call : timing ? time_entry : NULL);
    pce_run_frame(&m[k]);
    pce_audio_render(&m[k], out, 737);
}

static uint32_t rnd;
static uint32_t rand32(void)
{
    rnd ^= rnd << 13;
    rnd ^= rnd >> 17;
    rnd ^= rnd << 5;
    return rnd;
}

static uint32_t rd32(FILE *f)
{
    uint8_t b[4] = {0};
    return fread(b, 1, 4, f) == 4 ? (uint32_t)(b[0] | b[1] << 8 | b[2] << 16) | (uint32_t)b[3] << 24 : 0;
}

static unsigned different[8], shown;
/* the stack, and the scratch bytes: what the C leaves in those is wanted by nobody (tools/scratch.py) */
static bool passed_over(int i) { return i < 0x18 || (i >= 0x100 && i < 0x200) || (i >= 0x6FF && i < 0x705); }
static bool compare(uint32_t f, const Snap *a, const Snap *b)
{
    int n = 0;
    for (int i = 0; i < 0x2000; i++) n += a->wram[i] != b->wram[i] && !passed_over(i);
#define APART(what) (memcmp(a->what, b->what, sizeof a->what) != 0)
    const Vdc *v = &m[0].vdc, *w = &m[1].vdc;
    bool pic = v->fb_w != w->fb_w || v->fb_h != w->fb_h || memcmp(v->fb, w->fb, (size_t)(v->fb_w * v->fb_h) * 4);
    /* 6B:9E00: the jump table helper keeps an address in its own code (check.c) */
    enum { SCRATCH = 0x3 * 0x2000 + 0x1E00 };
    bool code = memcmp(a->superram, b->superram, SCRATCH) || memcmp(a->superram + SCRATCH + 2, b->superram + SCRATCH + 2, sizeof a->superram - SCRATCH - 2) || APART(cdram);
    bool what[8] = {n, APART(vram), APART(pal), APART(reg), APART(satb), code, pic, APART(adpcm)};
    static const char *const name[8] = {"RAM", "video RAM", "palette", "video registers", "sprites", "code RAM", "picture", "sample RAM"};
    bool any = false;
    for (int i = 0; i < 8; i++) { different[i] += what[i]; any |= what[i]; }
    if (!any) return true;
    if (shown++ < 12) {
        printf("frame %u, logic %u, mode %02X/%02X stage %02X:", f, a->logic, a->wram[0x30], a->wram[0x31], a->wram[0x81]);
        for (int i = 0; i < 8; i++) if (what[i]) printf(" %s", name[i]);
        for (int i = 0, k = 0; i < 0x2000 && k < 10; i++)
            if (a->wram[i] != b->wram[i] && !passed_over(i)) { printf(" $%04X %02X not %02X", 0x2000 + i, b->wram[i], a->wram[i]); k++; }
        for (int i = 0; what[1] && i < 0x8000; i++)
            if (a->vram[i] != b->vram[i]) { printf(" video %04X %04X not %04X", i, b->vram[i], a->vram[i]); break; }
        for (int i = 0; what[5] && i < 0x30000; i++)
            if (a->superram[i] != b->superram[i]) { printf(" %02X:%04X %02X not %02X", 0x68 + (i >> 13), i & 0x1FFF, b->superram[i], a->superram[i]); break; }
        for (int i = 0; what[5] && i < 0x10000; i++)
            if (a->cdram[i] != b->cdram[i]) { printf(" %02X:%04X %02X not %02X", 0x80 + (i >> 13), i & 0x1FFF, b->cdram[i], a->cdram[i]); break; }
        for (int i = 0; what[3] && i < 32; i++)
            if (a->reg[i] != b->reg[i]) printf(" register %d %04X not %04X", i, b->reg[i], a->reg[i]);
        for (int i = 0; pic && i < v->fb_h; i++)
            if (memcmp(v->fb + i * v->fb_w, w->fb + i * v->fb_w, (size_t)v->fb_w * 4)) { printf(" from line %d of %d", i, v->fb_h); break; }
        printf("%s\n", n > 10 ? " ..." : "");
        const char *dir = getenv("PICTURES");        /* a folder for both pictures of each */
        for (int k = 0; pic && dir && k < 2; k++) {
            char path[600];
            snprintf(path, sizeof path, "%s/%u_%s.png", dir, f, k ? "c" : "original");
            png_write_argb(path, m[k].vdc.fb, m[k].vdc.fb_w, m[k].vdc.fb_h, m[k].vdc.fb_w);
        }
        fflush(stdout);
    }
    return false;
}

int main(int argc, char **argv)
{
    if (argc < 5) { fprintf(stderr, "usage: see the head of lockstep.c\n"); return 2; }
    char err[256];
    size_t sz = pce_state_size();
    uint8_t *state = calloc(1, sz);
    uint32_t head[2];
    bool boot = !strcmp(argv[2], "boot");
    FILE *f = boot ? NULL : fopen(argv[2], "rb");
    if (boot) head[0] = head[1] = 0;
    else if (!f || fread(head, 4, 2, f) != 2 || fread(state, 1, sz, f) != sz) { fprintf(stderr, "%s: can't read\n", argv[2]); return 1; }
    if (f) fclose(f);
    recomp_set_enabled(false);
    uint32_t frames = 0xFFFFFFFF;
    bool maria = false;
    if (!strcmp(argv[3], "--auto")) {
        automatic = true;
        force_step[0] = force_step[1] = (int)strtoul(argv[4], NULL, 16);
        maria = argc > 7;
        rnd = ((uint32_t)atoi(argv[5]) * 131 + (uint32_t)force_step[0] + (maria ? 77 : 0)) * 2654435761u | 1;
        frames = (uint32_t)atoi(argv[6]);
        auto_maria = maria;
    } else {
        f = fopen(argv[4], "rb");
        fseek(f, 12, SEEK_SET);
        fseek(f, (long)rd32(f), SEEK_CUR);
        n_pads = rd32(f);
        pads = malloc(n_pads * 2 + 2);
        for (uint32_t i = 0; i < n_pads; i++) { int lo = fgetc(f), hi = fgetc(f); pads[i] = (uint16_t)(lo | hi << 8); }
        fclose(f);
        if (argc > 5) frames = (uint32_t)atoi(argv[5]);
    }
    for (int k = 0; k < 2; k++) {
        if (!pce_init(&m[k], argv[1], err, sizeof err) || !pce_boot(&m[k], err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }
        if (!boot) pce_state_restore(&m[k], state);
        m[k].mute_cdda = true;
        m[k].on_step = on_step;
        logic[k] = head[0];
        open_frame[k] = head[1];
        if (automatic) m[k].wram[0x37] = 1;          /* the game's own area change */
    }
    if (getenv("TIMES")) {
        timing = true;
        decomp_took = c_took;
        sums = calloc((size_t)n_functions, sizeof *sums);
        for (int d = 0; d < MOST; d++) outer[d].fn = -1;
    }
    uint8_t hold = 0;
    uint32_t until = 0, compared = 0, same = 0, late = 0, last = head[0], i;
    for (i = 0; i < frames && (automatic || logic[0] < n_pads); i++) {
        if (automatic) {                             /* trace.c's player */
            for (int k = 0; k < 2; k++) {
                uint8_t *w = m[k].wram;
                if (force_step[k] >= 0 || w[0x30] != 5 || w[0x31] == 0) w[0x9F] = maria;
                if (w[0x30] == 5) { w[0x94] = 0x99; w[0x98] = 0x5C; }
                w[0x8D] = 0x09;
                if (i % 3000 == 2999 && w[0x30] == 5 && w[0x31] == 1) w[0x37] = 1;
            }
            if (i >= until) {
                uint32_t r = rand32();
                hold = r % 100 < 62 ? PAD_RIGHT : r % 100 < 80 ? PAD_LEFT : 0;
                r = rand32();
                hold |= r % 100 < 14 ? PAD_UP : r % 100 < 26 ? PAD_DOWN : 0;
                until = i + 8 + rand32() % 50;
            }
            uint32_t r = rand32();
            auto_pad = hold;
            if (i % 24 < 10 && (r & 3)) auto_pad |= PAD_I;
            if (i % 13 < 4) auto_pad |= PAD_II;
            if (r % 900 == 0) auto_pad = PAD_SELECT;
        }
        frame(0);
        if (getenv("SAVE") && logic[0] >= strtoul(getenv("SAVE"), NULL, 10)) {      /* SAVE=logic frame:file: the original there, as a key */
            f = fopen(strchr(getenv("SAVE"), ':') + 1, "wb");
            pce_state_capture(&m[0], state);
            fwrite((uint32_t[2]){logic[0], open_frame[0]}, 4, 2, f);
            fwrite(state, 1, sz, f);
            fclose(f);
            printf("saved at logic %u\n", logic[0]);
            return 0;
        }
        if (getenv("TRACE_C") && i == (uint32_t)atoi(getenv("TRACE_C"))) tracing = true;
        frame(1);
        tracing = false;
        uint32_t both = logic[0] < logic[1] ? logic[0] : logic[1];
        const Snap *q = &at[0][both & 3], *r = &at[1][both & 3];
        if (both == last || q->logic != both || r->logic != both) {      /* loading, or one is behind */
            if (logic[0] < logic[1] + 3 && logic[1] < logic[0] + 3) continue;
            late++;
            if (shown++ < 12) printf("frame %u: out of step, logic %u and %u, mode %02X/%02X\n", i, logic[0], logic[1], m[0].wram[0x30], m[0].wram[0x31]);
        } else {
            last = both;
            compared++;
            if (compare(i, q, r)) {
                same++;
                if (timing) pair_up(both);
                continue;
            }
        }
        last = logic[0];
        pce_state_capture(&m[0], state);
        pce_state_restore(&m[1], state);
        places_changed();
        logic[1] = logic[0];
        open_frame[1] = open_frame[0];
        force_step[1] = force_step[0];
    }
    for (int k = 0; timing && k < n_functions; k++)
        if (sums[k][0]) printf("TIME\t%s\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\n", functions[k].name, sums[k][0], sums[k][1], sums[k][2], sums[k][3], sums[k][4], sums[k][5]);
    printf("TOTAL\t%u\t%u\t%u\t%u\t%llu\t%llu", i, compared, same, late, (unsigned long long)in_c, (unsigned long long)interpreted);
    for (int k = 0; k < 8; k++) printf("\t%u", different[k]);
    printf("\n");
    return 0;
}
