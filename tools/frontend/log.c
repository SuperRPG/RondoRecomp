/* See log.h.
 *
 * stderr (and stdout, when nothing else takes it) goes through a pipe to a thread of its own, which adds the times, hides
 * the home folder and writes to the file at once: the game never waits for the disk. What stderr was before (a console,
 * a launcher that keeps it) gets the same lines without the times. At 10 MB the log goes on with errors, crash reports
 * and its last line only. To know that all is written, a numbered line goes down the pipe and the thread says when it
 * has seen it (asking the pipe whether it is empty hangs on Windows: the question waits behind the thread's own read). */
#ifndef _WIN32
#ifndef _GNU_SOURCE
#define _GNU_SOURCE            /* sigaction, dladdr, REG_RIP */
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif
#endif
#include "log.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "build_info.h"        /* RONDO_COMMIT (tools/build_info.cmake) */
#include "programs.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <signal.h>
#else
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>
#include <unwind.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#include <sys/ucontext.h>
#else
#include <ucontext.h>
#endif
#endif

#define KEEP 10                       /* sessions, this one too */
#define CAP (10u << 20)
#define HARD_CAP (12u << 20)          /* not even errors past it */
#define PREFIX "RondoRecomp_"
#define MARK "\001log "               /* + a number: neither written nor passed on */

static char path[1200];
static bool on, ended, direct, too_long, stdout_too;
static Uint64 t0;
static size_t written;
static SDL_AtomicInt mark_seen;
static int mark_sent;

typedef struct Hidden { char text[600]; size_t n; const char *as; bool path; } Hidden;
static Hidden hidden[16];
static int n_hidden;
static SDL_SpinLock hidden_lock;

static char where_now[200] = "starting", where_detail[200];

static const char *const stage_names[LOG_STAGES] = {"events", "game", "sound", "picture", "present", "waiting", "a dialog"};
static SDL_AtomicInt stage = {LOG_ASIDE};
static SDL_AtomicInt frames_done;

#ifdef _WIN32
static HANDLE file = INVALID_HANDLE_VALUE, from_pipe, before_err;
static int err_fd = 2, out_fd = 1;
static DWORD main_thread;
#else
static int file = -1, from_pipe = -1, before_err = -1, before_out = -1;
#endif

const char *log_file(void) { return path; }

static double since_start(void) { return (double)(SDL_GetTicksNS() - t0) / 1e9; }

