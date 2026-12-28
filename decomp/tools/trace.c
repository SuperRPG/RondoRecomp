/* Records what the original game's code does, for map.py (which code there is) and check.c
 * (machine states to test functions from).
 *
 *   trace <game.cue> <out dir> --keys FILE EVERY
 *   trace <game.cue> <out dir> --input FILE --part N
 *   trace <game.cue> <out dir> --auto STATE STEP SEED FRAMES [maria]
 *   trace <game.cue> <out dir> --groups
 *
 * --keys   plays a recorded run (tests/rondo/runs of github.com/jeff-strutb/rondoofblood, its
 *          "input"), the pads fed by logic frame, and saves the machine every EVERY of them
 *          (key_NN.bin): no tracing.
 * --part   traces the run from key N to the next. The parts don't depend on each other.
 * --auto   plays one stage step by itself from a saved machine in play: random buttons, no damage (HURT=1: with damage, but
 *          the health is always full).
 * --groups every overlay group loaded, for code nothing else reached (images only).
 *
 * Everything written is derived from the player's disc: it stays in a git-ignored folder.
 *   insns.bin   one record a distinct instruction (Insn)
 *   edges.bin   u32 from, to, kind: jumps through tables, vectors, returns used as jumps
 *   mprs.bin    8 bytes a distinct mapping
 *   images.bin  8 KiB a distinct bank image, as it was when an instruction in it first ran
 *   states.bin  chunks of 1 KiB; states.idx: machine states at routines' entries */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu/huc6280_info.h"
#include "pce/pce.h"
#include "pce/state.h"
#include "recomp/recomp.h"

enum { E_JUMP = 1, E_RTS = 2, E_VECTOR = 3, E_CALL = 4 };
#define MAX_MPR 6
#define CHUNK 1024

typedef struct {
    uint16_t pc;
    uint8_t bank, len;
    uint8_t b[7], n_mpr;
    uint32_t image;          /* bank image it was first seen in */
    uint32_t called;         /* times entered by a call, a jump through a table or a vector */
    uint8_t takes, gives, entered, changed;   /* flow.h: registers a routine starting here takes and gives */
    uint64_t count;
    uint16_t mpr[MAX_MPR];   /* mappings it ran under (the first few) */
} Insn;

static Pce p;
static Insn *ins;
static uint32_t n_ins, cap_ins;
static int32_t *next_var;                    /* chain of variants at one place */
static int32_t head[256][0x2000];            /* index + 1 */
static uint32_t cur[256][0x2000];            /* the variant there now, index + 1 */
static uint32_t cur_gen[256][0x2000];

/* ---- content-addressed blocks ---------------------------------------------------- */

typedef struct { uint64_t *h; uint32_t *id; uint32_t cap, n; FILE *f; size_t size; } Store;

static uint64_t hash64(const uint8_t *d, size_t n)
{
    uint64_t h = 0x9E3779B97F4A7C15ull ^ n;
    for (size_t i = 0; i + 8 <= n; i += 8) {
        uint64_t v;
        memcpy(&v, d + i, 8);
        h = (h ^ v) * 0xFF51AFD7ED558CCDull;
        h ^= h >> 32;
    }
    return h ? h : 1;
}

static uint32_t store_put(Store *s, const uint8_t *d)
{
    if (s->n * 2 >= s->cap) {
        Store o = *s;
        s->cap = o.cap ? o.cap * 2 : 1 << 16;
        s->h = calloc(s->cap, 8);
        s->id = calloc(s->cap, 4);
        for (uint32_t i = 0; i < o.cap; i++)
            if (o.h[i]) {
                uint32_t k = (uint32_t)o.h[i] & (s->cap - 1);
                while (s->h[k]) k = (k + 1) & (s->cap - 1);
                s->h[k] = o.h[i];
                s->id[k] = o.id[i];
            }
        free(o.h);
        free(o.id);
    }
    uint64_t h = hash64(d, s->size);
    uint32_t k = (uint32_t)h & (s->cap - 1);
    while (s->h[k]) {
        if (s->h[k] == h) return s->id[k];
        k = (k + 1) & (s->cap - 1);
    }
    s->h[k] = h;
    s->id[k] = s->n;
    fwrite(d, 1, s->size, s->f);
    return s->n++;
}

static Store images = {.size = 0x2000}, chunks = {.size = CHUNK};
static FILE *idx, *edges_f;

/* ---- mappings, edges --------------------------------------------------------------- */

static uint8_t mprs[65536][8];
static uint32_t n_mprs, cur_mpr;
static uint64_t last_mpr;

