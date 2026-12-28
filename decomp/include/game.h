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

/* the pointer kept in two bytes of work RAM, the first of them given */
#define PTR(lo) ((u16)((&(lo))[0] | (&(lo))[1] << 8))

static inline u8 rd(u16 a) { return hu_rd(&G->cpu, a); }
static inline void wr(u16 a, u8 v) { hu_wr(&G->cpu, a, v); }
static inline u8 io_rd(u16 a) { return hu_rd(&G->cpu, a); }
static inline void io_wr(u16 a, u8 v) { hu_wr(&G->cpu, a, v); }
static inline void io_read(u16 a) { (void)hu_rd(&G->cpu, a); }      /* read for its effect */
static inline u8 bank_at(int window) { return G->cpu.mpr[window]; }
static inline void set_bank(int window, u8 bank) { G->cpu.mpr[window] = G->cpu.mpr_buffer = bank; }
static inline void irq_off(void) { G->cpu.p |= HU_FLAG_I; }
static inline void irq_on(void) { G->cpu.p &= (u8)~HU_FLAG_I; }
static inline void cpu_slow(void) { G->cpu.high_speed = false; }

/* decimal arithmetic, and the overflow flag */
u8 bcd_add(u8 a, u8 b, bool c);
bool bcd_add_carry(u8 a, u8 b, bool c);
u8 bcd_sub(u8 a, u8 b, bool c);
bool bcd_sub_carry(u8 a, u8 b, bool c);
static inline bool add_overflow(u8 a, u8 b, u8 r) { return (~(a ^ b) & (a ^ r) & 0x80) != 0; }
static inline bool sub_overflow(u8 a, u8 b, u8 r) { return ((a ^ b) & (a ^ r) & 0x80) != 0; }

/* block transfers: both rising; into one port; into a pair of ports; from a pair of bytes */
void tii(u16 from, u16 to, u16 n);
void tin(u16 from, u16 to, u16 n);
void tia(u16 from, u16 to, u16 n);
void tai(u16 from, u16 to, u16 n);

/* the function that starts at an address with the banks as they are now */
void push(u8 v);                      /* on the game's own stack */
u8 pull(void);
void idle(void);                     /* until an interrupt has run */
Regs run_interrupt(u16 at, Regs r);
Regs run_the_rest(u16 at, Regs r, int below, bool interrupt);     /* one that pulls what is pushed now */
extern long original_steps, original_limit;
extern int idles, idles_enough;
Regs call_regs(u16 at, Regs r);
/* the original code there, on the interpreter */
Regs run_original(u16 at, Regs r);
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
/* takes, gives, kept: registers, bits a x y c z n v. flags: 1 it ends an interrupt. below: how many bytes
   it pulls that those before it pushed */
typedef struct { const char *name; u8 takes, gives, kept, flags, below; void *code; int calls; } Function;
/* FN_WAITS: it may wait for the next screen (idle). FN_START, FN_INSIDE: decomp/config/watched.tsv */
enum { FN_RTI = 1, FN_IN_C = 2, FN_WAITS = 4, FN_START = 8, FN_INSIDE = 16 };
extern const Span spans[];
extern const Place places[];
extern const int n_places, n_functions;
extern const Function functions[];
extern const u16 calls[];            /* from functions[f].calls to the next function's: those it calls by name */
bool is_place(u16 pc, uint64_t hash);
extern const u8 *stays;              /* by function: not to be run in C now (port.c); NULL: none */
const Place *place_at(u16 pc);       /* NULL: no function known there */
void places_changed(void);           /* code came in without wr(): look again */
