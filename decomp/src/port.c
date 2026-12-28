/* The decompiled code in the place of the original's, where the running machine comes to it. */
#include "port.h"
#include "game.h"

#include <stdlib.h>
#include <string.h>

/* What has to run on the machine now: functions the host has changed (pce_patch), and all that
 * call those by name, for a call in C would pass the change by. */
static u8 *kept_back, *changed, *was_whole;

static void settle(void)
{
    for (int f = 0; f < n_functions; f++) kept_back[f] = changed[f];
    for (bool more = true; more;) {
        more = false;
        for (int f = 0; f < n_functions; f++)
            for (int k = functions[f].calls; !kept_back[f] && k < functions[f + 1].calls; k++)
                if (kept_back[calls[k]]) kept_back[f] = more = 1;
    }
    stays = kept_back;
}

static void start(void)
{
    kept_back = calloc((size_t)n_functions, 1);
    changed = calloc((size_t)n_functions, 1);
    was_whole = calloc((size_t)n_places, 1);
    settle();
}

static bool is_whole(const Pce *p, const Place *k)
{
    const u8 *page = p->page[k->bank];
    uint64_t h = 0xCBF29CE484222325ull;
    if (!page) return false;
    for (int s = 0; s < k->n_spans; s++) {
        const Span *q = &spans[k->spans + s];
        for (int i = 0; i < q->len; i++) {
            u16 a = (u16)(k->pc + q->off + i);
            if (a >> 13 != k->pc >> 13) return false;
            h = (h ^ page[a & 0x1FFF]) * 0x100000001B3ull;
        }
    }
    return h == k->hash;
}

static bool touches(const Place *k, int off, int len)
{
    for (int s = 0; s < k->n_spans; s++) {
        const Span *q = &spans[k->spans + s];
        int from = (k->pc + q->off) & 0x1FFF;
        if (from < off + len && off < from + q->len) return true;
    }
    return false;
}

void decomp_patched(Pce *p, int bank, int off, int len, bool after)
{
    if (!stays) start();
    if (bank < 0) {
        places_changed();
        return;
    }
    bool any = false;
    for (int i = 0; i < n_places; i++) {
        const Place *k = &places[i];
        if (k->bank != bank || !touches(k, off, len)) continue;
        bool whole = is_whole(p, k);
        if (!after) was_whole[i] = whole;
        else if (whole != was_whole[i]) {
            changed[k->function] = !whole;
            any = true;
        }
    }
    if (any) settle();
}

bool decomp_slows, decomp_in_play_only;

/* in play, or GAME OVER is shown over the level as it was left */
static bool in_play(void) { return ram[0x30] == 5 || (ram[0x30] == 7 && ram[0x31] >= 1 && ram[0x31] <= 3); }

int decomp_call(Pce *p)
{
    HuC6280 *c = &p->cpu;
    if (c->p & (HU_FT | HU_FD) || c->pc >= 0xE000) return -1;
    if (!stays) start();
    G = p;
    ram = p->wram;
    if (decomp_in_play_only && !in_play()) return -1;
    const Place *k = place_at(c->pc);
    if (!k || !k->run) return -1;
    if (changed[k->function]) {                  /* loaded anew since it was changed */
        changed[k->function] = 0;
        settle();
    }
    /* what may wait for the next screen keeps running on the machine, and calls what is here; so do the
       interrupts' ends, whose time on the line counts */
    if (stays[k->function] || functions[k->function].flags & (FN_WAITS | FN_RTI)) return -1;
    Regs r = {c->a, c->x, c->y, c->p & HU_FC, c->p & HU_FZ, c->p & HU_FN, c->p & HU_FV, false};
    card_cycles = accesses = transfer_cycles = 0;
    k->run(&r);
    c->a = r.a;
    c->x = r.x;
    c->y = r.y;
    c->p = (u8)((c->p & (HU_FI | HU_FB)) | (r.c ? HU_FC : 0) | (r.z ? HU_FZ : 0) | (r.n ? HU_FN : 0) | (r.v ? HU_FV : 0));
    if (r.leave) c->s += 2;
    c->pc = hu_rts(c);
    if (!decomp_slows) return (int)card_cycles;
    const Function *f = &functions[k->function];
    return (int)(card_cycles + transfer_cycles + f->time + accesses * f->per_access / 16);
}
