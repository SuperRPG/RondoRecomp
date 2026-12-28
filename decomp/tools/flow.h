/* Which registers a routine really takes and gives: every register value is followed from where it is
 * set to where something is done with it. Moving it (TAX, PHA, PLA...) doesn't count. When a value that
 * is used has crossed into a routine, the routine takes that register; when it has crossed out of one,
 * the routine gives it. A register that ever comes back with another number than it went in with is
 * `changed`. Included by trace.c.
 *
 * A value is a Node (0: just set). Crossing a routine's border makes a new node that remembers the old
 * one; using a node marks its border and those before it. */
enum { R_A, R_X, R_Y, R_C, R_Z, R_N, R_V, R_COUNT };
enum { K_PLAIN, K_PUSH, K_PULL, K_PHP, K_PLP, K_MOVE, K_SWAP, K_CALL, K_RTS, K_RTI };
typedef struct { uint8_t kind, r1, r2, reads, sets; } Effect;
#include "effects.h"                 /* effect_of[256], card_calls[]: program.py --effects */

#define RING (1u << 20)
#define MAX_FRAMES 256
#define MAX_ENTRIES 32
typedef struct { uint64_t parent; uint32_t routine; uint8_t reg, gives, done; } Node;
typedef struct { uint32_t routine; uint8_t a, x, y, p; uint64_t in[R_COUNT], before[R_COUNT]; } Entry;
typedef struct { uint8_t s; bool irq, called; int n; Entry e[MAX_ENTRIES]; } Frame;

static Node ring[RING];
static uint64_t n_nodes = 1;
static uint64_t now_in[R_COUNT], on_stack[256][4];
static Frame frames[MAX_FRAMES];
static int n_frames;
static bool flow_on, called_now;
static uint8_t is_entry[256][0x2000];
static uint64_t flow_lost, flow_deep;

static uint64_t cross(uint64_t parent, uint32_t routine, int reg, bool gives)
{
    Node *n = &ring[n_nodes % RING];
    *n = (Node){parent, routine, (uint8_t)reg, gives, 0};
    return n_nodes++;
}

static void used(uint64_t v)
{
    while (v) {
        if (v + RING <= n_nodes) { flow_lost++; return; }
        Node *n = &ring[v % RING];
        if (n->done) return;
        n->done = 1;
        Insn *i = &ins[n->routine - 1];
        if (n->gives) i->gives |= (uint8_t)(1 << n->reg); else i->takes |= (uint8_t)(1 << n->reg);
        v = n->parent;
    }
}

static void enter(Frame *f, uint32_t routine)
{
    if (f->n && f->e[f->n - 1].routine == routine) return;            /* a loop to its own start */
    if (f->n == MAX_ENTRIES) { flow_deep++; return; }
    Entry *e = &f->e[f->n++];
    e->routine = routine;
    e->a = p.cpu.a;
    e->x = p.cpu.x;
    e->y = p.cpu.y;
    e->p = p.cpu.p;
    ins[routine - 1].entered = 1;
    for (int r = 0; r < R_COUNT; r++) {
        e->before[r] = now_in[r];
        e->in[r] = now_in[r] = cross(now_in[r], routine, r, false);
    }
}

/* a frame ends: what it leaves in the registers was given by its routines, the last one first. What an
 * ending pulls that a routine before it in the frame pushed at its start was only kept. `sets`: registers
 * a System Card call is about to set. */
static void leave(Frame *f, uint8_t sets)
{
    const HuC6280 *c = &p.cpu;
    int n = f->n;
    for (int j = 0; j < n; j++) {
        Entry *e = &f->e[j];
        uint8_t d = e->p ^ c->p;
        ins[e->routine - 1].changed |= (uint8_t)(sets | (e->a != c->a) << R_A | (e->x != c->x) << R_X | (e->y != c->y) << R_Y |
                                                 (d & 1) << R_C | (d >> 1 & 1) << R_Z | (d >> 7 & 1) << R_N | (d >> 6 & 1) << R_V);
    }
    for (int r = 0; r < R_COUNT; r++)
        for (int j = n - 1; j >= 0; j--) {
            int k = j;
            while (k >= 0 && now_in[r] != f->e[k].in[r]) k--;
            if (k >= 0) { now_in[r] = f->e[k].before[r]; j = k; continue; }
            if (!(ins[f->e[j].routine - 1].gives >> r & 1)) now_in[r] = cross(now_in[r], f->e[j].routine, r, true);
        }
    f->n = 0;
}

