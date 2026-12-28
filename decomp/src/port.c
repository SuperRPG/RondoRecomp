/* The decompiled code in the place of the original's, where the running machine comes to it. */
#include "port.h"
#include "game.h"
#include "objects.h"
#include "recomp/recomp.h"

#include <setjmp.h>
#include <stddef.h>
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
void (*decomp_took)(int function, long accesses, long transfers);

/* in play, or GAME OVER is shown over the level as it was left */
static bool in_play(void) { return ram[0x30] == 5 || (ram[0x30] == 7 && ram[0x31] >= 1 && ram[0x31] <= 3); }

/* ---- the objects' loop ----
 *
 * What some objects do may wait for the next screen: they turn it off, to load. The loop over them (objects/update.c) is
 * run in C all the same, and so is their work, for that is rare. When one does get to a wait, the machine is put back
 * to how it was before that object's work and does it itself; then the C goes on with the next object. */
enum { LOOP = 0xA000, WORK = 0xA313, BACK = 0xA115, NONE = 0xFF };       /* the original's: the loop, one's work, after it */
static jmp_buf waited;
static u8 left_to_machine;

/* the machine before the work of an object that may wait, without the picture (the biggest part, and not the code's) */
enum { PICTURE = offsetof(Pce, vdc.fb), PAST_PICTURE = offsetof(Pce, vdc.fb_w), DISC = offsetof(Pce, disc), PAST_DISC = offsetof(Pce, page) };
static struct { u8 *machine, slot; long accesses, took, card, transfer; } before = {.slot = NONE};

static void copy(u8 *to, const u8 *from)
{
    memcpy(to, from, PICTURE);
    memcpy(to + PAST_PICTURE, from + PAST_PICTURE, DISC - PAST_PICTURE);
    memcpy(to + PAST_DISC, from + PAST_DISC, sizeof(Pce) - PAST_DISC);
}

static void keep(u8 slot)
{
    if (!before.machine) before.machine = malloc(sizeof(Pce));
    copy(before.machine, (const u8 *)G);
    before.slot = slot;
    before.accesses = accesses;
    before.took = objects_took;
    before.card = card_cycles;
    before.transfer = transfer_cycles;
}

static void put_back(void)
{
    copy((u8 *)G, before.machine);
    accesses = before.accesses;
    objects_took = before.took;
    card_cycles = before.card;
    transfer_cycles = before.transfer;
    places_changed();
    recomp_invalidate();
}

static void give_up(void) { longjmp(waited, 1); }

/* what the original took for it, but for block transfers and the System Card */
static long time_of(const Function *f)
{
    long cycles = f->time + accesses * f->per_access / 16;
    return cycles > 0 ? cycles : 0;
}

/* What the original does at WORK: goes to the code for the object's kind. False: that is for the machine to do. */
static bool works_in_c(u8 x, Regs *r)
{
    static const u8 START[] = {0xBD, 0x50, 0x27}, TABLE[] = {0x0A, 0xA8, 0xB9};          /* its kind; the table by it */
    const u8 *code = G->cpu.page_ptr[G->cpu.mpr[WORK >> 13]] + (WORK & 0x1FFF), *table = NULL;
    if (x == left_to_machine || memcmp(code, START, sizeof START)) return false;
    for (int i = 3; i < 10 && !table; i++)
        if (!memcmp(code + i, TABLE, sizeof TABLE)) table = code + i + 3;
    if (!table) return false;
    u8 number = ram[0x0750 + x] - 1, y = (u8)(number << 1);
    u16 at = (u16)((table[0] | table[1] << 8) + y);
    ram[0] = hu_rd(&G->cpu, at);
    ram[1] = hu_rd(&G->cpu, (u16)(at + 1));
    const Place *k = place_at(ram[0] | ram[1] << 8);
    if (!k || !k->run || stays[k->function] || functions[k->function].flags & FN_RTI) return false;
    const Function *f = &functions[k->function];
    if (f->below) return false;                  /* (it ends the loop too) */
    if (f->flags & FN_WAITS && before.slot == NONE) keep(x);
    long until_now = accesses, transfers = transfer_cycles;
    accesses = 0;
    *r = (Regs){.a = ram[1], .x = x, .y = y, .c = number >> 7};
    k->run(r);
    objects_took += time_of(f);
    if (decomp_took) decomp_took(k->function, accesses, transfer_cycles - transfers);
    accesses = until_now;
    return true;
}

/* (port.h) what an object draws on the map */
bool (*decomp_object_draws)(int slot, int mx, int my, int wide, int high, uint16_t entry);

static bool draws(int cell, uint16_t entry)
{
    static const int WIDE[4] = {32, 64, 128, 128};
    int wide = WIDE[G->vdc.reg[9] >> 4 & 3], high = G->vdc.reg[9] & 0x40 ? 64 : 32;
    return cell < wide * high && decomp_object_draws(object_at_work, cell % wide, cell / wide, wide, high, entry);
}

/* The loop from slot x on, after the one whose work the machine has done; or from the first, as it is called. */
static int run_objects(Pce *p, u8 x, bool called)
{
    static u8 from;
    static bool moved;
    HuC6280 *c = &p->cpu;
    from = x;
    moved = false;
    left_to_machine = before.slot = NONE;
    card_cycles = accesses = transfer_cycles = objects_took = 0;
    object_works = works_in_c;
    would_wait = give_up;
    if (decomp_object_draws) vdc_set_map_hook(draws);
    if (setjmp(waited)) {
        put_back();
        from = before.slot;
        moved = true;
        left_to_machine = object_at_work;
    }
    x = objects_from(from, moved);
    object_works = NULL;
    would_wait = NULL;
    vdc_set_map_hook(NULL);
    if (called) push(c->x);
    if (x == OBJECTS_END) {
        c->x = pull();
        c->pc = hu_rts(c);
    } else {
        c->x = x;
        hu_push_return(c, BACK - 1);
        c->pc = WORK;
    }
    const Function *f = &functions[place_at(LOOP)->function];
    if (decomp_took && called && !moved) decomp_took((int)(f - functions), accesses, 0);
    return (int)(card_cycles + (decomp_slows ? transfer_cycles + objects_took + time_of(f) : 0));
}

static bool is_loop(const Place *k)
{
    return k && functions[k->function].code == (void *)objects_all_work && !changed[k->function];
}

int decomp_call(Pce *p)
{
    HuC6280 *c = &p->cpu;
    if (c->p & (HU_FT | HU_FD) || c->pc >= 0xE000) return -1;
    if (!stays) start();
    G = p;
    ram = p->wram;
    if (decomp_in_play_only && !in_play()) return -1;
    if (c->pc == BACK && is_loop(place_at(LOOP))) return run_objects(p, (u8)(c->x + 1), false);
    const Place *k = place_at(c->pc);
    if (!k || !k->run) return -1;
    if (is_loop(k)) return run_objects(p, OBJECTS_START, true);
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
    if (decomp_took) decomp_took(k->function, accesses, transfer_cycles);
    if (!decomp_slows) return (int)card_cycles;
    const Function *f = &functions[k->function];
    return (int)(card_cycles + transfer_cycles + time_of(f));
}
