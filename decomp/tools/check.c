/* Runs each function both ways, the original code on the interpreter and its C, from the same machine
 * states, and compares all they leave behind.
 *
 *   check <game.cue> <trace part>  [first state] [only these functions, a file with them after @, or ""] [enough states a function] [functions to leave out]
 *
 * The states are those trace.c kept at functions' entries. Registers a function doesn't take are given
 * random numbers in the original, and LEFTOVER is another one, so a function that does depend on them
 * shows. Compared: work RAM (not the dead stack), all other RAM, banks, video, palette, sound, disc and
 * timers, the registers the function gives, and those it is said to keep.
 *
 * With MADE_UP=n in the environment, instead: the functions named (with commas between) from n states each that are made up,
 * a part's own with the objects, the hero's place and the like changed at random, wherever the function's code is in memory.
 *
 * With PATCHED=<cue> in the environment what a state has of the game's disc in memory is that disc's (the same with a
 * patch on it, such as the English one) wherever the two differ.
 *
 * (and prints each state that fails, after BAD). Prints a line a function: name, states tried, failed, not finished (it waits for an interrupt), and
 * the first difference. A hang or a crash in the C ends the program with 3 after "HANG function state". */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "game.h"
#include "pce/state.h"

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
static bool other;                       /* all of them hold something else */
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
    static const char FLAGS[] = "cznv";
    const char *flag = r[1] ? NULL : strchr(FLAGS, r[0]);          /* a flag is as often on as off */
    u8 value = flag ? leftover >> (flag - FLAGS + 1) & 1 : leftover;
    return i == flip || other ? flag ? !value : 0 : value;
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
static const char *volatile now_name = "";
static char why[200];
static const char *const REG[] = {"a", "x", "y", "c", "z", "n", "v"};

static u8 reg(const Regs *r, int k)
{
    const u8 v[] = {r->a, r->x, r->y, r->c, r->z, r->n, r->v};
    return v[k];
}

static u8 loose;                         /* registers given that only hold a leftover */
static u8 differs;                       /* the first register that is wrong, + 1 */
static bool own(const Function *f, int i) { return i < 0x18 ? f->own >> i & 1 : i >= 0x6FF && i < 0x705 && f->own >> (i - 0x6FF + 0x18) & 1; }
static bool same(const Function *f, u8 s)
{
    differs = 0;
    for (int i = 0; i < 0x2000; i++)
        if (A.wram[i] != B.wram[i] && !(i >= 0x100 && i <= 0x100 + s) && !own(f, i)) {
            snprintf(why, sizeof why, "$%04X is %02X, not %02X", 0x2000 + i, B.wram[i], A.wram[i]);
            return false;
        }
#define SAME(what, name) if (memcmp(A.what, B.what, sizeof A.what)) { \
        int i = 0; while (((u8 *)A.what)[i] == ((u8 *)B.what)[i]) i++; \
        snprintf(why, sizeof why, name " differs at %X: %02X, not %02X", i, ((u8 *)B.what)[i], ((u8 *)A.what)[i]); return false; }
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