static uint32_t mpr_id(const uint8_t *m)
{
    uint64_t v;
    memcpy(&v, m, 8);
    if (v == last_mpr && n_mprs) return cur_mpr;
    last_mpr = v;
    for (uint32_t i = 0; i < n_mprs; i++)
        if (!memcmp(mprs[i], m, 8)) return cur_mpr = i;
    if (n_mprs == 65536) { fprintf(stderr, "too many mappings\n"); exit(1); }
    memcpy(mprs[n_mprs], m, 8);
    return cur_mpr = n_mprs++;
}

static uint64_t *edge_tab;
static uint32_t edge_cap, edge_n;
static void edge(uint32_t from, uint32_t to, uint32_t kind)
{
    uint64_t v = (uint64_t)from << 34 | (uint64_t)to << 4 | kind | 1ull << 63;
    if (edge_n * 2 >= edge_cap) {
        uint64_t *o = edge_tab;
        uint32_t oc = edge_cap;
        edge_cap = oc ? oc * 2 : 1 << 16;
        edge_tab = calloc(edge_cap, 8);
        for (uint32_t i = 0; i < oc; i++)
            if (o[i]) {
                uint32_t k = (uint32_t)(o[i] * 0x9E3779B97F4A7C15ull >> 32) & (edge_cap - 1);
                while (edge_tab[k]) k = (k + 1) & (edge_cap - 1);
                edge_tab[k] = o[i];
            }
        free(o);
    }
    uint32_t k = (uint32_t)(v * 0x9E3779B97F4A7C15ull >> 32) & (edge_cap - 1);
    while (edge_tab[k]) {
        if (edge_tab[k] == v) return;
        k = (k + 1) & (edge_cap - 1);
    }
    edge_tab[k] = v;
    edge_n++;
    uint32_t r[3] = {from, to, kind};
    fwrite(r, 4, 3, edges_f);
}

/* ---- each instruction --------------------------------------------------------------- */

static uint32_t find(uint8_t bank, uint16_t pc)
{
    uint16_t off = pc & 0x1FFF;
    const uint8_t *pg = p.cpu.page_ptr[bank];
    uint8_t b[7] = {0};
    int len = hu_op_len[pg[off]];
    for (int i = 0; i < len; i++) {
        uint16_t a = (uint16_t)(pc + i);
        const uint8_t *q = p.cpu.page_ptr[p.cpu.mpr[a >> 13]];
        b[i] = q ? q[a & 0x1FFF] : 0;
    }
    for (int32_t v = head[bank][off]; v; v = next_var[v - 1])
        if (ins[v - 1].pc == pc && !memcmp(ins[v - 1].b, b, 7)) return (uint32_t)v;
    if (n_ins == cap_ins) {
        cap_ins = cap_ins ? cap_ins * 2 : 1 << 17;
        ins = realloc(ins, cap_ins * sizeof *ins);
        next_var = realloc(next_var, cap_ins * sizeof *next_var);
    }
    Insn *n = &ins[n_ins];
    memset(n, 0, sizeof *n);
    n->pc = pc;
    n->bank = bank;
    n->len = (uint8_t)len;
    memcpy(n->b, b, 7);
    n->image = store_put(&images, pg);
    next_var[n_ins] = head[bank][off];
    head[bank][off] = (int32_t)++n_ins;
    return n_ins;
}

static uint8_t *snap;
static size_t snap_size;
static uint64_t n_states;

static void save_state(uint32_t v)
{
    if (!snap) {
        snap_size = pce_state_size();
        snap = calloc(1, snap_size + CHUNK);
    }
    pce_state_capture(&p, snap);
    uint32_t n = (uint32_t)((snap_size + CHUNK - 1) / CHUNK);
    static uint32_t *ids;
    if (!ids) ids = malloc(n * 4);
    for (uint32_t i = 0; i < n; i++) ids[i] = store_put(&chunks, snap + (size_t)i * CHUNK);
    fwrite(&v, 4, 1, idx);
    fwrite(ids, 4, n, idx);
    n_states++;
}

static uint32_t prev;            /* the last instruction, index + 1 */
static uint8_t prev_op;

static void feed(uint16_t pc);

#include "flow.h"

