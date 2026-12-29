/* The decompiled game as the program of the running machine.
 *
 * The console's program never ends. It waits, and the interrupts come in the middle of whatever it does: the picture's
 * end, in which the whole game runs, and the splits while a picture is drawn, in the midst of the game's work. So the C
 * has a stack of its own (runtime/util/coroutine.h). Where the original would have been busy for a time, or waited, the
 * C leaves it for the machine, which draws its next line; when the time is over, or an interrupt is due, the C goes on.
 *
 * How long the original was busy is known for each function by itself (config/time.tsv). One that never waits does its
 * work at once, with all that it calls, and then its time passes. The few that may wait, and the splits, take a little
 * for each time they go to memory, and it has passed before they say anything to the hardware: there it matters in
 * which line they do. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pce/state.h"
#include "port.h"
#include "objects.h"
#include "util/coroutine.h"
#include "system/system.h"


/* tools/lockstep.c --times: 16ths of a cycle for each time in those, and in a split; cycles for an interrupt, before its C
 * begins and after it */
enum { BETWEEN = 137, IN_A_SPLIT = 106, BLANK_COMES = 60, BLANK_GOES = 193, SPLIT_COMES = 48, SPLIT_GOES = 80 };

bool decomp_slows;
void (*decomp_took)(int function, long accesses, long transfers);
void (*decomp_takes_over)(Pce *p);
void (*decomp_frame)(Pce *p, bool starts);
void (*decomp_enters)(int function);

static Coroutine *stack;
static bool running;                 /* what runs is the C, not the machine or the host */
static bool waiting;                 /* the C only waits for an interrupt */
static uint64_t until;               /* the master clock when it has to leave its stack */
static int depth;                    /* the interrupts under way */
static uint32_t interrupts;          /* that there have been */

/* What is under way: an interrupt has its own. */
static struct {
    const Function *at_once;         /* the function that does its work at once. NULL: what is done now takes its time */
    int calls;                       /* under way in that */
    bool split;                      /* it is a split's interrupt */
} now;

/* ---- the clock ---- */

static void set_now(const Function *at_once)
{
    now.at_once = at_once;
    in_time = !at_once;
}

static void leave(void)
{
    running = false;
    coroutine_leave();
    running = true;
}

static void interrupt(void);

static void pass(long cycles)
{
    for (;;) {
        while (G->master >= until) leave();
        if (pce_interrupts_due(G)) {
            interrupt();
            continue;
        }
        if (cycles <= 0) return;
        long rest = (long)((until - G->master + 2) / 3);
        if (rest > cycles) rest = cycles;
        cycles -= rest;
        pce_time_passes(G, (int)rest * 3);
    }
}

static void count_anew(void) { card_cycles = accesses = transfer_cycles = objects_took = 0; }

/* what the original took for it, but for block transfers and the System Card */
static long time_of(const Function *f)
{
    long cycles = f->time + accesses * f->per_access / 16;
    return cycles > 0 ? cycles : 0;
}

/* (game.h) The time for what has been done since it was called last. */
void time_goes_on(void)
{
    long cycles = card_cycles;
    if (decomp_took && !now.at_once) decomp_took(now.split ? DECOMP_SPLIT : DECOMP_BETWEEN, accesses, transfer_cycles + card_cycles);
    if (now.split) cycles += transfer_cycles + accesses * IN_A_SPLIT / 16;
    else if (decomp_slows) cycles += transfer_cycles + objects_took + accesses * (now.at_once ? now.at_once->per_access : BETWEEN) / 16;
    count_anew();
    pass(cycles);
}

/* ---- the interrupts ---- */

enum { MAIN_LOOP = 0x4174 };             /* where the original waits for them, and nothing is under way */

/* (game.h: idle) */
static void wait_for_next(void)
{
    vdc_set_map_hook(NULL);          /* (an object that waits makes a new room, and what it draws from now on is that) */
    time_goes_on();
    if (depth == 0) G->cpu.pc = MAIN_LOOP;   /* (as a state shows the machine: to the CPU, too, it is one to go on from) */
    for (uint32_t before = interrupts; interrupts == before;) {
        waiting = true;
        while (G->master >= until) leave();
        waiting = false;
        if (pce_interrupts_due(G)) interrupt();
        else pce_time_passes(G, (int)(until - G->master));
    }
}

