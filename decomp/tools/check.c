/* Runs each function both ways, the original code on the interpreter and its C, from the same machine
 * states, and compares all they leave behind.
 *
 *   check <game.cue> <trace part>  [first state] [only this function, or ""] [enough states a function] [functions to leave out]
 *
 * The states are those trace.c kept at functions' entries. Registers a function doesn't take are given
 * random numbers in the original, and LEFTOVER is another one, so a function that does depend on them
 * shows. Compared: work RAM (not the dead stack), all other RAM, banks, video, palette, sound, disc and
 * timers, the registers the function gives, and those it is said to keep.
 *
 * Prints a line a function: name, states tried, failed, not finished (it waits for an interrupt), and
 * the first difference. A hang or a crash in the C ends the program with 3 after "HANG function state". */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "game.h"
#include "pce/state.h"
#include "recomp/recomp.h"

typedef struct { uint16_t pc; uint8_t bank, len, b[7], n_mpr; uint32_t image, called; uint8_t takes, gives, entered, changed;
                 uint64_t count; uint16_t mpr[6]; } Insn;
enum { CHUNK = 1024 };

typedef uint32_t u32;
static u8 leftover;

/* Every register a function left behind by a call was used from (LEFTOVER in the C), in this run. The one
   numbered `flip` holds something else, to see whether it matters. */
static struct Left { const char *function, *r; bool matters; } lefts[4096];
static bool used_now[4096];
static int n_lefts, flip = -1;
static struct { const char *function; int r; } changes[4096];
static int n_changes;

u8 left(const char *function, const char *r)
{
    int i = 0;
    while (i < n_lefts && (lefts[i].function != function || strcmp(lefts[i].r, r))) i++;
    if (i == n_lefts) {
        if (n_lefts == 4096) return leftover;
        lefts[n_lefts++] = (struct Left){function, r, false};
    }
    used_now[i] = true;
    return i == flip ? 0 : leftover;
}
extern void (*original_stuck)(void);
static jmp_buf stuck;
static void on_stuck(void) { longjmp(stuck, 1); }

/* what a run leaves */
typedef struct {
    u8 wram[0x2000], cdram[0x10000], superram[0x30000], adpcm[0x10000], bram[0x2000];
    uint16_t vram[0x8000], satb[256], reg[32], pal[512];
    u8 mpr[8];
    uint32_t small[40];
    Sound snd;
    Regs r;
} Result;

static void keep(Result *q, Regs r)
{
    memset(q->small, 0, sizeof q->small);
    memcpy(q->wram, G->wram, sizeof q->wram);
    memcpy(q->cdram, G->cdram, sizeof q->cdram);
    memcpy(q->superram, G->superram, sizeof q->superram);
    memcpy(q->adpcm, G->adpcm, sizeof q->adpcm);
    memcpy(q->bram, G->bram, sizeof q->bram);
    memcpy(q->vram, G->vdc.vram, sizeof q->vram);
    memcpy(q->satb, G->vdc.satb, sizeof q->satb);
    memcpy(q->reg, G->vdc.reg, sizeof q->reg);
    memcpy(q->pal, G->vce.pal, sizeof q->pal);
    memcpy(q->mpr, G->cpu.mpr, 8);
    q->snd = G->snd;
    q->snd.ram = NULL;                   /* the rest of these belong to the host */
    q->snd.disc = NULL;
    memset(q->snd.ring, 0, sizeof q->snd.ring);
    q->snd.head = q->snd.count = 0;
    q->snd.psg_writes = q->snd.psg_samples = q->snd.adpcm_samples = 0;
    q->snd.lfo_used = false;
    uint32_t v[] = {G->vdc.ar, G->vdc.status, G->vdc.read_latch, G->vdc.irq, G->vdc.satb_pending, G->vce.addr, G->vce.ctrl, G->io_buffer, G->irq_disable,
                    G->timer_irq, G->timer_on, G->timer_reload, G->timer_count, G->joy_sel, G->joy_clr, (uint32_t)G->cd_base[0], (uint32_t)G->cd_base[1],
                    G->mwr_shadow, G->cdda.playing, G->cdda.repeat, (uint32_t)G->cdda.start_lba, (uint32_t)G->cdda.end_lba, (uint32_t)G->cdda.pos,
                    (uint32_t)G->cdda.volume, (uint32_t)G->cdda.fade, G->ad_last_start, G->ad_last_len, G->ad_last_rate, G->cpu.high_speed, G->cpu.p & HU_FLAG_I};
    memcpy(q->small, v, sizeof v);
    q->r = r;
}