static int stamp(char *out, size_t n)
{
#ifdef _WIN32
    SYSTEMTIME t;
    GetLocalTime(&t);
    return snprintf(out, n, "[%02u:%02u:%02u.%03u +%.3f] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, since_start());
#else
    struct timespec ts;
    struct tm tm;
    clock_gettime(CLOCK_REALTIME, &ts);
    time_t s = ts.tv_sec;
    localtime_r(&s, &tm);
    return snprintf(out, n, "[%02d:%02d:%02d.%03ld +%.3f] ", tm.tm_hour, tm.tm_min, tm.tm_sec, (long)(ts.tv_nsec / 1000000),
                    since_start());
#endif
}

/* ---- writing (the log's own thread; a crash's report writes to the file itself) ---- */

#ifdef _WIN32
static bool put(HANDLE h, const char *s, size_t n)
{
    DWORD w;
    for (; n; s += w, n -= w)
        if (!WriteFile(h, s, (DWORD)n, &w, NULL) || !w) return false;
    return true;
}
#else
static bool put(int fd, const char *s, size_t n)
{
    while (n) {
        ssize_t w = write(fd, s, n);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return false;
        s += w;
        n -= (size_t)w;
    }
    return true;
}
#endif

static bool same(const char *a, const char *b, size_t n)
{
#ifdef _WIN32
    return !_strnicmp(a, b, n);
#else
    return !strncmp(a, b, n);
#endif
}

static bool word(char c) { return isalnum((unsigned char)c) || c == '_' || c == '-' || (c & 0x80); }

/* the hidden text that starts here, unless more of a name follows it (or, for a word, comes before) */
static const Hidden *hidden_at(const char *s, size_t i, size_t n)
{
    for (int k = 0; k < n_hidden; k++) {
        const Hidden *h = &hidden[k];
        if (h->n > n - i || !same(s + i, h->text, h->n)) continue;
        if (i + h->n < n && (word(s[i + h->n]) || (h->path && s[i + h->n] == '.'))) continue;
        if (!h->path && i && word(s[i - 1])) continue;
        return h;
    }
    return NULL;
}

static bool matters(const char *s, size_t n)
{
    static const char *const words[] = {"crash", "error", "fail", "exit:", "[stall]", "abort"};
    for (size_t w = 0; w < SDL_arraysize(words); w++) {
        size_t l = strlen(words[w]);
        for (size_t i = 0; i + l <= n; i++)
            if (!SDL_strncasecmp(s + i, words[w], l)) return true;
    }
    return false;
}

static void write_line(const char *s, size_t n)
{
    static char out[8192];
    while (n && (s[n - 1] == '\r' || s[n - 1] == '\n')) n--;
    if (too_long && (written >= HARD_CAP || !matters(s, n))) return;
    if (!too_long && written + n + 64 > CAP) {
        static const char note[] = "[log] 10 MB: from here on only errors, crash reports and the last line";
        too_long = true;
        write_line(note, sizeof note - 1);
        if (!matters(s, n)) return;
    }
    size_t o = (size_t)stamp(out, sizeof out);
    SDL_LockSpinlock(&hidden_lock);
    for (size_t i = 0; i < n && o < sizeof out - 32;) {
        const Hidden *h = hidden_at(s, i, n);
        if (h) {
            o += (size_t)snprintf(out + o, sizeof out - o, "%s", h->as);
            i += h->n;
        } else {
            out[o++] = s[i++];
        }
    }
    SDL_UnlockSpinlock(&hidden_lock);
#ifdef _WIN32
    out[o++] = '\r';
#endif
    out[o++] = '\n';
    put(file, out, o);
    written += o;
}

static void line_came(const char *s, size_t n)
{
    if (n >= sizeof MARK && !memcmp(s, MARK, sizeof MARK - 1)) {
        SDL_SetAtomicInt(&mark_seen, atoi(s + sizeof MARK - 1));
        return;
    }
#ifdef _WIN32
    if (before_err && (!put(before_err, s, n) || !put(before_err, "\n", 1))) before_err = NULL;
#else
    if (before_err >= 0) { put(before_err, s, n); put(before_err, "\n", 1); }
#endif
    write_line(s, n);
}

static int SDLCALL writer(void *unused)
{
    (void)unused;
    static char in[1 << 16];
    size_t have = 0;
    for (;;) {
#ifdef _WIN32
        DWORD got = 0;
        if (!ReadFile(from_pipe, in + have, (DWORD)(sizeof in - 1 - have), &got, NULL) || !got) break;
#else
        ssize_t got = read(from_pipe, in + have, sizeof in - 1 - have);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
#endif
        have += (size_t)got;
        in[have] = 0;
        size_t from = 0;
        for (char *e; (e = memchr(in + from, '\n', have - from)); from = (size_t)(e - in) + 1) line_came(in + from, (size_t)(e - in) - from);
        if (!from && have == sizeof in - 1) from = (line_came(in, have), have);
        memmove(in, in + from, have - from);
        have -= from;
    }
    return 0;
}

/* all that was written so far is in the file (or the time is up: the thread that crashed may be the log's) */
static void wait_for_writer(int ms)
{
    char m[32];
    int n = snprintf(m, sizeof m, MARK "%d\n", ++mark_sent);
    fflush(stderr);
    if (stdout_too) fflush(stdout);
#ifdef _WIN32
    _write(err_fd, m, (unsigned)n);
#else
    put(2, m, (size_t)n);
#endif
    for (int i = 0; i < ms / 2 && SDL_GetAtomicInt(&mark_seen) < mark_sent; i++) {
#ifdef _WIN32
        Sleep(2);
#else
        struct timespec t = {0, 2000000};
        nanosleep(&t, NULL);
#endif
    }
}

void log_line(const char *fmt, ...)
{
    char s[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s - 1, fmt, ap);
    va_end(ap);
    size_t n = strlen(s);
    s[n] = '\n';
    fwrite(s, 1, n + 1, stderr);      /* (stderr isn't buffered: one write) */
}

static void SDLCALL sdl_line(void *unused, int category, SDL_LogPriority p, const char *text)
{
    (void)unused;
    (void)category;
    log_line("%s%s", p >= SDL_LOG_PRIORITY_ERROR ? "SDL error: " : p == SDL_LOG_PRIORITY_WARN ? "SDL warning: " : "", text);
}

/* ---- what is hidden ---- */

static void hide(const char *text, const char *as, bool is_path)
{
    size_t n = text ? strlen(text) : 0;
    if (is_path) while (n > 1 && (text[n - 1] == '/' || text[n - 1] == '\\')) n--;
    if (n < (is_path ? 4u : 3u) || n >= sizeof hidden[0].text || n_hidden == (int)SDL_arraysize(hidden)) return;
    for (int i = 0; i < n_hidden; i++)
        if (hidden[i].n == n && !memcmp(hidden[i].text, text, n)) return;
    SDL_LockSpinlock(&hidden_lock);
    Hidden *h = &hidden[n_hidden];
    memcpy(h->text, text, n);
    h->n = n;
    h->as = as;
    h->path = is_path;
    n_hidden++;
    SDL_UnlockSpinlock(&hidden_lock);
}

void log_hide(const char *w) { hide(w, "(hidden)", false); }

static void hide_home(void)
{
#ifdef _WIN32
    const char *h = SDL_getenv("USERPROFILE"), *as = "%USERPROFILE%";
    char other[600];
    hide(h, as, true);
    if (h && strlen(h) < sizeof other) {
        snprintf(other, sizeof other, "%s", h);
        for (char *c = other; *c; c++) if (*c == '\\') *c = '/';
        hide(other, as, true);
        wchar_t w[600], s[600];               /* C:\Users\SOMEON~1 */
        if (MultiByteToWideChar(CP_UTF8, 0, h, -1, w, 600) && GetShortPathNameW(w, s, 600) &&
            WideCharToMultiByte(CP_UTF8, 0, s, -1, other, sizeof other, NULL, NULL))
            hide(other, as, true);
    }
#else
    hide(SDL_getenv("HOME"), "~", true);
#endif
}

/* a device's name without its owner's: "Ann's AirPods" */
static const char *device_name(const char *s)
{
    const char *a = s ? strstr(s, "'s ") : NULL, *b = s ? strstr(s, "\xE2\x80\x99s ") : NULL;
    return !s ? "?" : a ? a + 3 : b ? b + 5 : s;
}

/* ---- crashes ---- */

/* the lines so far into the file, then stderr is the file itself */
static void go_direct(void)
{
    if (direct || !on) return;
    wait_for_writer(400);
    direct = true;
}

static void crash_line(const char *fmt, ...) LOG_PRINTF;
static void crash_line(const char *fmt, ...)
{
    char s[700];
    int n = stamp(s, sizeof s);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s + n, sizeof s - (size_t)n - 2, fmt, ap);
    va_end(ap);
    strcat(s, "\n");
    if (on) put(file, s, strlen(s));
#ifdef _WIN32
    if (before_err) put(before_err, s + n, strlen(s + n));
#else
    put(before_err >= 0 ? before_err : 2, s + n, strlen(s + n));
#endif
}