/* TAKES=axyc: does each of these registers, if the function takes it, matter? Once more with only that one different */
static void which_matter(const Place *at, const Function *f, Regs in, const u8 *st)
{
    static Result first;
    static int differs_, r, n;             /* (static: they outlive a longjmp) */
    static Regs with;
    for (r = -1; r < 4; r++) {
        if (r >= 0 && (!(f->takes >> r & 1) || !strstr(getenv("TAKES"), REG[r]))) continue;
        differs_ = 0;
        for (n = 0; n < (r < 0 ? 1 : 3) && !differs_; n++) {
            u8 other = r < 0 ? 0 : (u8)(n == 0 ? reg(&in, r) + 1 : rand32());
            with = in;
            if (r == 0) with.a = other;
            if (r == 1) with.x = other;
            if (r == 2) with.y = other;
            if (r == 3) with.c = !in.c;
            pce_state_restore(G, st);
            places_changed();
            G->cpu.p |= HU_FLAG_I;
            original_steps = 0;
            if (setjmp(stuck)) {
                differs_ = 1;
                break;
            }
            now_name = f->name;
            at->run(&with);
            now_name = "";
            keep(&B, with);
            if (r < 0) {
                memcpy(&first, &B, sizeof B);
                for (int q = 0; q < 3; q++)
                    if (f->gives & f->takes & 1 << q) printf("KEEPS\t%s\t%s\t%d\n", f->name, REG[q], reg(&B.r, q) == reg(&in, q));
                break;
            }
#define OTHER(what) (memcmp(first.what, B.what, sizeof B.what) != 0)
            differs_ = memcmp(first.wram, B.wram, 0x100) || memcmp(first.wram + 0x200, B.wram + 0x200, 0x1E00) || OTHER(small) || OTHER(vram) || OTHER(reg) ||
                       OTHER(pal) || OTHER(mpr) || OTHER(superram) || OTHER(cdram) || OTHER(satb) || OTHER(bram) || OTHER(adpcm) || first.r.leave != B.r.leave;
            for (int q = 0; q < 7; q++)
                if ((f->gives & ~loose) >> q & 1 && reg(&first.r, q) != reg(&B.r, q) && !(q == r && reg(&B.r, q) == other)) differs_ = 1;
        }
        if (r >= 0) printf("TAKES\t%s\t%s\t%d\n", f->name, REG[r], differs_);
        else if (differs_) return;
    }
}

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
/* check.py --why: every function entered, with the work RAM then, by the original and by the C (WATCH=3550: who
 * changes that byte) */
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
    int i = 0, j = 0, shown = 0, watch = getenv("WATCH") ? strtol(getenv("WATCH"), NULL, 16) - 0x2000 : -1;
    printf("original %d entries, C %d\n", n_steps[0], n_steps[1]);
    for (int k = 0; k < 2 && watch >= 0; k++) {
        printf("%s:", k ? "\nthe C" : "the original");
        for (int n = 0; n < n_steps[k]; n++)
            if (!n || steps[k][n].ram[watch] != steps[k][n - 1].ram[watch])
                printf(" %02X (%d, before %s, in %s, x %02X)", steps[k][n].ram[watch], n, functions[steps[k][n].fn].name, n ? functions[steps[k][n - 1].fn].name : "", steps[k][n].r.x);
    }
    for (int k = 0; k < 2 && watch >= 0; k++) {
        printf("\n%s ends with:", k ? "the C" : "the original");
        for (int n = n_steps[k] > 24 ? n_steps[k] - 24 : 0; n < n_steps[k]; n++) printf(" %s", functions[steps[k][n].fn].name);
    }
    if (watch >= 0) return;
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

/* ---- made-up states ---- */

static int made_up, chosen[512], n_chosen, made[512];
static const Place *there[512];

static void choose(const char *names, int argc, char **argv)
{
    char *q = strdup(names);
    for (char *t = strtok(q, ","); t && n_chosen < 512; t = strtok(NULL, ","))
        for (int i = 0; i < n_functions; i++)
            if (!strcmp(functions[i].name, t) && functions[i].flags & FN_IN_C) {
                bool hung = false;
                for (int j = 6; j < argc; j++) hung |= !strcmp(argv[j], t);
                if (!hung) chosen[n_chosen++] = i;
                break;
            }
}

static u8 some(void)                     /* bytes that code asks for */
{
    uint32_t r = rand32();
    switch (r & 7) {
    case 0: return 0;
    case 1: return 1;
    case 2: case 3: return r >> 8 & 7;
    case 4: return 0xFF - (r >> 8 & 3);
    default: return (u8)(r >> 8);
    }
}

/* A made-up state can send the original where there is no code: a jump to what is no routine, and never ran in the
 * recordings either. Such a run says nothing. */
static bool strayed;
static u8 ran[256 * 0x2000 / 8];         /* by bank and offset: instructions that ran */
static int place_in_ran(u8 bank, u16 pc) { return bank << 13 | (pc & 0x1FFF); }
static bool has_run(u16 pc) { int n = place_in_ran(G->cpu.mpr[pc >> 13], pc); return ran[n >> 3] >> (n & 7) & 1; }
extern void (*original_step)(void);
static void watch_step(void)
{
    static u8 last;
    static u16 last_pc;
    u16 pc = G->cpu.pc;
    if (original_steps > 1 && pc != last_pc && (last == 0x20 || last == 0x6C || last == 0x7C) && pc < 0xE000 && !place_at(pc) && !has_run(pc)) strayed = true;
    last_pc = pc;
    last = hu_rd(&G->cpu, pc);
    static const u16 FINE[] = {0xE018, 0xE01B, 0xE02D, 0xE03C, 0xE042, 0xE045};    /* CD_PAUSE, _STAT, _FADE, AD_PLAY, _STOP, _STAT */
    bool fine = false;
    for (int i = 0; i < 6; i++) fine |= pc == FINE[i];
    if (last == 0 && !fine || pc < 0x2000 || pc >= 0xE000 && !fine) strayed = true;      /* BRK; hardware; System Card */
    if (strayed) original_stuck();
}