static void interrupt(void)
{
    enum { ITS_VIDEO = 2, ITS_TIMER = 4 };               /* own_interrupts: whose the game sees to itself, not the System Card */
    HuC6280 *c = &G->cpu;
    const u8 s = c->s, flags = c->p;
    const typeof(now) before = now;
    const long counts[] = {card_cycles, accesses, transfer_cycles, objects_took};
    bool (*const works)(u8, Regs *) = object_works;
    const bool timer = pce_interrupts_due(G) & HU_TIRQ, blank = !timer && G->vdc.status & VDC_ST_VD;
    const bool frame = blank && own_interrupts & ITS_VIDEO && game.busy == 0;

    depth++;
    interrupts++;
    G->irq_taken[timer ? 2 : 1]++;
    now.split = !timer && !blank;
    now.calls = 0;
    set_now(NULL);
    count_anew();
    c->s -= 3;
    irq_off();
    if (frame && decomp_frame) decomp_frame(G, true);
    if (now.split || decomp_slows) pass(now.split ? SPLIT_COMES : BLANK_COMES);
    if (own_interrupts & (timer ? ITS_TIMER : ITS_VIDEO)) {
        u16 at = PTR(ram[timer ? 0x0204 : 0x0202]);
        Regs r = {.a = c->a, .x = c->x, .y = c->y};
        if (place_at(at)) call_regs(at, r);
        else run_interrupt(at, r);
    } else if (timer) {
        hu_wr(&G->cpu, 0x1403, 0);
    } else {
        hu_rd(&G->cpu, 0x0000);
    }
    time_goes_on();
    if (now.split || decomp_slows) pass(now.split ? SPLIT_GOES : BLANK_GOES);
    if (frame && decomp_frame) decomp_frame(G, false);
    c->s = s;
    c->p = flags;
    now = before;
    set_now(before.at_once);
    object_works = works;
    card_cycles = counts[0];
    accesses = counts[1];
    transfer_cycles = counts[2];
    objects_took = counts[3];
    depth--;
}

/* ---- what is done at once ---- */

/* (port.h) what an object draws on the map */
bool (*decomp_object_draws)(int slot, int mx, int my, int wide, int high, uint16_t entry);

static bool draws(int cell, uint16_t entry)
{
    static const int WIDE[4] = {32, 64, 128, 128};
    int wide = WIDE[G->vdc.reg[9] >> 4 & 3], high = G->vdc.reg[9] & 0x40 ? 64 : 32;
    return cell < wide * high && decomp_object_draws(object_at_work, cell % wide, cell / wide, wide, high, entry);
}

/* The time of an object's work is known by its kind: this does what the original does at WORK, where it goes to the code
 * for that. False: there is something else there. */
static bool works_by_kind(u8 x, Regs *r)
{
    enum { WORK = 0xA313 };
    static const u8 START[] = {0xBD, 0x50, 0x27}, TABLE[] = {0x0A, 0xA8, 0xB9};          /* its kind; the table by it */
    const u8 *code = G->cpu.page_ptr[G->cpu.mpr[WORK >> 13]] + (WORK & 0x1FFF), *table = NULL;
    if (memcmp(code, START, sizeof START)) return false;
    for (int i = 3; i < 10 && !table; i++)
        if (!memcmp(code + i, TABLE, sizeof TABLE)) table = code + i + 3;
    if (!table) return false;
    u8 number = ram[0x0750 + x] - 1, y = (u8)(number << 1);
    u16 at = (u16)((table[0] | table[1] << 8) + y);
    ram[0] = hu_rd(&G->cpu, at);
    ram[1] = hu_rd(&G->cpu, (u16)(at + 1));
    const Place *k = place_at(ram[0] | ram[1] << 8);
    if (!k || !k->run) return false;
    const Function *loop = now.at_once, *f = &functions[k->function];
    long the_loops = accesses, transfers = transfer_cycles;
    set_now(f);
    accesses = 0;
    *r = (Regs){.a = ram[1], .x = x, .y = y, .c = number >> 7};
    k->run(r);
    objects_took += time_of(f);
    if (decomp_took) decomp_took(k->function, accesses, transfer_cycles - transfers);
    accesses = the_loops;
    set_now(loop);
    return true;
}

static bool is_loop(const Function *f) { return f->code == (void *)objects_all_work; }

/* The compiler has every function of the game call these two as it starts and ends (-finstrument-functions). */
#ifndef CHECK
static const Function *function_at(void *code)
{
    enum { ROOM = 1 << 14 };
    static const Function *known[ROOM];
    static bool made;
    #define FIRST_TRY(code) ((uintptr_t)(code) * 0x9E3779B97F4A7C15ull >> 50)
    if (!made) {
        made = true;
        for (int f = 0; f < n_functions; f++) {
            if (!functions[f].code) continue;
            size_t at = FIRST_TRY(functions[f].code);
            while (known[at] && known[at]->code != functions[f].code) at = (at + 1) % ROOM;
            if (!known[at]) known[at] = &functions[f];
        }
    }
    size_t at = FIRST_TRY(code);
    while (known[at] && known[at]->code != code) at = (at + 1) % ROOM;
    return known[at];
}