static void crash_state(void)
{
    crash_line("[crash] %s (%s); the main thread was at: %s; %d frames shown", where_now, where_detail,
               stage_names[SDL_GetAtomicInt(&stage)], SDL_GetAtomicInt(&frames_done));
}

#ifdef _WIN32
/* an address as a module and the offset in it (addr2line -e <the build's own> with the module's base added) */
static void place(char *out, size_t n, DWORD64 pc)
{
    HMODULE m = NULL;
    char name[MAX_PATH] = "?";
    if (!pc || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   (LPCSTR)(uintptr_t)pc, &m)) {
        snprintf(out, n, "0x%llx", (unsigned long long)pc);
        return;
    }
    GetModuleFileNameA(m, name, sizeof name);
    const char *b = strrchr(name, '\\');
    snprintf(out, n, "%s+0x%llx", b ? b + 1 : name, (unsigned long long)(pc - (DWORD64)(uintptr_t)m));
}

/* the calls that led to a context's place, on its own stack or on a copy of it [lo, hi) */
static int calls(CONTEXT c, DWORD64 lo, DWORD64 hi, DWORD64 *pcs, int max)
{
    int n = 0;
    while (n < max && c.Rip) {
        pcs[n++] = c.Rip;
        DWORD64 base = 0, sp = c.Rsp, frame;
        PVOID data;
        if (hi && (sp < lo || sp + 8 > hi)) break;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, NULL);
        if (f) RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, NULL);
        else if (n > 1 && !base) break;       /* outside any module */
        else { c.Rip = *(const DWORD64 *)(uintptr_t)sp; c.Rsp = sp + 8; }
        if (c.Rsp <= sp) break;
    }
    return n;
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS *e)
{
    static LONG once;
    if (InterlockedExchange(&once, 1)) return EXCEPTION_CONTINUE_SEARCH;
    go_direct();
    const EXCEPTION_RECORD *r = e->ExceptionRecord;
    char at[MAX_PATH + 40];
    place(at, sizeof at, (DWORD64)(uintptr_t)r->ExceptionAddress);
    crash_line("[crash] the game crashed: exception %08lX at %s, %s thread", (unsigned long)r->ExceptionCode, at,
               GetCurrentThreadId() == main_thread ? "the main" : "another");
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
        crash_line("[crash] %s address 0x%llx", r->ExceptionInformation[0] == 0 ? "reading" : r->ExceptionInformation[0] == 1 ? "writing"
                   : "running code at", (unsigned long long)r->ExceptionInformation[1]);
    crash_state();
    DWORD64 pcs[32];
    int n = r->ExceptionCode == EXCEPTION_STACK_OVERFLOW ? 0 : calls(*e->ContextRecord, 0, 0, pcs, 32);
    for (int i = 0; i < n; i++) {
        place(at, sizeof at, pcs[i]);
        crash_line("[crash]   #%d %s", i, at);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void on_abort(int sig)
{
    (void)sig;
    CONTEXT c;
    RtlCaptureContext(&c);
    EXCEPTION_RECORD r = {.ExceptionCode = 0x40000015, .ExceptionAddress = (PVOID)(uintptr_t)c.Rip};   /* (STATUS_FATAL_APP_EXIT) */
    EXCEPTION_POINTERS e = {&r, &c};
    on_crash(&e);
}

static void watch_crashes(void)
{
    main_thread = GetCurrentThreadId();
    SetUnhandledExceptionFilter(on_crash);
    signal(SIGABRT, on_abort);
}

/* Where the main thread is: stopped for a moment, its registers and the top of its stack copied, and the calls read
 * from the copy once it runs again (so nothing it holds is waited for). */
static int main_calls(DWORD64 *pcs, int max)
{
    static DWORD64 copy[8192];
    CONTEXT c = {.ContextFlags = CONTEXT_FULL};
    size_t n = 0;
    HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, main_thread);
    if (!t) return 0;
    if (SuspendThread(t) != (DWORD)-1) {
        MEMORY_BASIC_INFORMATION m;
        if (GetThreadContext(t, &c) && VirtualQuery((void *)(uintptr_t)c.Rsp, &m, sizeof m)) {
            n = (size_t)((DWORD64)(uintptr_t)m.BaseAddress + m.RegionSize - c.Rsp);
            if (n > sizeof copy) n = sizeof copy;
            n &= ~(size_t)7;
            memcpy(copy, (void *)(uintptr_t)c.Rsp, n);
        }
        ResumeThread(t);
    }
    CloseHandle(t);
    if (!n) return 0;
    DWORD64 lo = c.Rsp, hi = lo + n, to = (DWORD64)(uintptr_t)copy;
#define MOVED(v) ((v) >= lo && (v) < hi ? (v) - lo + to : (v))
    for (size_t i = 0; i < n / 8; i++) copy[i] = MOVED(copy[i]);
    c.Rsp = MOVED(c.Rsp); c.Rbp = MOVED(c.Rbp); c.Rbx = MOVED(c.Rbx); c.Rsi = MOVED(c.Rsi); c.Rdi = MOVED(c.Rdi);
    c.R12 = MOVED(c.R12); c.R13 = MOVED(c.R13); c.R14 = MOVED(c.R14); c.R15 = MOVED(c.R15);
#undef MOVED
    return calls(c, to, to + n, pcs, max);
}
#else
static const int signals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
static struct sigaction signals_before[SDL_arraysize(signals)];
static char crash_stack[1 << 16];             /* (the game's own may be what ran out) */

static void crash_place(const char *what, uintptr_t pc)
{
    Dl_info d;
    if (pc && dladdr((void *)pc, &d) && d.dli_fname) {
        const char *b = strrchr(d.dli_fname, '/');
        crash_line("[crash]   %s %s+0x%lx%s%s", what, b ? b + 1 : d.dli_fname, (unsigned long)(pc - (uintptr_t)d.dli_fbase),
                   d.dli_sname ? " in " : "", d.dli_sname ? d.dli_sname : "");
    } else crash_line("[crash]   %s 0x%lx", what, (unsigned long)pc);
}

#ifndef __APPLE__
static _Unwind_Reason_Code crash_call(struct _Unwind_Context *c, void *n)
{
    uintptr_t pc = (uintptr_t)_Unwind_GetIP(c);
    char what[16];
    if (!pc || *(int *)n >= 32) return _URC_END_OF_STACK;
    snprintf(what, sizeof what, "#%d", (*(int *)n)++);
    crash_place(what, pc);
    return _URC_NO_REASON;
}
#endif

static void on_crash(int sig, siginfo_t *si, void *context)
{
    static volatile sig_atomic_t once;
    int which = 0;
    while (which < (int)SDL_arraysize(signals) - 1 && signals[which] != sig) which++;
    if (!once) {
        once = 1;
        static const char *const names[] = {"SIGSEGV", "SIGBUS", "SIGILL", "SIGFPE", "SIGABRT"};
        signal(SIGALRM, SIG_DFL);             /* (the game ends, whatever becomes of its report) */
        alarm(3);
        go_direct();
        crash_line("[crash] the game crashed: %s (code %d), address %p", names[which], si->si_code, si->si_addr);
        crash_state();
        const ucontext_t *u = context;
#if defined(__APPLE__) && defined(__aarch64__)
        crash_place("at", (uintptr_t)u->uc_mcontext->__ss.__pc);
        crash_place("called from", (uintptr_t)u->uc_mcontext->__ss.__lr);
        /* by the frame pointers, which everything there keeps (the system's own walk never ends at the bottom of the
         * game's stack, runtime/util/coroutine.c) */
        const uintptr_t *f = (const uintptr_t *)u->uc_mcontext->__ss.__fp;
        for (int i = 0; i < 32 && f && !((uintptr_t)f & 7) && f[1]; i++) {
            char what[16];
            snprintf(what, sizeof what, "#%d", i);
            crash_place(what, f[1]);
            if (f[0] <= (uintptr_t)f) break;
            f = (const uintptr_t *)f[0];
        }
#elif defined(__linux__) && defined(__x86_64__)
        crash_place("at", (uintptr_t)u->uc_mcontext.gregs[REG_RIP]);
#else
        (void)u;
#endif
#ifndef __APPLE__
        int n = 0;
        crash_line("[crash] called from (this report's own calls first):");
        _Unwind_Backtrace(crash_call, &n);
#endif
        alarm(0);
    }
    sigaction(sig, &signals_before[which], NULL);        /* the system's own handling next */
    if (si->si_code <= 0 || sig == SIGABRT) raise(sig);
}

static void watch_crashes(void)
{
    stack_t s = {.ss_sp = crash_stack, .ss_size = sizeof crash_stack};
    sigaltstack(&s, NULL);
    struct sigaction a;
    memset(&a, 0, sizeof a);
    a.sa_sigaction = on_crash;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&a.sa_mask);
    for (size_t i = 0; i < SDL_arraysize(signals); i++) sigaction(signals[i], &a, &signals_before[i]);
}
#endif