/* changes the machine as it is; the registers that come out go with it */
static Regs make_up(uint32_t seed)
{
    static const uint16_t own[] = {0x07A8, 0x0800, 0x0AC0, 0x0D80, 0x0DD8, 0x0E30, 0x0E88, 0x0EE0, 0x0F90, 0x1040, 0x11A0, 0x13B0, 0x1408, 0x1460, 0x14B8,
                                   0x1510, 0x1568, 0x15C0, 0x1618, 0x1670, 0x16C8, 0x1720, 0x1778, 0x17D0, 0x1828, 0x1880, 0x18D8, 0x1A90, 0x12A8, 0x1300, 0x1358};
    rnd = seed * 2654435761u + 0x9E3779B9;
    if (!rnd) rnd = 1;
    for (int i = 0; i < 4; i++) rand32();
    u8 *w = G->wram;
    u8 x = 0x10 + rand32() % 0x44, close_by = rand32() & 1;
    for (int i = 0; i < 40; i++) {       /* an object that is there, mostly */
        u8 at = 0x10 + rand32() % 0x44;
        if (w[0x0750 + at]) { x = at; break; }
    }
    if (!w[0x0750 + x]) w[0x0750 + x] = 1 + rand32() % 0x50;
    for (int i = 0; i < 31; i++) if (rand32() % 3) w[own[i] + x] = i == 0 ? rand32() % 10 : i == 1 ? rand32() % 6 : some();
    if (rand32() & 1) {
        int at = close_by ? w[0x0BC8] + (int)(rand32() % 97) - 48 : (int)(rand32() % 512) - 128;
        w[0x0BC8 + x] = (u8)at, w[0x0B70 + x] = (u8)(at >> 8);
        at = close_by ? w[0x0CD0] + (int)(rand32() % 65) - 32 : (int)(rand32() % 288) - 24;
        w[0x0CD0 + x] = (u8)at, w[0x0C78 + x] = (u8)(at >> 8);
    }
    if (rand32() & 1) w[0x0BC8] = (u8)rand32(), w[0x0CD0] = (u8)(rand32() % 224);
    for (int i = 0x20; i < 0x24; i++) w[i] = (u8)rand32();
    if (rand32() & 1) w[0x8B] = (u8)rand32();
    if (rand32() % 4 == 0) w[0x8F] = some();
    if (rand32() % 4 == 0) w[0x9F] = rand32() & 1;
    uint32_t r = rand32();
    return (Regs){.a = some(), .x = x, .y = r & 1 ? (u8)(0x10 + (r >> 1) % 0x44) : some(), .c = r >> 8 & 1, .z = r >> 9 & 1, .n = r >> 10 & 1, .v = r >> 11 & 1};
}

/* ---- the same states with a patched disc ---- */

enum { SECTOR = 2048, SECTORS = 3000, PIECE = 32, PIECES = SECTOR / PIECE, HASHED = 1 << 18,
       SLOTS = (sizeof ((Pce *)0)->cdram + sizeof ((Pce *)0)->superram) / SECTOR };
static struct Changed { u8 was[SECTOR], is[SECTOR]; } *changed;
static int n_changed;
static int first_with[HASHED], next_with[SECTORS * PIECES];      /* the pieces of the sectors by what is in them (their numbers + 1) */

static unsigned hash_of(const u8 *q, int which)
{
    uint64_t h = (unsigned)which + 1, v;
    for (int i = 0; i < PIECE; i += 8) memcpy(&v, q + i, 8), h = (h ^ v) * 0x9E3779B97F4A7C15ull, h ^= h >> 29;
    return (unsigned)(h % HASHED);
}
static bool all_the_same(const u8 *q) { return !memcmp(q, q + 1, PIECE - 1); }

