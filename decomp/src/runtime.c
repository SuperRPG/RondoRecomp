/* What game.h promises. */
#include "game.h"

#include "pce/pce.h"

Pce *G;
u8 *ram;

static u8 bcd(int kind, u8 a, u8 b, bool c, bool *carry)
{
    HuC6280 t = {.p = (u8)(HU_FD | (c ? HU_FC : 0))};
    int extra = 0;
    u8 r = kind ? hu_sbc_val(&t, a, b, &extra) : hu_adc_val(&t, a, b, &extra);
    *carry = t.p & HU_FC;
    return r;
}

u8 bcd_add(u8 a, u8 b, bool c) { bool k; return bcd(0, a, b, c, &k); }
bool bcd_add_carry(u8 a, u8 b, bool c) { bool k; bcd(0, a, b, c, &k); return k; }
u8 bcd_sub(u8 a, u8 b, bool c) { bool k; return bcd(1, a, b, c, &k); }
bool bcd_sub_carry(u8 a, u8 b, bool c) { bool k; bcd(1, a, b, c, &k); return k; }

long accesses, transfer_cycles;
bool in_time;
static void transferred(u16 n)
{
    long bytes = n ? n : 0x10000;
    accesses -= 2 * bytes;
    transfer_cycles += 17 + 6 * bytes;
}
void tii(u16 from, u16 to, u16 n) { u16 k = n; do wr(to++, rd(from++)); while (--k); transferred(n); }
void tin(u16 from, u16 to, u16 n) { u16 k = n; do wr(to, rd(from++)); while (--k); transferred(n); }
void tia(u16 from, u16 to, u16 n) { u16 k = 0, m = n; do wr((u16)(to + (k++ & 1)), rd(from++)); while (--m); transferred(n); }
void tai(u16 from, u16 to, u16 n) { u16 k = 0, m = n; do wr(to++, rd((u16)(from + (k++ & 1)))); while (--m); transferred(n); }

/* ---- which function is where ------------------------------------------------------------ */

static struct { uint32_t version, gen; int16_t place; u8 bank; } found[0x10000];
static uint32_t version = 1;
static int first_at[0x10001];

void places_changed(void) { version++; }

static uint64_t hash_code(const Place *k)                  /* (takes the game no time: not by rd(), which counts) */
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (int s = 0; s < k->n_spans; s++) {
        const Span *q = &spans[k->spans + s];
        for (int i = 0; i < q->len; i++) h = (h ^ hu_rd(&G->cpu, (u16)(k->pc + q->off + i))) * 0x100000001B3ull;
    }
    return h;
}

const Place *place_at(u16 pc)
{
    if (!first_at[0x10000]) {                             /* places[] is in the order of their addresses */
        int i = 0;
        for (int a = 0; a <= 0x10000; a++) {
            while (i < n_places && places[i].pc < a) i++;
            first_at[a] = i;
        }
    }
    u8 bank = G->cpu.mpr[pc >> 13];
    uint32_t gen = G->cpu.page_gen[bank];
    if (found[pc].version != version || found[pc].bank != bank || found[pc].gen != gen) {
        int i = first_at[pc];
        while (i < first_at[pc + 1] && hash_code(&places[i]) != places[i].hash) i++;
        found[pc].place = (int16_t)(i < first_at[pc + 1] ? i : -1);
        found[pc].version = version;
        found[pc].bank = bank;
        found[pc].gen = gen;
    }
    return found[pc].place < 0 ? NULL : &places[found[pc].place];
}

bool is_place(u16 pc, uint64_t hash)
{
    const Place *k = place_at(pc);
    return k && k->hash == hash;
}

Regs call_regs(u16 at, Regs r)
{
    if (at >= 0xE000) return card((at - 0xE000) / 3, r);
    const Place *k = place_at(at);
    if (!k || !k->run) return run_original(at, r);
    k->run(&r);
    return r;
}

/* ---- the original code -------------------------------------------------------------------- */

enum { DONE = 0xFF40, DONE_TWICE = 0xFF50, DONE_INTERRUPT = 0xFF60 };      /* in the System Card's bank, never run */
long original_limit = 20000000;      /* instructions before giving up */
long original_steps;                 /* since check.c set it to 0 */
int idles, idles_enough;             /* waits since then; and after how many check.c wants to look */
void (*original_stuck)(void);
void (*original_step)(void);         /* for check.c: before each instruction */

static void put(const Regs *r)
{
    HuC6280 *c = &G->cpu;
    c->a = r->a;
    c->x = r->x;
    c->y = r->y;
    c->p = (u8)((c->p & (HU_FI | HU_FB | HU_FD)) | (r->c ? HU_FC : 0) | (r->z ? HU_FZ : 0) | (r->n ? HU_FN : 0) | (r->v ? HU_FV : 0));
}