/* ---- frame times, and a thread that notices when there are none ---- */

static struct {
    Uint64 since, frame_from, stage_from;     /* ns */
    Uint64 all[LOG_STAGES], one[LOG_STAGES], worst;
    int frames, late, dry, slow;
} T;

void log_stage(LogStage s)
{
    Uint64 now = SDL_GetTicksNS();
    int was = SDL_GetAtomicInt(&stage);
    if (T.stage_from) T.one[was] += now - T.stage_from;
    T.stage_from = now;
    SDL_SetAtomicInt(&stage, s);
}

static size_t memory_used(void)
{
#ifdef _WIN32
    typedef struct { DWORD cb, faults; SIZE_T peak, now, a, b, c, d, page, peak_page; } Counters;
    typedef BOOL (WINAPI *Get)(HANDLE, Counters *, DWORD);
    Get get = (Get)(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo");
    Counters c = {.cb = sizeof c};
    return get && get(GetCurrentProcess(), &c, sizeof c) ? c.now >> 20 : 0;
#elif defined(__linux__)
    unsigned long size = 0, held = 0;
    FILE *f = fopen("/proc/self/statm", "r");
    if (f) { if (fscanf(f, "%lu %lu", &size, &held) != 2) held = 0; fclose(f); }
    return (size_t)(held * (unsigned long)sysconf(_SC_PAGESIZE) >> 20);
#else
    return 0;
#endif
}

static double ms(Uint64 ns) { return (double)ns / 1e6; }

static void perf_line(Uint64 now)
{
    double n = T.frames;
    if (T.frames)
        log_line("[perf] %.1f fps, %.1f ms a frame, worst %.1f; events %.2f, game %.2f, sound %.2f, picture %.2f, present %.2f, "
                 "waiting %.2f; %d late, %d over 100 ms, sound ran out %d times; %zu MB (%s)",
                 n / ((double)(now - T.since) / 1e9), ms(now - T.since) / n, ms(T.worst), ms(T.all[LOG_EVENTS]) / n, ms(T.all[LOG_GAME]) / n,
                 ms(T.all[LOG_SOUND]) / n, ms(T.all[LOG_PICTURE]) / n, ms(T.all[LOG_PRESENT]) / n, ms(T.all[LOG_WAIT]) / n, T.late, T.slow,
                 T.dry, memory_used(), where_now);
}

void log_frame(bool late, bool dry)
{
    log_stage(LOG_EVENTS);
    Uint64 now = T.stage_from, took = T.frame_from ? now - T.frame_from : 0;
    SDL_AddAtomicInt(&frames_done, 1);
    T.frame_from = now;
    if (!T.since) T.since = now;
    bool aside = T.one[LOG_ASIDE] > 0;
    if (took && !aside) {
        T.frames++;
        T.late += late;
        T.dry += dry;
        if (took > T.worst) T.worst = took;
        for (int i = 0; i < LOG_STAGES; i++) T.all[i] += T.one[i];
        if (took > 100000000 && ++T.slow <= 10)
            log_line("[slow] a frame took %.0f ms: events %.0f, game %.0f, sound %.0f, picture %.0f, present %.0f, waiting %.0f (%s)%s",
                     ms(took), ms(T.one[LOG_EVENTS]), ms(T.one[LOG_GAME]), ms(T.one[LOG_SOUND]), ms(T.one[LOG_PICTURE]),
                     ms(T.one[LOG_PRESENT]), ms(T.one[LOG_WAIT]), where_now, T.slow == 10 ? "; no more of these for now" : "");
    }
    memset(T.one, 0, sizeof T.one);
    if (now - T.since < 30000000000ull) return;
    perf_line(now);
    T.since = now;
    memset(T.all, 0, sizeof T.all);
    T.worst = 0;
    T.frames = T.late = T.dry = T.slow = 0;
}

static int SDLCALL watchdog(void *unused)
{
    (void)unused;
    int last = 0, told = 0;
    Uint64 since = SDL_GetTicksNS();
    bool said = false;
    for (;;) {
#ifdef _WIN32
        Sleep(50);
#else
        struct timespec t = {0, 50000000};
        nanosleep(&t, NULL);
#endif
        if (ended || direct) return 0;
        int n = SDL_GetAtomicInt(&frames_done), at = SDL_GetAtomicInt(&stage);
        Uint64 now = SDL_GetTicksNS();
        if (n != last || at == LOG_ASIDE) {
            if (said) log_line("[stall] it goes on, after about %.0f ms", ms(now - since));
            said = false;
            last = n;
            since = now;
        } else if (!said && now - since > 250000000 && told < 20) {
            said = true;
            told++;
            log_line("[stall] the game has stood still for %.0f ms, at: %s (%s)%s", ms(now - since), stage_names[at], where_now,
                     told == 20 ? "; no more of these" : "");
#ifdef _WIN32
            DWORD64 pcs[24];
            int c = main_calls(pcs, 24);
            char s[1500] = "";
            for (int i = 0; i < c; i++) {
                char p[MAX_PATH + 40];
                size_t l = strlen(s);
                place(p, sizeof p, pcs[i]);
                snprintf(s + l, sizeof s - l, " %s", p);
            }
            if (c) log_line("[stall] main thread:%s", s);
#endif
        }
    }
}

/* ---- the PC ---- */

#ifdef _WIN32
static bool registry(const char *key, const char *name, char *out, DWORD n)
{
    out[0] = 0;
    return RegGetValueA(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_SZ, NULL, out, &n) == ERROR_SUCCESS;
}
#endif

#ifdef __linux__
static void first_line_with(const char *file_name, const char *key, char *out, size_t n)
{
    char line[400];
    FILE *f = fopen(file_name, "r");
    while (f && fgets(line, sizeof line, f)) {
        if (strncmp(line, key, strlen(key))) continue;
        char *v = line + strlen(key);
        while (*v == ' ' || *v == '\t' || *v == ':' || *v == '=' || *v == '"') v++;
        v[strcspn(v, "\"\r\n")] = 0;
        snprintf(out, n, "%s", v);
        break;
    }
    if (f) fclose(f);
}
#endif

static void pc_lines(void)
{
    char os[300] = "?", cpu[200] = "?";
    double free_gb = 0;
#ifdef _WIN32
    typedef LONG (WINAPI *Version)(OSVERSIONINFOW *);
    static const char nt[] = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    OSVERSIONINFOW v = {.dwOSVersionInfoSize = sizeof v};
    Version version = (Version)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");
    char name[60] = "";
    if (version) version(&v);
    registry(nt, "DisplayVersion", name, sizeof name);
    bool wine = GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") != NULL;
    snprintf(os, sizeof os, "Windows %s %s (build %lu)%s", v.dwBuildNumber >= 22000 ? "11" : v.dwMajorVersion == 10 ? "10" : "older than 10",
             name, (unsigned long)v.dwBuildNumber, wine ? ", in Wine or Proton" : "");
    registry("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", cpu, sizeof cpu);
    MEMORYSTATUSEX m = {.dwLength = sizeof m};
    if (GlobalMemoryStatusEx(&m)) free_gb = (double)m.ullAvailPhys / (1u << 30);
#elif defined(__APPLE__)
    char ver[40] = "?", model[60] = "?";
    size_t a = sizeof ver, b = sizeof model, c = sizeof cpu;
    sysctlbyname("kern.osproductversion", ver, &a, NULL, 0);
    sysctlbyname("hw.model", model, &b, NULL, 0);
    sysctlbyname("machdep.cpu.brand_string", cpu, &c, NULL, 0);
    snprintf(os, sizeof os, "macOS %s on a %s", ver, model);
#else
    char pretty[120] = "Linux", board[60] = "", mem[60] = "";
    struct utsname u;
    first_line_with("/etc/os-release", "PRETTY_NAME", pretty, sizeof pretty);
    first_line_with("/sys/devices/virtual/dmi/id/product_name", "", board, sizeof board);
    first_line_with("/proc/cpuinfo", "model name", cpu, sizeof cpu);
    first_line_with("/proc/meminfo", "MemAvailable", mem, sizeof mem);
    free_gb = atof(mem) / (1 << 20);
    snprintf(os, sizeof os, "%s, kernel %s%s%s", pretty, uname(&u) ? "?" : u.release,
             !strcmp(board, "Jupiter") ? ", a Steam Deck LCD" : !strcmp(board, "Galileo") ? ", a Steam Deck OLED" : "",
             SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY") ? ", under gamescope" : "");
#endif
    char left[40] = "";
    size_t n = strlen(cpu);
    while (n && cpu[n - 1] == ' ') cpu[--n] = 0;
    if (free_gb > 0) snprintf(left, sizeof left, ", %.1f GB free", free_gb);
    log_line("[pc] %s", os);
    log_line("[pc] %s, %d threads%s; %.1f GB of memory%s", cpu, SDL_GetNumLogicalCPUCores(), SDL_HasAVX2() ? ", AVX2" : "",
             SDL_GetSystemRAM() / 1024.0, left);
}

static void gpu_lines(SDL_Renderer *ren)
{
    const char *api = SDL_GetRendererName(ren);
    int vsync = 0;
    SDL_GetRenderVSync(ren, &vsync);
    log_line("[gpu] drawn with %s, V-Sync %s", api ? api : "?", vsync == 1 ? "on" : vsync == SDL_RENDERER_VSYNC_ADAPTIVE ? "adaptive" : "off");
#ifdef _WIN32
    DISPLAY_DEVICEA d = {.cb = sizeof d};
    for (DWORD i = 0; EnumDisplayDevicesA(NULL, i, &d, 0); i++) {
        static const char root[] = "\\Registry\\Machine\\";
        char driver[60] = "?", date[40] = "";
        if (!(d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) || !(d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)) continue;
        if (!_strnicmp(d.DeviceKey, root, sizeof root - 1)) {
            registry(d.DeviceKey + sizeof root - 1, "DriverVersion", driver, sizeof driver);
            registry(d.DeviceKey + sizeof root - 1, "DriverDate", date, sizeof date);
        }
        log_line("[gpu] %s, driver %s %s", d.DeviceString, driver, date);
    }
#endif
    if (api && !strncmp(api, "opengl", 6)) {
        typedef const unsigned char *(SDLCALL *GetString)(unsigned);
        GetString get = (GetString)(void *)SDL_GL_GetProcAddress("glGetString");
        if (get) {
            const char *r = (const char *)get(0x1F01), *v = (const char *)get(0x1F02);      /* GL_RENDERER, GL_VERSION */
            log_line("[gpu] %s, %s", r ? r : "?", v ? v : "?");
        }
    }
#ifdef __linux__
    else
        for (int i = 0; i < 4; i++) {
            char f[80], maker[20] = "", id[20] = "";
            snprintf(f, sizeof f, "/sys/class/drm/card%d/device/vendor", i);
            first_line_with(f, "", maker, sizeof maker);
            snprintf(f, sizeof f, "/sys/class/drm/card%d/device/device", i);
            first_line_with(f, "", id, sizeof id);
            if (maker[0]) log_line("[gpu] card %d: %s:%s", i, maker, id);
        }
#endif
}

void log_display(SDL_Window *win, SDL_Renderer *ren)
{
    static char said[300], seen[300];
    static Uint64 since;
    char s[300];
    int w = 0, h = 0;
    SDL_DisplayID d = SDL_GetDisplayForWindow(win);
    const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(d);
    SDL_GetWindowSizeInPixels(win, &w, &h);
    snprintf(s, sizeof s, "%s, %dx%d on a %dx%d screen (%s), %.0f Hz, scale %.2f%s%s",
             SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN ? "fullscreen" : "a window", w, h,
             m ? (int)((float)m->w * m->pixel_density + 0.5f) : 0, m ? (int)((float)m->h * m->pixel_density + 0.5f) : 0,
             device_name(SDL_GetDisplayName(d)), m ? m->refresh_rate : 0, SDL_GetWindowDisplayScale(win),
             SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS ? "" : ", not in front",
             SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED ? ", minimized" : "");
    Uint64 now = SDL_GetTicks();
    if (strcmp(s, seen)) {
        strcpy(seen, s);
        since = now;
    }
    if (!said[0]) gpu_lines(ren);
    else if (!strcmp(s, said) || now - since < 500) return;
    strcpy(said, s);
    log_line("[display] %s", s);
}

void log_audio(SDL_AudioStream *audio)
{
    if (!audio) {
        log_line("[audio] no sound: %s", SDL_GetError());
        return;
    }
    SDL_AudioDeviceID d = SDL_GetAudioStreamDevice(audio);
    SDL_AudioSpec s = {0};
    int frames = 0;
    SDL_GetAudioDeviceFormat(d, &s, &frames);
    log_line("[audio] %s: %s, %d Hz, %d channels, %d frames at a time", SDL_GetCurrentAudioDriver(), device_name(SDL_GetAudioDeviceName(d)),
             s.freq, s.channels, frames);
}

void log_gamepad(SDL_JoystickID id, bool came)
{
    SDL_Gamepad *g = came ? SDL_GetGamepadFromID(id) : NULL;
    if (!came) {
        log_line("[input] a controller went (%u)", (unsigned)id);
        return;
    }
    SDL_JoystickConnectionState c = g ? SDL_GetGamepadConnectionState(g) : SDL_JOYSTICK_CONNECTION_UNKNOWN;
    log_line("[input] a controller came (%u): %s, %04X:%04X, %s, %s%s%s", (unsigned)id, device_name(SDL_GetGamepadNameForID(id)),
             SDL_GetGamepadVendorForID(id), SDL_GetGamepadProductForID(id), SDL_GetGamepadStringForType(SDL_GetRealGamepadTypeForID(id)),
             c == SDL_JOYSTICK_CONNECTION_WIRED ? "wired" : c == SDL_JOYSTICK_CONNECTION_WIRELESS ? "wireless" : "connection not told",
             g && SDL_GetGamepadSteamHandle(g) ? ", through Steam Input" : "", g ? "" : ", NOT OPENED");
}

/* ---- the settings ---- */

/* the value of a line's key in another settings.ini; its length, or -1 */
static int value_of(const char *text, const char *key, size_t kn, const char **v)
{
    for (const char *l = text; l && *l; l = strchr(l, '\n'), l = l ? l + 1 : NULL)
        if (!strncmp(l, key, kn) && !strncmp(l + kn, " = ", 3)) {
            *v = l + kn + 3;
            return (int)strcspn(*v, "\r\n");
        }
    return -1;
}

void log_settings(const char *defaults, const char *before, const char *now)
{
    char s[1500] = "";
    const char *other = before ? before : defaults;
    for (const char *l = now; l && *l; l = strchr(l, '\n'), l = l ? l + 1 : NULL) {
        const char *eq = strstr(l, " = "), *end = l + strcspn(l, "\r\n"), *was = "", *v;
        if (*l == '#' || !eq || eq > end) continue;
        size_t kn = (size_t)(eq - l), n = strlen(s);
        int vn = (int)(end - eq - 3), wn = value_of(other, l, kn, &was);
        v = eq + 3;
        if (wn == vn && !strncmp(v, was, (size_t)vn)) continue;
        bool own = !strncmp(l, "ra_user", 7) || !strncmp(l, "ra_token", 8) || !strncmp(l, "disc_", 5);
        if (own) snprintf(s + n, sizeof s - n, "%s%.*s %s", n ? ", " : "", (int)kn, l, vn ? "is set" : "is empty");
        else if (before) snprintf(s + n, sizeof s - n, "%s%.*s %.*s -> %.*s", n ? ", " : "", (int)kn, l, wn < 0 ? 0 : wn, was, vn, v);
        else snprintf(s + n, sizeof s - n, "%s%.*s %.*s", n ? ", " : "", (int)kn, l, vn, v);
    }
    if (before) { if (s[0]) log_line("[settings] changed: %s", s); }
    else log_line("[settings] %s%s", s[0] ? "not as they come: " : "all as they come", s);
}

void log_where(const char *where, const char *detail)
{
    snprintf(where_detail, sizeof where_detail, "%s", detail);
    if (!strcmp(where, where_now)) return;
    snprintf(where_now, sizeof where_now, "%s", where);
    log_line("[state] %s (%s)", where, detail);
}

/* ---- the start and the end ---- */

static void program_lines(const char *dir)
{
    const char *base = SDL_GetBasePath(), *l = SDL_getenv("RECOMPLAUNCHER_VERSION"), *package = "the Windows folder";
    char cache[1200], user[1200];
    SDL_PathInfo info;
    snprintf(cache, sizeof cache, "%sCMakeCache.txt", base ? base : "");
    bool source = SDL_GetPathInfo(cache, &info);
#ifdef __APPLE__
    package = "the Mac app";
#elif !defined(_WIN32)
    package = rondo_appimage() ? "the AppImage" : "a Linux folder";
#endif
    log_line("[version] RondoRecomp " RONDO_VERSION ", " RONDO_COMMIT ", built " __DATE__ ", %s %s, %s", SDL_GetPlatform(),
#if defined(__aarch64__)
             "arm64",
#else
             "x86-64",
#endif
             source ? "built from source" : package);
    bool steam = SDL_getenv("SteamGameId") || SDL_getenv("SteamAppId") || SDL_getenv("SteamOverlayGameId") || SDL_getenv("SteamClientLaunch");
    log_line("[version] started %s%s%s", rondo_launcher() ? "by RecompLauncher " : steam ? "from Steam" : "by itself", rondo_launcher() && l ? l : "",
             rondo_launcher() && steam ? ", from Steam" : "");
    rondo_user_dir(user, sizeof user);
    size_t n = strlen(user);
    log_line("[version] in %s, profile in %s (%s)", base ? base : "?", dir, SDL_getenv("RONDORECOMP_PROFILE") ? "RONDORECOMP_PROFILE"
             : !strncmp(dir, user, n) ? "portable" : "the player's own folder");
    log_line("[log] %s (the newest %d are kept; one without \"exit:\" at its end is of a game that crashed or was stopped)", path, KEEP);
}

static int SDLCALL newest_first(const void *a, const void *b) { return strcmp(*(char *const *)b, *(char *const *)a); }

static void open_file(const char *dir)
{
    char logs[1100];
    SDL_DateTime t = {0};
    SDL_Time now = 0;
    snprintf(logs, sizeof logs, "%slogs", dir);
    SDL_CreateDirectory(logs);
    int n = 0;
    char **old = SDL_GlobDirectory(logs, PREFIX "*.log", 0, &n);
    if (old) {
        SDL_qsort(old, (size_t)n, sizeof *old, newest_first);
        for (int i = KEEP - 1; i < n; i++) {
            char p[1500];
            snprintf(p, sizeof p, "%s/%s", logs, old[i]);
            SDL_RemovePath(p);
        }
        SDL_free(old);
    }
    SDL_GetCurrentTime(&now);
    SDL_TimeToDateTime(now, &t, true);
    for (int i = 1; i < 10; i++) {            /* (two starts in a second) */
        char more[8] = "";
        if (i > 1) snprintf(more, sizeof more, "_%d", i);
        snprintf(path, sizeof path, "%s/" PREFIX "%04d-%02d-%02d_%02d-%02d-%02d%s.log", logs, t.year, t.month, t.day, t.hour, t.minute, t.second, more);
#ifdef _WIN32
        wchar_t w[1200];
        if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1200)) break;
        file = CreateFileW(w, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) return;
        if (GetLastError() != ERROR_FILE_EXISTS) break;
#else
        file = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_CLOEXEC, 0644);
        if (file >= 0) return;
        if (errno != EEXIST) break;
#endif
    }
    path[0] = 0;
}