static Result A, B;
static char why[200];
static const char *const REG[] = {"a", "x", "y", "c", "z", "n", "v"};

static u8 reg(const Regs *r, int k)
{
    const u8 v[] = {r->a, r->x, r->y, r->c, r->z, r->n, r->v};
    return v[k];
}

static u8 loose;                         /* registers given that only hold a leftover */
static u8 differs;                       /* the first register that is wrong, + 1 */
static bool same(const Function *f, u8 s)
{
    differs = 0;
    for (int i = 0; i < 0x2000; i++)
        if (A.wram[i] != B.wram[i] && !(i >= 0x100 && i <= 0x100 + s)) {
            snprintf(why, sizeof why, "$%04X is %02X, not %02X", 0x2000 + i, B.wram[i], A.wram[i]);
            return false;
        }
#define SAME(what, name) if (memcmp(A.what, B.what, sizeof A.what)) { \
        int i = 0; while (((u8 *)A.what)[i] == ((u8 *)B.what)[i]) i++; \
        snprintf(why, sizeof why, name " differs at %X", i); return false; }
    /* 6B:9DF4 keeps the address of the table after its call in its own code */
    static const u8 table_jump[] = {0x0A, 0x1A, 0xAA, 0x68, 0x8D, 0x00, 0x9E, 0x68, 0x8D, 0x01, 0x9E, 0x7C};
    enum { AT = (0x6B - 0x68) * 0x2000 + 0x1DF4 };
    if (!memcmp(A.superram + AT, table_jump, sizeof table_jump)) memcpy(B.superram + AT + 12, A.superram + AT + 12, 2);
    SAME(mpr, "bank") SAME(superram, "super RAM") SAME(cdram, "CD RAM") SAME(vram, "video RAM") SAME(satb, "sprite table") SAME(reg, "video register")
    SAME(pal, "palette") SAME(small, "small state") SAME(adpcm, "sample RAM") SAME(bram, "backup RAM")
    for (size_t i = 0; i < sizeof A.snd; i++)
        if (((u8 *)&A.snd)[i] != ((u8 *)&B.snd)[i]) { snprintf(why, sizeof why, "sound differs at %X", (unsigned)i); return false; }
    if (A.r.leave != B.r.leave) { snprintf(why, sizeof why, A.r.leave ? "returns once, not twice" : "returns twice, not once"); return false; }
    for (int k = 0; k < 7; k++)
        if ((f->gives & ~loose) >> k & 1 && reg(&A.r, k) != reg(&B.r, k)) {
            differs = (u8)(k + 1);
            snprintf(why, sizeof why, "%s is %02X, not %02X", REG[k], reg(&B.r, k), reg(&A.r, k));
            return false;
        }
    return true;
}

static u32 total(const Result *q)
{
    u32 h = 2166136261u;
    for (int i = 0; i < 0x2000; i++) if (i < 0x100 || i >= 0x200) h = (h ^ q->wram[i]) * 16777619u;
    for (size_t i = 0; i < sizeof q->vram / 2; i++) h = (h ^ q->vram[i]) * 16777619u;
    for (int i = 0; i < 512; i++) h = (h ^ q->pal[i]) * 16777619u;
    for (int i = 0; i < 8; i++) h = (h ^ q->mpr[i]) * 16777619u;
    return h;
}

static uint32_t rnd = 0x9E3779B9;
static uint32_t rand32(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return rnd; }

static unsigned (*tally)[3], unknown;
static char (*note)[160];
static void report(void)
{
    for (int i = 0; i < n_functions; i++)
        if (tally[i][0]) printf("%s\t%u\t%u\t%u\t%s\n", functions[i].name, tally[i][0], tally[i][1], tally[i][2], note[i]);
    printf("states at no known function\t%u\n", unknown);
    for (int i = 0; i < n_changes; i++) printf("CHANGES\t%s\t%s\n", changes[i].function, REG[changes[i].r]);
    for (int i = 0; i < n_lefts; i++) {
        if (!lefts[i].matters) continue;
        if (!strncmp(lefts[i].function, "g_", 2)) printf("GIVES\t%s\t%s\n", functions[atoi(lefts[i].function + 2)].name, lefts[i].r);
        else printf("WANTS\t%s\t%s\n", lefts[i].function, lefts[i].r);
    }
}