static void find_changed(const char *cue)
{
    static Disc d;
    char err[256];
    if (!disc_open(&d, cue, err, sizeof err)) { fprintf(stderr, "%s\n", err); exit(2); }
    changed = calloc(SECTORS, sizeof *changed);
    for (int i = 0; i < G->disc.n_tracks; i++) {
        const DiscTrack *t = &G->disc.tracks[i];
        for (int n = 0; t->data && n < t->sectors && n_changed < SECTORS; n++) {
            struct Changed *c = &changed[n_changed];
            if (disc_read_data(&G->disc, t->lba + n, 1, c->was) && disc_read_data(&d, t->lba + n, 1, c->is) && memcmp(c->was, c->is, SECTOR)) n_changed++;
        }
    }
    for (int n = 0; n < n_changed * PIECES; n++) {
        const u8 *q = changed[n / PIECES].was + n % PIECES * PIECE;
        if (all_the_same(q)) continue;
        int *first = &first_with[hash_of(q, n % PIECES)];
        next_with[n] = *first;
        *first = n + 1;
    }
    disc_close(&d);
}

/* What is in memory of a sector may have changed since: the one that has most in common with it, if that is enough. */
static void patch_memory(u8 *state)
{
    static int alike[SECTORS];
    for (int slot = 0; slot < SLOTS; slot++) {
        u8 *at = slot * SECTOR < (int)sizeof G->cdram ? G->cdram + slot * SECTOR : G->superram + slot * SECTOR - sizeof G->cdram;
        memset(alike, 0, sizeof alike);
        int best = -1, most = PIECES / 8;
        for (int p = 0; p < PIECES; p++) {
            const u8 *q = at + p * PIECE;
            if (all_the_same(q)) continue;
            for (int n = first_with[hash_of(q, p)]; n; n = next_with[n - 1])
                if ((n - 1) % PIECES == p && !memcmp(changed[(n - 1) / PIECES].was + p * PIECE, q, PIECE) && ++alike[(n - 1) / PIECES] > most)
                    most = alike[best = (n - 1) / PIECES];
        }
        for (int i = 0; best >= 0 && i < SECTOR; i++) if (at[i] == changed[best].was[i]) at[i] = changed[best].is[i];
    }
    pce_state_capture(G, state);
}