__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *code, void *from)
{
    if (!running) return;
    if (decomp_enters && function_at(code)) decomp_enters((int)(function_at(code) - functions));
    if (now.at_once) {
        now.calls++;
        return;
    }
    if (now.split) return;
    const Function *f = function_at(code);
    if (!f || f->flags & (FN_WAITS | FN_RTI) && !is_loop(f)) return;
    time_goes_on();
    set_now(f);
    if (is_loop(f)) {
        object_works = works_by_kind;
        if (decomp_object_draws) vdc_set_map_hook(draws);
    }
}

__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *code, void *from)
{
    if (!running || !now.at_once) return;
    if (now.calls != 0) {
        now.calls--;
        return;
    }
    const Function *f = now.at_once;
    if (decomp_took) decomp_took((int)(f - functions), accesses, is_loop(f) ? 0 : transfer_cycles);
    long cycles = card_cycles + (decomp_slows ? transfer_cycles + objects_took + time_of(f) : 0);
    if (is_loop(f)) {
        object_works = NULL;
        vdc_set_map_hook(NULL);
    }
    set_now(NULL);
    count_anew();
    pass(cycles);
}
#endif

void decomp_unknown(char *out, size_t n)
{
    size_t used = 0;
    snprintf(out, n, "none");
    for (const UnknownCode *u = unknown_code; u < unknown_code + UNKNOWN_KEPT && u->times != 0 && used < n; u++)
        used += snprintf(out + used, n - used, "%s%02X:%04X x%u", u == unknown_code ? "" : ", ", u->bank, u->at, u->times);
}

/* ---- for the machine (pce.h: PceProgram) ---- */

static bool from_the_start;

static void whole_game(void)
{
    running = true;
    count_anew();
    if (from_the_start) boot_program();
    for (;;) wait_for_next();
}

static void forget(void)
{
    coroutine_delete(stack);
    stack = NULL;
    waiting = in_time = false;
    depth = 0;
    now.split = false;
    now.calls = 0;
    now.at_once = NULL;
    object_works = NULL;
    would_wait = NULL;
    vdc_set_map_hook(NULL);
    places_changed();
}

/* The CPU is at the start of the program that the disc starts with. */
static bool at_the_start(Pce *p)
{
    enum { BOOT = 0x3000, BOOT_BYTES = 0x154 };
    if (p->cpu.pc != BOOT) return false;
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < BOOT_BYTES; i++) h = (h ^ hu_rd(&p->cpu, BOOT + i)) * 0x100000001B3ull;
    return h == 0xAF3A1ED1E42BB9E3ull;
}

/* The CPU is where the original waits. */
static bool in_main_loop(const Pce *p)
{
    static const u8 ITS_CODE[] = {0x4C, MAIN_LOOP & 0xFF, MAIN_LOOP >> 8};
    const u8 *page = p->page[p->cpu.mpr[MAIN_LOOP >> 13]];
    return p->cpu.pc == MAIN_LOOP && page && !memcmp(page + (MAIN_LOOP & 0x1FFF), ITS_CODE, sizeof ITS_CODE);
}

static bool run(Pce *p, uint64_t end)
{
    if (stack && p != G) forget();
    if (!stack) {
        from_the_start = at_the_start(p);
        if (!from_the_start && !in_main_loop(p)) return false;
        G = p;
        ram = p->wram;
        places_changed();
        would_wait = wait_for_next;
        set_now(NULL);
        stack = coroutine_new(whole_game);
        if (!stack) return false;
        if (from_the_start) pce_state_keep(p);           /* (a state from before the game waits for the first time starts it) */
        else {
            if (decomp_takes_over) decomp_takes_over(p);
            if (decomp_frame) decomp_frame(p, false);        /* (the CPU has done that one) */
        }
    }
    if (p->master >= end) return true;
    until = end;
    if (waiting && !pce_interrupts_due(p)) pce_time_passes(p, (int)(end - p->master));
    else coroutine_enter(stack);
    return true;
}

static bool rests(void) { return stack && waiting && depth == 0; }

const PceProgram decomp_program = {run, MAIN_LOOP, rests, forget};