#ifdef WHY
/* check.py --why: every function entered, with the work RAM then, by the original and by the C */
typedef struct { int fn; Regs r; u8 mpr[8], ram[0x2000]; } Step;
enum { STEPS = 6000 };
static Step *steps[2];
static int n_steps[2], side = -1;
extern void (*original_step)(void);

static void note_step(int fn)
{
    if (side < 0 || n_steps[side] == STEPS) return;
    Step *q = &steps[side][n_steps[side]++];
    const HuC6280 *c = &G->cpu;
    q->fn = fn;
    q->r = (Regs){c->a, c->x, c->y, c->p & 1, c->p >> 1 & 1, c->p >> 7, c->p >> 6 & 1};
    memcpy(q->mpr, c->mpr, 8);
    memcpy(q->ram, G->wram, 0x2000);
}

static void __attribute__((no_instrument_function)) on_original(void)
{
    if (G->cpu.pc >= 0xE000) return;
    const Place *k = place_at(G->cpu.pc);
    if (k) note_step(k->function);
}

void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *fn, void *from)
{
    (void)from;
    if (side != 1) return;
    static int last;
    for (int i = 0, k = last; i < n_functions; i++, k = k + 1 == n_functions ? 0 : k + 1)
        if (functions[k].code == fn) { last = k; note_step(k); return; }
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *fn, void *from) { (void)fn; (void)from; }

static void compare_steps(void)
{
    side = -1;
    int i = 0, j = 0, shown = 0;
    printf("original %d entries, C %d\n", n_steps[0], n_steps[1]);
    for (; j < n_steps[1]; j++, i++) {
        int was = i;
        while (i < n_steps[0] && steps[0][i].fn != steps[1][j].fn) i++;
        const Step *a = &steps[0][i], *b = &steps[1][j];
        if (i == n_steps[0]) {
            printf("entry %d: the C calls %s, the original doesn't (it goes to %s)\n", j, functions[b->fn].name, was < n_steps[0] ? functions[steps[0][was].fn].name : "the end");
            return;
        }
        int bad = 0;
        for (int k = 0; k < 0x2000 && bad < 6; k++)
            if (a->ram[k] != b->ram[k] && (k < 0x100 || k >= 0x200)) {
                if (!bad++) printf("entry %d, %s (after %s):", j, functions[b->fn].name, j ? functions[steps[1][j - 1].fn].name : "the start");
                printf(" $%04X %02X not %02X", 0x2000 + k, b->ram[k], a->ram[k]);
            }
        if (memcmp(a->mpr, b->mpr, 8)) { printf("%s banks differ", bad ? "" : functions[b->fn].name); bad++; }
        if (bad) {
            printf("\n  before that:");
            for (int k = j > 7 ? j - 7 : 0; k < j; k++) printf(" %s", functions[steps[1][k].fn].name);
            printf("\n  registers there in the original: a %02X x %02X y %02X c %d\n", a->r.a, a->r.x, a->r.y, a->r.c);
            if (++shown == 1) return;
        }
    }
    printf("the same at every entry; it differs after %s\n", n_steps[1] ? functions[steps[1][n_steps[1] - 1].fn].name : "the start");
}
#endif

static volatile LONG tick;               /* counts the runs, for the watchdog */
static const char *volatile now_name = "";
static volatile unsigned now_state;
static volatile LONG crashed;
static LONG WINAPI on_crash(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode < 0xC0000000) return EXCEPTION_CONTINUE_SEARCH;
    crashed = 1;
    Sleep(INFINITE);                     /* the watchdog reports it */
    return EXCEPTION_CONTINUE_SEARCH;
}

static DWORD WINAPI watchdog(void *x)
{
    (void)x;
    LONG last = -1;
    int still = 0;
    for (;;) {
        Sleep(500);
        still = tick == last && *now_name ? still + 1 : 0;
        last = tick;
        if (still >= 3 || crashed) { report(); printf("HANG\t%s\t%u\n", now_name, now_state); fflush(stdout); TerminateProcess(GetCurrentProcess(), 3); }
    }
}