static void at_exit(void) { log_end("the program ended"); }

#ifdef _WIN32
static void no_report(const wchar_t *a, const wchar_t *b, const wchar_t *c, unsigned d, uintptr_t e)
{
    (void)a; (void)b; (void)c; (void)d; (void)e;
}

/* a file, a pipe or a console: worth the lines; not NUL, not nothing */
static bool takes_lines(HANDLE h)
{
    DWORD mode, t = !h || h == INVALID_HANDLE_VALUE || h == (HANDLE)(intptr_t)-2 ? FILE_TYPE_UNKNOWN : GetFileType(h);
    return t == FILE_TYPE_DISK || t == FILE_TYPE_PIPE || (t == FILE_TYPE_CHAR && GetConsoleMode(h, &mode));
}

static HANDLE handle_of(FILE *f)
{
    int fd = _fileno(f);
    return fd >= 0 ? (HANDLE)_get_osfhandle(fd) : INVALID_HANDLE_VALUE;
}

static bool pipe_in(void)
{
    HANDLE r, w, err = handle_of(stderr), out = handle_of(stdout), me = GetCurrentProcess();
    if (!CreatePipe(&r, &w, NULL, 1 << 20)) return false;
    if (takes_lines(err)) DuplicateHandle(me, err, me, &before_err, 0, FALSE, DUPLICATE_SAME_ACCESS);
    stdout_too = !takes_lines(out);
    /* (a windowed program has no stderr to begin with) */
    if (_fileno(stderr) < 0 && !freopen("NUL", "w", stderr)) return false;
    if (stdout_too && _fileno(stdout) < 0 && !freopen("NUL", "w", stdout)) stdout_too = false;
    int fd = _open_osfhandle((intptr_t)w, _O_WRONLY | _O_BINARY);
    err_fd = _fileno(stderr);
    out_fd = _fileno(stdout);
    if (fd < 0 || _dup2(fd, err_fd)) return false;
    if (stdout_too && _dup2(fd, out_fd)) stdout_too = false;
    _close(fd);
    _setmode(err_fd, _O_BINARY);
    setvbuf(stderr, NULL, _IONBF, 0);
    SetStdHandle(STD_ERROR_HANDLE, (HANDLE)_get_osfhandle(err_fd));
    if (stdout_too) {
        _setmode(out_fd, _O_BINARY);
        setvbuf(stdout, NULL, _IONBF, 0);
        SetStdHandle(STD_OUTPUT_HANDLE, (HANDLE)_get_osfhandle(out_fd));
    }
    from_pipe = r;
    return true;
}
#else
static bool takes_lines(int fd)
{
    struct stat s, null;
    return !fstat(fd, &s) && !(S_ISCHR(s.st_mode) && !stat("/dev/null", &null) && s.st_rdev == null.st_rdev);
}