static Frame *push_frame(uint8_t s, bool irq)
{
    while (n_frames && frames[n_frames - 1].s <= s && !irq) n_frames--;   /* left without returning */
    if (n_frames == MAX_FRAMES) { memmove(frames, frames + 1, sizeof frames - sizeof *frames); n_frames--; }
    Frame *f = &frames[n_frames++];
    f->s = s;
    f->irq = irq;
    f->called = called_now;
    f->n = 0;
    called_now = false;
    return f;
}

static void flow_reset(void)
{
    memset(now_in, 0, sizeof now_in);
    memset(on_stack, 0, sizeof on_stack);
    n_frames = 0;
    called_now = false;
}

static void flow_irq(uint8_t s)
{
    if (!flow_on) return;
    on_stack[s][0] = on_stack[(uint8_t)(s - 1)][0] = 0;
    for (int i = 0; i < 4; i++) on_stack[(uint8_t)(s - 2)][i] = now_in[R_C + i];
    push_frame((uint8_t)(s - 3), true);
}

static void flow_return(uint8_t s, uint8_t sets)
{
    while (n_frames && frames[n_frames - 1].s <= s && !frames[n_frames - 1].irq) leave(&frames[--n_frames], sets);
}

/* before the instruction at pc runs; `routine`: its Insn, index + 1 (0: the System Card's own stubs) */
static void flow_step(const Pce *q, uint32_t routine, const uint8_t *b)
{
    if (!flow_on) return;
    const HuC6280 *c = &q->cpu;
    uint8_t s = c->s;
    if (called_now) enter(push_frame(s, false), routine);
    else if (routine && n_frames && is_entry[c->mpr[c->pc >> 13]][c->pc & 0x1FFF]) enter(&frames[n_frames - 1], routine);
    const Effect *e = &effect_of[b[0]];
    for (int r = 0; r < R_COUNT; r++)
        if (e->reads >> r & 1) used(now_in[r]);
    switch (e->kind) {
    case K_PUSH: on_stack[s][0] = now_in[e->r1]; break;
    case K_PULL: now_in[e->r1] = now_in[R_Z] = now_in[R_N] = on_stack[(uint8_t)(s + 1)][0]; break;
    case K_PHP: for (int i = 0; i < 4; i++) on_stack[s][i] = now_in[R_C + i]; break;
    case K_PLP: for (int i = 0; i < 4; i++) now_in[R_C + i] = on_stack[(uint8_t)(s + 1)][i]; break;
    case K_MOVE: now_in[e->r1] = now_in[R_Z] = now_in[R_N] = now_in[e->r2]; break;
    case K_SWAP: { uint64_t v = now_in[e->r1]; now_in[e->r1] = now_in[e->r2]; now_in[e->r2] = v; break; }
    case K_RTS: flow_return(s, 0); break;
    case K_RTI:
        while (n_frames && !frames[n_frames - 1].irq) n_frames--;
        if (n_frames) called_now = frames[--n_frames].called;
        for (int i = 0; i < 4; i++) now_in[R_C + i] = on_stack[(uint8_t)(s + 1)][i];
        break;
    default:
        for (int r = 0; r < R_COUNT; r++)
            if (e->sets >> r & 1) now_in[r] = 0;
    }
    bool jump = b[0] == 0x4C, call = b[0] == 0x20;
    uint16_t to = (uint16_t)(b[1] | b[2] << 8);
    if ((jump || call) && to >= 0xE000 && c->mpr[7] == 0) {            /* a System Card call: done before the next step */
        const Effect *k = &card_calls[(to - 0xE000) / 3 % 80];
        for (int r = 0; r < R_COUNT; r++)
            if (k->reads >> r & 1) used(now_in[r]);
        for (int r = 0; r < R_COUNT; r++)
            if (k->sets >> r & 1) now_in[r] = 0;
        if (jump) flow_return(s, k->sets);
    } else if (e->kind == K_CALL) {
        on_stack[s][0] = on_stack[(uint8_t)(s - 1)][0] = 0;
        called_now = true;
    }
}

static bool flow_start(const char *entries)
{
    FILE *f = fopen(entries, "rb");
    if (!f) return false;
    flow_on = fread(is_entry, 1, sizeof is_entry, f) == sizeof is_entry;
    fclose(f);
    return flow_on;
}