static Regs get(void)
{
    const HuC6280 *c = &G->cpu;
    return (Regs){c->a, c->x, c->y, c->p & HU_FC, c->p & HU_FZ, c->p & HU_FN, c->p & HU_FV, false};
}

void push(u8 v) { ram[0x100 + G->cpu.s--] = v; }
u8 pull(void) { return ram[0x100 + ++G->cpu.s]; }

long card_cycles;

Regs card(int n, Regs r)
{
    put(&r);
    card_cycles += bios_hle_call(G, n);
    return get();
}

static void run_until(u16 done)
{
    HuC6280 *c = &G->cpu;
    while (!((c->pc == done || c->pc == DONE_TWICE) && c->mpr[7] == 0)) {
        if (++original_steps > original_limit) {
            if (original_stuck) original_stuck();
            original_steps = 0;
            return;
        }
        if (c->pc >= 0xE000 && c->pc < 0xE000 + 3 * PCE_BIOS_ENTRIES && c->mpr[7] == 0 && (c->pc - 0xE000) % 3 == 0) {
            bios_hle_call(G, (c->pc - 0xE000) / 3);
            c->pc = hu_rts(c);
            continue;
        }
        c->irq_pending = 0;
        if (original_step) original_step();
        u16 was = c->pc;
        hu_step(c);
        pce_cpu_steps++;
        if (c->pc == was) idle();
    }
}

void (*would_wait)(void);
UnknownCode unknown_code[UNKNOWN_KEPT];
static void note_unknown(u16 at)
{
    UnknownCode *u = unknown_code, *end = u + UNKNOWN_KEPT;
    u8 bank = G->cpu.mpr[at >> 13];
    while (u < end && u->times != 0 && !(u->bank == bank && u->at == at)) u++;
    if (u == end) return;
    u->bank = bank;
    u->at = at;
    u->times++;
}

/* an interrupt's code at `at`, which ends in RTI */
Regs run_interrupt(u16 at, Regs r)
{
    if (would_wait) note_unknown(at);
    HuC6280 *c = &G->cpu;
    u8 s = c->s, p = c->p;
    u16 pc = c->pc;
    put(&r);
    ram[0x100 + c->s--] = DONE_INTERRUPT >> 8;
    ram[0x100 + c->s--] = DONE_INTERRUPT & 255;
    ram[0x100 + c->s--] = c->p;
    c->pc = at;
    c->p |= HU_FI;
    run_until(DONE_INTERRUPT);
    r = get();
    c->pc = pc;
    c->s = s;
    c->p = p;
    return r;
}

Regs run_the_rest(u16 at, Regs r, int below, bool interrupt)
{
    HuC6280 *c = &G->cpu;
    u8 s = c->s, p = c->p;
    u16 pc = c->pc;
    put(&r);
    u8 *back = ram + 0x100 + (u8)(c->s + below + 1);     /* where it returns to */
    if (interrupt) {
        back[1] = DONE_INTERRUPT & 255;
        back[2] = DONE_INTERRUPT >> 8;
    } else {
        back[0] = (DONE_INTERRUPT - 1) & 255;
        back[1] = (DONE_INTERRUPT - 1) >> 8;
    }
    c->pc = at;
    run_until(DONE_INTERRUPT);
    r = get();
    c->pc = pc;
    c->s = s;
    c->p = p;
    return r;
}

/* Where the game waits for an interrupt to change something. Here that is always the screen's end. */
void idle(void)
{
    enum { VBLANK = 0x4177, AT_THE_END = 0x20 };
    if (would_wait) {
        would_wait();
        return;
    }
    HuC6280 *c = &G->cpu;
    Regs r = get();
    if ((++idles == idles_enough || idles > 400 || ++original_steps > original_limit) && original_stuck) original_stuck();
    G->vdc.status |= AT_THE_END;
    u8 p = c->p;
    r = run_interrupt(VBLANK, r);
    put(&r);
    c->p = p;
}

Regs run_original(u16 at, Regs r)
{
    note_unknown(at);
    HuC6280 *c = &G->cpu;
    u8 s = c->s;
    uint16_t pc = c->pc;
    put(&r);
    hu_push_return(c, DONE_TWICE - 1);
    hu_push_return(c, DONE - 1);
    c->pc = at;
    run_until(DONE);
    r = get();
    r.leave = c->pc == DONE_TWICE;
    c->pc = pc;
    c->s = s;
    return r;
}