static bool pipe_in(void)
{
    int p[2];
    if (pipe(p)) return false;
    fcntl(p[0], F_SETFD, FD_CLOEXEC);
    before_err = takes_lines(2) ? fcntl(2, F_DUPFD_CLOEXEC, 3) : -1;
    stdout_too = !takes_lines(1);
    before_out = -1;
    dup2(p[1], 2);
    if (stdout_too) dup2(p[1], 1);
    if (p[1] > 2) close(p[1]);
    setvbuf(stderr, NULL, _IONBF, 0);
    from_pipe = p[0];
    return true;
}
#endif

void log_start(const char *dir)
{
    if (on) return;
    t0 = SDL_GetTicksNS();
    hide_home();
    open_file(dir);
#ifdef _WIN32
    _invalid_parameter_handler was = _set_invalid_parameter_handler(no_report);
#endif
    on = path[0] && pipe_in();
#ifdef _WIN32
    _set_invalid_parameter_handler(was);
#endif
    if (on) {
        SDL_Thread *t = SDL_CreateThread(writer, "log", NULL);
        if (t) SDL_DetachThread(t);
        else on = false;
    }
    SDL_SetLogOutputFunction(sdl_line, NULL);
    watch_crashes();
    atexit(at_exit);
    program_lines(dir);
    pc_lines();
    SDL_Thread *w = on ? SDL_CreateThread(watchdog, "log's watchdog", NULL) : NULL;
    if (w) SDL_DetachThread(w);
}