/* whether a function that is asked for may be at an address */
static bool asked_for(const char *only, u16 pc)
{
    for (int i = 0; i < n_places; i++) if (places[i].pc == pc && strstr(only, functions[places[i].function].name)) return true;
    return false;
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
    G->mute_cdda = true;
    ram = G->wram;
    original_stuck = on_stuck;
    if (getenv("PATCHED")) find_changed(getenv("PATCHED"));
    size_t n_insn, n_idx, n_dat;
    const Insn *ins = load(argv[2], "insns.bin", &n_insn);
    for (size_t i = 0; i < n_insn / sizeof *ins; i++) { int n = place_in_ran(ins[i].bank, ins[i].pc); ran[n >> 3] |= 1 << (n & 7); }
    const uint32_t *idx = load(argv[2], "states.idx", &n_idx);
    const u8 *dat = load(argv[2], "states.bin", &n_dat);
    size_t size = pce_state_size(), chunks = (size + CHUNK - 1) / CHUNK, rec = chunks + 1;
    unsigned count = (unsigned)(n_idx / 4 / rec), first = argc > 3 ? (unsigned)atoi(argv[3]) : 0;
    const char *only = argc > 4 && *argv[4] ? argv[4] : NULL;
    static char list[1 << 18];
    if (only && *only == '@') {                       /* a file with them */
        FILE *f = fopen(only + 1, "rb");
        if (!f) { fprintf(stderr, "no %s\n", only + 1); return 2; }
        list[fread(list, 1, sizeof list - 1, f)] = 0;
        fclose(f);
        only = list;
    }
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
    static int turn, step;                    /* (made up) which of the chosen functions; and every so many states */
    static u8 *base;
    if (getenv("MADE_UP") && only) {
        made_up = atoi(getenv("MADE_UP"));
        choose(only, argc, argv);
        base = calloc(chunks, CHUNK);
        step = (int)(count / 500) + 1;
        turn = -1;
        k = first - 1;
    } else k = first - 1;
    for (;;) {
        uint16_t pc;
        static Regs regs;
        if (made_up) {
            static int rounds;
            bool new_state = turn < 0 || ++turn >= n_chosen;
            if (new_state) {
                turn = 0;
                k = k + 1 == first ? first : k + (unsigned)step;
                if (k >= count) {                  /* again, with other changes, as long as some want more */
                    bool enough = ++rounds >= 12;
                    for (int i = 0, any = 0; !enough && i < n_chosen; i++) { any |= made[i] && made[i] < made_up; if (i + 1 == n_chosen && !any) enough = true; }
                    if (enough) break;
                    k = (unsigned)(rounds % step);
                    if (k >= count) break;
                }
                const uint32_t *q = idx + (size_t)k * rec;
                for (size_t i = 0; i < chunks; i++) memcpy(base + i * CHUNK, dat + (size_t)q[1 + i] * CHUNK, CHUNK);
                pce_state_restore(G, base);
                if (changed) patch_memory(base);
                places_changed();
                for (int j = 0; j < n_chosen; j++) {       /* where they are in it, before anything runs */
                    there[j] = NULL;
                    for (int i = 0; i < n_places && !there[j] && made[j] < made_up; i++)
                        if (places[i].function == chosen[j] && place_at(places[i].pc) == &places[i]) there[j] = &places[i];
                }
            }
            at = there[turn];
            if (!at || made[turn] >= made_up) continue;
            made[turn]++;
            pce_state_restore(G, base);
            regs = make_up(k * 131 + (unsigned)chosen[turn] * 7919 + (unsigned)rounds);
            pce_state_capture(G, st);
            pce_state_restore(G, st);
            places_changed();
            pc = at->pc;
        } else {
            if (++k >= count) break;
            const uint32_t *q = idx + (size_t)k * rec;
            pc = ins[q[0]].pc;
            if (only && !asked_for(only, pc)) continue;
            for (size_t i = 0; i < chunks; i++) memcpy(st + i * CHUNK, dat + (size_t)q[1 + i] * CHUNK, CHUNK);
            pce_state_restore(G, st);
            if (changed) patch_memory(st);
            places_changed();
            at = place_at(pc);
            if (!at) { unknown++; continue; }
        }
        f = &functions[at->function];
        if (only && !made_up && !strstr(only, f->name)) continue;
        bool hung = false;
        for (int i = 6; i < argc; i++) hung |= !strcmp(argv[i], f->name);
        if (hung) continue;
        if (!(f->flags & FN_IN_C)) continue;
        t = tally[at->function];
        if (t[2] >= 2 && !made_up) continue;     /* it only ever waits */
        if (!made_up && quick && t[0] - t[1] >= quick) continue;
        const HuC6280 *c = &G->cpu;
        uint32_t w = rand32();
        in = made_up ? regs : (Regs){c->a, c->x, c->y, c->p & HU_FLAG_C, c->p & HU_FLAG_Z, c->p & HU_FLAG_N, c->p & HU_FLAG_V};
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
        original_limit = made_up ? 60000 : 1000000;
        static bool paused;                       /* it goes on forever: looked at after a few waits */
        static Regs r;
        paused = false;
        idles = idles_enough = 0;
        strayed = false;
        if (setjmp(stuck)) {
            original_step = NULL;
            if (strayed) { t[2]++; continue; }
            if (made_up) { t[2]++; continue; }        /* (it waits, or goes on too long) */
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
        if (made_up) original_step = watch_step;
        r = f->below ? run_the_rest(pc, in, f->below, f->flags & 1) : f->flags & 1 ? run_interrupt(pc, in) : run_original(pc, in);
        if (made_up) original_step = NULL;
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
            if (same(f, s) && kept) {
                if (getenv("TAKES")) which_matter(at, f, in, st);
                continue;
            }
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
                other = true;
                now_name = f->name;
                at->run(&again);
                now_name = "";
                other = false;
                for (int i = 0; i < 7; i++) loose |= (u8)((reg(&again, i) != reg(&mine, i)) << i);
                bool regs_only = was && same(f, s);
                keep(&B, again);
                if (regs_only) {
                    if (getenv("TAKES")) which_matter(at, f, in, st);
                    continue;
                }
                bool matters = total(&B) != sum;
                snprintf(why, sizeof why, "%s%s", matters ? "(leftover) " : "", first_why);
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
        if (made_up) printf("BAD\t%s\t%u\ta %02X x %02X y %02X c %d\t%s\n", f->name, k, in.a, in.x, in.y, in.c, why);
        if (!t[1]++) snprintf(note[at->function], sizeof *note, "state %u, a %02X x %02X y %02X c %d: %s", k, in.a, in.x, in.y, in.c, why);
    }
    report();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
}
