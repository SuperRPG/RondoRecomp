/* What the decompiled code is written in: the console's memory and hardware.
 *
 * Work RAM is `ram`. Everything the disc loads (code and tables, $4000-$DFFF) is read through the banks
 * mapped at the time, with rd(). Hardware registers are at $0000-$1FFF. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cpu/huc6280_ops.h"
#include "pce/pce.h"

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;

/* leave: the function called has returned for its caller too */
typedef struct { u8 a, x, y; bool c, z, n, v, leave; } Regs;

extern Pce *G;                       /* the machine */
extern u8 *ram;                      /* its work RAM ($2000) */
#define zp ram

/* what a call leaves in a register nobody means to read. check.c runs everything with several */
#ifdef CHECK
u8 left(const char *function, const char *r);
#define LEFTOVER(r) left(__func__, #r)
#else
#define LEFTOVER(r) 0
#endif

/* a few instructions at most: not a function of the game (port.c is told of those as they start and end) */
#define QUICK static inline __attribute__((no_instrument_function))

/* a word kept in two bytes of work RAM, the first of them given: a pointer mostly */
#define PTR(lo) ((u16)((&(lo))[0] | (&(lo))[1] << 8))
#define SET16(lo, value) set16(&(lo), value)
QUICK void set16(u8 *at, u16 value)
{
    at[0] = value;
    at[1] = value >> 8;
}

/* The time the original's code took is reckoned from how often the C goes to memory (port.c, config/time.tsv). */
extern long accesses, transfer_cycles;
QUICK void takes(int cycles) { transfer_cycles += cycles; }          /* more than its accesses say (config/time.tsv) */
typedef struct { long accesses, cycles; } Spent;
QUICK Spent spent_so_far(void) { return (Spent){accesses, transfer_cycles}; }
QUICK void takes_no_more_than(Spent s) { accesses = s.accesses; transfer_cycles = s.cycles; }
QUICK u8 *at_ram(int at) { accesses++; return ram + at; }      /* what obj.kind[HERO] and obj.kind are */
QUICK u8 rd(u16 a) { accesses++; return hu_rd(&G->cpu, a); }
QUICK void wr(u16 a, u8 v) { accesses++; hu_wr(&G->cpu, a, v); }
QUICK u16 rd16(u16 a) { return rd(a) | rd(a + 1) << 8; }
QUICK u16 rd16_high_first(u16 a) { return rd(a) << 8 | rd(a + 1); }
/* (in the port that time passes: port.c) */
extern bool in_time;
void time_goes_on(void);
QUICK u8 io_rd(u16 a)
{
    accesses++;
    if (in_time) time_goes_on();
    return hu_rd(&G->cpu, a);
}
QUICK void io_wr(u16 a, u8 v)
{
    accesses++;
    if (in_time) time_goes_on();
    hu_wr(&G->cpu, a, v);
}
QUICK void io_read(u16 a) { (void)io_rd(a); }      /* read for its effect */
QUICK u8 bank_at(int window) { return G->cpu.mpr[window]; }
QUICK void set_bank(int window, u8 bank) { G->cpu.mpr[window] = G->cpu.mpr_buffer = bank; }
QUICK void irq_off(void) { G->cpu.p |= HU_FLAG_I; }
QUICK void irq_on(void) { G->cpu.p &= (u8)~HU_FLAG_I; }
QUICK void cpu_slow(void) { G->cpu.high_speed = false; }

/* decimal arithmetic, and the overflow flag */
u8 bcd_add(u8 a, u8 b, bool c);
bool bcd_add_carry(u8 a, u8 b, bool c);
u8 bcd_sub(u8 a, u8 b, bool c);
bool bcd_sub_carry(u8 a, u8 b, bool c);
QUICK bool add_overflow(u8 a, u8 b, u8 r) { return (~(a ^ b) & (a ^ r) & 0x80) != 0; }
QUICK bool sub_overflow(u8 a, u8 b, u8 r) { return ((a ^ b) & (a ^ r) & 0x80) != 0; }

/* block transfers: both rising; into one port; into a pair of ports; from a pair of bytes */
void tii(u16 from, u16 to, u16 n);
void tin(u16 from, u16 to, u16 n);
void tia(u16 from, u16 to, u16 n);
void tai(u16 from, u16 to, u16 n);

/* the function that starts at an address with the banks as they are now */
void push(u8 v);                      /* on the game's own stack */
u8 pull(void);
void idle(void);                     /* until an interrupt has run */
extern void (*would_wait)(void);     /* the port's (port.c), where the machine runs meanwhile: called instead */
Regs run_interrupt(u16 at, Regs r);
Regs run_the_rest(u16 at, Regs r, int below, bool interrupt);     /* one that pulls what is pushed now */
extern long original_steps, original_limit;
extern int idles, idles_enough;
Regs call_regs(u16 at, Regs r);
/* the original code there, on the interpreter */
Regs run_original(u16 at, Regs r);
/* Where it has been called: code that no function here is */
typedef struct { u8 bank; u16 at; unsigned times; } UnknownCode;
enum { UNKNOWN_KEPT = 16 };
extern UnknownCode unknown_code[UNKNOWN_KEPT];
/* a table of routines or other addresses: the n-th; and one to go to, which the original does through $2000 */
QUICK u16 nth(u16 table, u8 n) { return rd16(table + (u8)(n << 1)); }
QUICK u16 go(u16 at)
{
    set16(at_ram(0), at);
    return at;
}
/* a System Card call */
Regs card(int n, Regs r);
extern long card_cycles;             /* the time those took, added up */

/* ---- which function is where: written by lift.py --write ---- */
typedef struct { u16 off, len; } Span;
typedef struct {
    u16 pc, spans, n_spans, function;
    u8 bank;
    uint64_t hash;                   /* of the code in those spans, counted from pc */
    void (*run)(Regs *r);            /* NULL: not in C */
} Place;
/* own: scratch bytes it may leave as it likes, bits $2000-$2017 and $26FF-$2704: nobody reads them after it (tools/scratch.py).
 * takes, gives, kept: registers, bits a x y c z n v. flags: 1 it ends an interrupt. below: how many bytes
   it pulls that those before it pushed */
typedef struct { const char *name; u8 takes, gives, kept, flags, below; void *code; int calls; int time; u16 per_access; uint32_t own; } Function;
/* time: in cycles, what the original took for a call (less than 0: with few accesses it is that much less); per_access: and for each time it went to memory, in 16ths (config/time.tsv).
   FN_WAITS: it may wait for the next screen (idle). */
enum { FN_RTI = 1, FN_IN_C = 2, FN_WAITS = 4 };
extern const Span spans[];
extern const Place places[];
extern const int n_places, n_functions;
extern const Function functions[];
extern const u16 calls[];            /* from functions[f].calls to the next function's: those it calls by name */
bool is_place(u16 pc, uint64_t hash);
const Place *place_at(u16 pc);       /* NULL: no function known there */
void places_changed(void);           /* code came in without wr(): look again */