void log_end(const char *how)
{
    if (!on || ended || direct) return;
    unsigned s = (unsigned)since_start();
    if (T.since) perf_line(T.frame_from);     /* (since the last of them) */
    log_line("exit: %s, after %u:%02u:%02u", how, s / 3600, s / 60 % 60, s % 60);
    ended = true;
    wait_for_writer(1000);
    /* what may start in this program's place (Setup, a new version) gets the stderr that was there before */
#ifdef _WIN32
    int nul = _open("NUL", _O_WRONLY), old = before_err ? _open_osfhandle((intptr_t)before_err, _O_WRONLY | _O_BINARY) : -1;
    if (old >= 0 || nul >= 0) _dup2(old >= 0 ? old : nul, err_fd);
    if (stdout_too && nul >= 0) _dup2(nul, out_fd);
    SetStdHandle(STD_ERROR_HANDLE, (HANDLE)_get_osfhandle(err_fd));
    if (stdout_too) SetStdHandle(STD_OUTPUT_HANDLE, (HANDLE)_get_osfhandle(out_fd));
#else
    int null = open("/dev/null", O_WRONLY | O_CLOEXEC);
    if (before_err >= 0 || null >= 0) dup2(before_err >= 0 ? before_err : null, 2);
    if (stdout_too && null >= 0) dup2(null, 1);
#endif
}