static void on_step(Pce *q, void *ctx)
{
    (void)ctx;
    HuC6280 *c = &q->cpu;
    uint16_t pc = c->pc;
    uint8_t bank = c->mpr[pc >> 13];
    feed(pc);
    if (c->irq_pending && !(c->p & HU_FLAG_I)) { flow_irq(c->s); prev = 0; prev_op = 0xFF; return; }   /* the interrupt is taken instead */
    if (!c->page_ram[bank] || bank == 0) {
        uint8_t b[3];
        for (int i = 0; i < 3; i++) b[i] = pce_read8(q, (uint16_t)(pc + i));
        flow_step(q, 0, b);
        prev = 0;
        prev_op = 0;
        return;
    }
    uint16_t off = pc & 0x1FFF;
    uint32_t gen = c->page_gen[bank] + 1, v = cur[bank][off];
    if (cur_gen[bank][off] != gen || !v || ins[v - 1].pc != pc) {
        v = find(bank, pc);
        cur[bank][off] = v;
        cur_gen[bank][off] = gen;
    }
    Insn *n = &ins[v - 1];
    n->count++;
    flow_step(q, v, n->b);
    uint16_t m = (uint16_t)mpr_id(c->mpr);
    int i = 0;
    while (i < n->n_mpr && n->mpr[i] != m) i++;
    if (i == n->n_mpr && i < MAX_MPR) n->mpr[n->n_mpr++] = m;

    int kind = 0;
    if (prev_op == 0x20 || prev_op == 0x44) kind = E_CALL;
    else if (prev_op == 0x6C || prev_op == 0x7C) kind = prev ? E_JUMP : E_VECTOR;
    else if (prev_op == 0x60 && prev) {
        uint8_t a = pce_read8(q, (uint16_t)(pc - 3)), b = pce_read8(q, (uint16_t)(pc - 2));
        if (a != 0x20 && b != 0x44) kind = E_RTS;
    }
    if (kind) {
        if (prev && kind != E_CALL) edge(prev - 1, v - 1, (uint32_t)kind);
        uint32_t k = ++n->called;
        if (k == 1 || k == 3 || k == 12 || k == 90 || k == 700 || k == 5000 || k == 30000) save_state(v - 1);
    }
    prev = v;
    prev_op = n->b[0];
}

/* ---- what is played --------------------------------------------------------------------- */

static uint16_t *pads;
static uint32_t n_pads, logic;
static bool playing, automatic;
static uint32_t rnd;

static uint32_t rand32(void)
{
    rnd ^= rnd << 13;
    rnd ^= rnd >> 17;
    rnd ^= rnd << 5;
    return rnd;
}

/* the logic frame's start and the player's damage (69:418B, 69:41A1; docs/findings.md) */
static bool open_frame;
static int force_step = -1;      /* --auto: the stage step the next stage load is given */
static void feed(uint16_t pc)
{
    if (!playing || p.cpu.mpr[2] != 0x69) return;
    uint8_t *w = p.wram;
    if (pc == 0x6D7C && force_step >= 0 && p.cpu.mpr[3] == 0x6A) { w[0x81] = (uint8_t)force_step; force_step = -1; }
    if (pc == 0x418B) {
        if (w[0x33] == 0) {
            open_frame = true;
            if (!automatic) p.pad = (uint8_t)(logic < n_pads ? pads[logic] : 0);
        }
    } else if (pc == 0x41A1) {
        if (open_frame && (automatic && !getenv("HURT") || (logic < n_pads && (pads[logic] & 0x8000)))) w[0x13B0] = 0;
    } else if (pc == 0x4279 && open_frame) {
        open_frame = false;
        logic++;
    }
}

static uint32_t rd32(FILE *f)
{
    uint8_t b[4] = {0};
    if (fread(b, 1, 4, f) != 4) return 0;
    return (uint32_t)(b[0] | b[1] << 8 | b[2] << 16) | (uint32_t)b[3] << 24;
}

static bool start(const char *cue)
{
    char err[256];
    static bool opened;
    if (opened) pce_close(&p);
    if (!pce_init(&p, cue, err, sizeof err) || !pce_boot(&p, err, sizeof err)) { fprintf(stderr, "%s\n", err); return false; }
    opened = true;
    recomp_set_enabled(false);
    p.mute_cdda = true;
    p.on_step = on_step;
    memset(cur, 0, sizeof cur);
    memset(cur_gen, 0, sizeof cur_gen);
    prev = 0;
    prev_op = 0;
    flow_reset();
    logic = 0;
    open_frame = false;
    playing = true;
    return true;
}

static void frame(void)
{
    static int16_t out[4096];
    pce_run_frame(&p);
    pce_audio_render(&p, out, 737);
}