static const void *load(const char *dir, const char *name, size_t *size)
{
    char path[600];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { fprintf(stderr, "no %s\n", path); exit(2); }
    LARGE_INTEGER n;
    GetFileSizeEx(f, &n);
    *size = (size_t)n.QuadPart;
    HANDLE m = CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL);
    return m ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "check <game.cue> <trace part> [first state] [function]\n"); return 2; }
    char err[256];
    ULONG spare = 65536;
    SetThreadStackGuarantee(&spare);
    AddVectoredExceptionHandler(1, on_crash);
    G = calloc(1, sizeof *G);
    if (!pce_init(G, argv[1], err, sizeof err) || !pce_boot(G, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 2; }
    recomp_set_enabled(false);
    G->mute_cdda = true;
    ram = G->wram;
    original_stuck = on_stuck;
    size_t n_insn, n_idx, n_dat;
    const Insn *ins = load(argv[2], "insns.bin", &n_insn);
    const uint32_t *idx = load(argv[2], "states.idx", &n_idx);
    const u8 *dat = load(argv[2], "states.bin", &n_dat);
    size_t size = pce_state_size(), chunks = (size + CHUNK - 1) / CHUNK, rec = chunks + 1;
    unsigned count = (unsigned)(n_idx / 4 / rec), first = argc > 3 ? (unsigned)atoi(argv[3]) : 0;
    const char *only = argc > 4 && *argv[4] ? argv[4] : NULL;
    unsigned quick = argc > 5 ? (unsigned)atoi(argv[5]) : 0;
    u8 *st = calloc(chunks, CHUNK);
    tally = calloc((size_t)n_functions, sizeof *tally);
    note = calloc((size_t)n_functions, sizeof *note);
    CreateThread(NULL, 0, watchdog, NULL, 0, NULL);
    static unsigned k;          /* static: they outlive a longjmp */
    static const Place *at;
    static const Function *f;
    static unsigned *t;
    static Regs in, mine;
    static u8 s;
    static bool kept;
    for (k = first; k < count; k++) {
        const uint32_t *q = idx + (size_t)k * rec;
        uint16_t pc = ins[q[0]].pc;
        for (size_t i = 0; i < chunks; i++) memcpy(st + i * CHUNK, dat + (size_t)q[1 + i] * CHUNK, CHUNK);
        pce_state_restore(G, st);
        places_changed();
        at = place_at(pc);
        if (!at) { unknown++; continue; }
        f = &functions[at->function];
        if (only && strcmp(only, f->name)) continue;
        bool hung = false;
        for (int i = 6; i < argc; i++) hung |= !strcmp(argv[i], f->name);
        if (hung) continue;
        if (!(f->flags & FN_IN_C)) continue;
        t = tally[at->function];
        if (t[2] >= 2) continue;                 /* it only ever waits */
        if (quick && t[0] - t[1] >= quick) continue;
        const HuC6280 *c = &G->cpu;
        uint32_t w = rand32();
        in = (Regs){c->a, c->x, c->y, c->p & HU_FLAG_C, c->p & HU_FLAG_Z, c->p & HU_FLAG_N, c->p & HU_FLAG_V};
        if (!(f->takes & 1)) in.a = (u8)w;
        if (!(f->takes & 2)) in.x = (u8)(w >> 8);
        if (!(f->takes & 4)) in.y = (u8)(w >> 16);
        if (!(f->takes & 8)) in.c = w >> 24 & 1;
        if (!(f->takes & 16)) in.z = w >> 25 & 1;
        if (!(f->takes & 32)) in.n = w >> 26 & 1;
        if (!(f->takes & 64)) in.v = w >> 27 & 1;
        mine = in;
        flip = -1;
        memset(used_now, 0, sizeof used_now);
        leftover = (u8)(w >> 8 ^ w >> 19) | 1;
        G->cpu.p |= HU_FLAG_I;
        s = (u8)(c->s + (f->below ? f->below + 3 : 0));
        t[0]++;
        InterlockedIncrement(&tick);
        now_state = k;
        now_name = "";
        original_limit = 1000000;
        static bool paused;                       /* it goes on forever: looked at after a few waits */
        static Regs r;
        paused = false;
        idles = idles_enough = 0;
        if (setjmp(stuck)) {
            if (!paused && idles > 1) {
                paused = true;
                idles_enough = idles > 4 ? 4 : idles - 1;
                pce_state_restore(G, st);
                places_changed();
                G->cpu.p |= HU_FLAG_I;
            } else if (paused && idles == idles_enough) {
                r = in;
                goto look;
            } else { t[2]++; continue; }
        }
        idles = 0;
#ifdef WHY
        if (!steps[0]) for (int i = 0; i < 2; i++) steps[i] = malloc(STEPS * sizeof(Step));
        n_steps[0] = n_steps[1] = 0;
        side = 0;
        original_step = on_original;
#endif
        original_steps = 0;
        static uint64_t took;                     /* for TIMES: by the original */
        took = G->cpu.cycles;
        r = f->below ? run_the_rest(pc, in, f->below, f->flags & 1) : f->flags & 1 ? run_interrupt(pc, in) : run_original(pc, in);
        original_steps = 0;
        took = G->cpu.cycles - took;
    look:
#ifdef WHY
        original_step = NULL;
        side = 1;
#endif
        keep(&A, r);
        kept = true;
        why[0] = 0;
        for (int i = 0; i < 3; i++)
            if (f->kept >> i & 1 && reg(&r, i) != reg(&in, i)) {
                kept = false;
                int j = 0;
                while (j < n_changes && (changes[j].function != f->name || changes[j].r != i)) j++;
                if (j == n_changes && j < 4096) { changes[j].function = f->name; changes[j].r = i; n_changes++; }
                snprintf(why, sizeof why, "doesn't keep %s: %02X to %02X", REG[i], reg(&in, i), reg(&r, i)); }
        pce_state_restore(G, st);
        places_changed();
        G->cpu.p |= HU_FLAG_I;
        now_name = f->name;
        idles = 0;
        original_steps = 0;
        if (setjmp(stuck)) {
            if (paused && idles == idles_enough) {
                now_name = "";
                keep(&B, in);
                if (same(f, s)) continue;
                snprintf(why, sizeof why, "after %d waits %s", idles, strcpy((char[160]){0}, why));
            } else
                snprintf(why, sizeof why, "the original finished, a part of it now doesn't");
#ifdef WHY
            printf("%s, state %u: %s\n", f->name, k, why);
            compare_steps();
            fflush(stdout);
            TerminateProcess(GetCurrentProcess(), 0);
#endif
        } else {
            accesses = transfer_cycles = 0;
            at->run(&mine);
            now_name = "";
            if (getenv("TIMES") && !idles && !paused) printf("TIME\t%s\t%ld\t%ld\n", f->name, (long)took - transfer_cycles, accesses);
            if (f->flags & FN_RTI) G->cpu.p |= HU_FLAG_I;      /* RTI: the flags of the code it interrupted */
            keep(&B, mine);
            loose = 0;
            if (same(f, s) && kept) continue;
#ifdef WHY
            printf("%s, state %u, a %02X x %02X y %02X c %d: %s\n", f->name, k, in.a, in.x, in.y, in.c, why);
            compare_steps();
            fflush(stdout);
            TerminateProcess(GetCurrentProcess(), 0);
#endif
            if (kept) {                          /* does it hang on what a call left? */
                static char first_why[sizeof why];
                static u8 was;
                memcpy(first_why, why, sizeof why);
                was = differs;
                static Regs again;
                static u32 sum;
                sum = total(&B);
                again = in;
                pce_state_restore(G, st);
                places_changed();
                G->cpu.p |= HU_FLAG_I;
                leftover = 0;
                now_name = f->name;
                at->run(&again);
                now_name = "";
                for (int i = 0; i < 7; i++) loose |= (u8)((reg(&again, i) != reg(&mine, i)) << i);
                bool regs_only = was && same(f, s);
                keep(&B, again);
                if (regs_only) continue;
                bool matters = total(&B) != sum;
                snprintf(why, sizeof why, "%s%s", matters ? "(leftover) " : "", first_why);
                leftover = (u8)(w >> 8 ^ w >> 19) | 1;
                for (int i = 0; matters && t[1] < 3 && i < n_lefts; i++) {      /* which one? */
                    if (!used_now[i] || lefts[i].matters) continue;
                    Regs one = in;
                    pce_state_restore(G, st);
                    places_changed();
                    G->cpu.p |= HU_FLAG_I;
                    flip = i;
                    now_name = f->name;
                    at->run(&one);
                    now_name = "";
                    flip = -1;
                    keep(&B, one);
                    if (total(&B) != sum) lefts[i].matters = true;
                }
            }
        }
        now_name = "";
        if (!t[1]++) snprintf(note[at->function], sizeof *note, "state %u, a %02X x %02X y %02X c %d: %s", k, in.a, in.x, in.y, in.c, why);
    }
    report();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
}
