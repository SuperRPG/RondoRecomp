/* The decompiled code in the place of the original's, where the running machine comes to it. */
#include "port.h"

int decomp_call(Pce *p)
{
    HuC6280 *c = &p->cpu;
    if (c->p & (HU_FT | HU_FD) || c->pc >= 0xE000) return -1;
    G = p;
    ram = p->wram;
    const Place *k = place_at(c->pc);
    /* what may wait for the next screen keeps running on the machine, and calls what is here; so do the
       interrupts' ends, whose time on the line counts */
    if (!k || !k->run || functions[k->function].flags & (FN_WAITS | FN_RTI)) return -1;
    Regs r = {c->a, c->x, c->y, c->p & HU_FC, c->p & HU_FZ, c->p & HU_FN, c->p & HU_FV, false};
    card_cycles = 0;
    k->run(&r);
    c->a = r.a;
    c->x = r.x;
    c->y = r.y;
    c->p = (u8)((c->p & (HU_FI | HU_FB)) | (r.c ? HU_FC : 0) | (r.z ? HU_FZ : 0) | (r.n ? HU_FN : 0) | (r.v ? HU_FV : 0));
    if (r.leave) c->s += 2;
    c->pc = hu_rts(c);
    return (int)card_cycles;
}