static void report(const char *what)
{
    fprintf(stderr, "%s: %u logic frames; %u instructions, %u images, %llu states (%u chunks), %u mappings\n", what, logic,
            n_ins, images.n, (unsigned long long)n_states, chunks.n, n_mprs);
}

static bool load_input(const char *path)
{
    FILE *f = fopen(path, "rb");
    char head_[12];
    if (!f || fread(head_, 1, 12, f) != 12 || memcmp(head_, "RONDOINPUT1\n", 12)) { fprintf(stderr, "%s: not an input file\n", path); return false; }
    uint32_t n = rd32(f);
    uint8_t *bk = calloc(1, n + 1);
    if (fread(bk, 1, n, f) != n) return false;
    if (n) memcpy(p.bram, bk, n < 0x800 ? n : 0x800);
    free(bk);
    n_pads = rd32(f);
    pads = malloc(n_pads * 2 + 2);
    for (uint32_t i = 0; i < n_pads; i++) { int lo = fgetc(f), hi = fgetc(f); pads[i] = (uint16_t)(lo | hi << 8); }
    fclose(f);
    return true;
}

typedef struct { uint32_t logic, open; } KeyHead;

static bool save_key(const char *path)
{
    size_t sz = pce_state_size();
    uint8_t *b = calloc(1, sz);
    pce_state_capture(&p, b);
    KeyHead h = {logic, open_frame};
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fwrite(&h, sizeof h, 1, f);
    fwrite(b, 1, sz, f);
    fclose(f);
    free(b);
    return true;
}

static bool load_key(const char *path)
{
    size_t sz = pce_state_size();
    uint8_t *b = calloc(1, sz);
    KeyHead h;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && fread(b, 1, sz, f) == sz;
    fclose(f);
    if (!ok) return false;
    pce_state_restore(&p, b);
    logic = h.logic;
    open_frame = h.open;
    free(b);
    return true;
}

static void feed_only(Pce *q, void *ctx) { (void)ctx; feed(q->cpu.pc); }

static bool run_keys(const char *cue, const char *out, const char *path, uint32_t every)
{
    if (!start(cue) || !load_input(path)) return false;
    p.on_step = feed_only;
    char name[600];
    uint32_t k = 0, last = 0;
    int stuck = 0;
    while (logic < n_pads) {
        if (logic >= k * every) {
            snprintf(name, sizeof name, "%s/key_%02u.bin", out, k++);
            if (!save_key(name)) return false;
        }
        frame();
        stuck = logic == last ? stuck + 1 : 0;
        last = logic;
        if (stuck > 3000) { fprintf(stderr, "stuck at %u\n", logic); return false; }
    }
    fprintf(stderr, "%u keys\n", k);
    return true;
}

static bool run_part(const char *cue, const char *out, const char *path, uint32_t part)
{
    if (!start(cue) || !load_input(path)) return false;
    char name[600];
    snprintf(name, sizeof name, "%s/../key_%02u.bin", out, part);
    if (!load_key(name)) { fprintf(stderr, "no %s\n", name); return false; }
    uint32_t end = n_pads;
    snprintf(name, sizeof name, "%s/../key_%02u.bin", out, part + 1);
    FILE *f = fopen(name, "rb");
    KeyHead h;
    if (f) { if (fread(&h, sizeof h, 1, f) == 1) end = h.logic; fclose(f); }
    while (logic < end) frame();
    return true;
}

/* One stage step with random buttons (docs/findings.md, "Stages"): the area change after the
 * loaded state's stage is sent to `step` (bit 7: the stage's second area). */
static bool run_auto(const char *cue, const char *state, uint8_t step, uint32_t seed, int frames, bool maria)
{
    if (!start(cue) || !load_key(state)) { fprintf(stderr, "no %s\n", state); return false; }
    automatic = true;
    rnd = (seed * 131 + step + (maria ? 77 : 0)) * 2654435761u | 1;
    uint8_t *w = p.wram;
    if (w[0x30] != 0x05) { fprintf(stderr, "%s: not in play (mode %02X)\n", state, w[0x30]); return false; }
    w[0x37] = 1;                                      /* the game's own area change */
    force_step = step;
    for (int i = 0; i < 1500 && force_step >= 0; i++) { p.pad = 0; w[0x9F] = maria; frame(); }
    fprintf(stderr, "step %02X: area %02X, forced %d\n", w[0x81], w[0xA2], force_step < 0);
    uint8_t hold = 0;
    int until = 0, room = -1, since = 0;
    for (int i = 0; i < frames; i++) {
        if (w[0x30] != 5 || w[0x31] == 0) w[0x9F] = maria;
        if (i >= until) {
            uint32_t r = rand32();
            hold = 0;
            if (r % 100 < 62) hold |= PAD_RIGHT; else if (r % 100 < 80) hold |= PAD_LEFT;
            r = rand32();
            if (r % 100 < 14) hold |= PAD_UP; else if (r % 100 < 26) hold |= PAD_DOWN;
            until = i + 8 + (int)(rand32() % 50);
        }
        uint32_t r = rand32();
        p.pad = hold;
        if (i % 24 < 10 && (r & 3)) p.pad |= PAD_I;
        if (i % 13 < 4) p.pad |= PAD_II;
        if (r % 900 == 0) p.pad = PAD_SELECT;
        if (w[0x30] == 5) { w[0x94] = 0x99; w[0x98] = 0x5C; }   /* hearts, health */
        w[0x8D] = 0x09;
        if (w[0x30] == 5 && i % 900 == 899) w[0x8F] = (uint8_t)(rand32() % 7);   /* another weapon (guess) */
        frame();
        if (w[0x83] != room) { room = w[0x83]; since = i; }
        if (i - since > 2400 && w[0x30] == 5 && w[0x31] == 1) { w[0x37] = 1; since = i; }
    }
    fprintf(stderr, "step %02X seed %u%s: ends at step %02X area %02X room %02X mode %02X/%02X\n", step, seed, maria ? " Maria" : "",
            w[0x81], w[0xA2], w[0x83], w[0x30], w[0x31]);
    return true;
}

/* every group loaded by the game's own loader (as tools/recomp/gen.c does) */
static bool run_groups(const char *cue, const char *out)
{
    char path[600];
    snprintf(path, sizeof path, "%s/groups.bin", out);
    FILE *f = fopen(path, "wb");
    if (!f || !start(cue)) return false;
    playing = false;
    p.on_step = NULL;
    for (int i = 0; i < 40; i++) frame();
    size_t sz = pce_state_size();
    uint8_t *base = calloc(1, sz);
    pce_state_capture(&p, base);
    for (int g = 0; g < 95; g++) {
        pce_state_restore(&p, base);
        p.cpu.mpr[2] = 0x69;
        p.cpu.mpr[3] = 0x6A;
        bool ok = pce_call(&p, 0x6FD8, (uint8_t)g, 50000000);
        uint32_t r[33] = {(uint32_t)ok};
        for (int b = 0; b < 32; b++) r[b + 1] = store_put(&images, p.page[0x68 + b]);
        fwrite(r, 4, 33, f);
    }
    fclose(f);
    free(base);
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: see the head of trace.c\n"); return 2; }
    const char *out = argv[2];
    char path[600];
    if (!strcmp(argv[3], "--keys")) return run_keys(argv[1], out, argv[4], (uint32_t)atoi(argv[5])) ? 0 : 1;
#define OPEN(var, name) snprintf(path, sizeof path, "%s/" name, out); if (!((var) = fopen(path, "wb"))) { perror(path); return 1; }
    OPEN(images.f, "images.bin")
    OPEN(chunks.f, "states.bin")
    OPEN(idx, "states.idx")
    OPEN(edges_f, "edges.bin")
    bool ok = false;
    snprintf(path, sizeof path, "%s/../../entries.bin", out);   /* program.py --entries: without it, no takes and gives */
    flow_start(path);
    if (!strcmp(argv[3], "--input")) ok = run_part(argv[1], out, argv[4], (uint32_t)atoi(argv[6]));
    else if (!strcmp(argv[3], "--groups")) ok = run_groups(argv[1], out);
    else if (!strcmp(argv[3], "--auto"))
        ok = run_auto(argv[1], argv[4], (uint8_t)strtoul(argv[5], NULL, 16), (uint32_t)atoi(argv[6]), atoi(argv[7]), argc > 8);
    FILE *f;
    OPEN(f, "insns.bin")
    fwrite(ins, sizeof *ins, n_ins, f);
    fclose(f);
    OPEN(f, "mprs.bin")
    fwrite(mprs, 8, n_mprs, f);
    fclose(f);
    fclose(images.f);
    fclose(chunks.f);
    fclose(idx);
    fclose(edges_f);
    if (flow_on) fprintf(stderr, "registers followed: %llu crossings, %llu lost, %llu too deep\n", (unsigned long long)n_nodes,
                         (unsigned long long)flow_lost, (unsigned long long)flow_deep);
    report("done");
    return ok ? 0 : 1;
}
