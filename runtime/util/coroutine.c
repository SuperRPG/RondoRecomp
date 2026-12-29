/* See coroutine.h. Windows has them, as fibers. Elsewhere the stack is changed here: what a function has to keep for its
 * caller goes onto its own, and what the other kept there comes back. */
#include "coroutine.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum { STACK = 1 << 20 };

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

struct Coroutine { void *fiber; void (*run)(void); };
static void *back;

static void WINAPI start(void *c) { ((Coroutine *)c)->run(); }

Coroutine *coroutine_new(void (*run)(void))
{
    Coroutine *c = malloc(sizeof *c);
    if (!c) return NULL;
    c->run = run;
    c->fiber = CreateFiberEx(1 << 16, STACK, FIBER_FLAG_FLOAT_SWITCH, start, c);
    if (!c->fiber) { free(c); return NULL; }
    return c;
}

void coroutine_enter(Coroutine *c)
{
    back = IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiberEx(NULL, FIBER_FLAG_FLOAT_SWITCH);
    SwitchToFiber(c->fiber);
}

void coroutine_leave(void) { SwitchToFiber(back); }

void coroutine_delete(Coroutine *c)
{
    if (!c) return;
    DeleteFiber(c->fiber);
    free(c);
}

#else

#ifdef __APPLE__
#define SYMBOL "_coroutine_switch"
#else
#define SYMBOL "coroutine_switch"
#endif
/* keeps this stack's end at `mine` and goes on with the other's */
void coroutine_switch(void **mine, void *other);

#if defined(__x86_64__)
enum { KEPT = 7, RETURNS_TO = 7 };              /* words, and which of them the switch returns to */
__asm__(
    ".text\n.globl " SYMBOL "\n.p2align 4\n" SYMBOL ":\n"
    "pushq %rbp\npushq %rbx\npushq %r12\npushq %r13\npushq %r14\npushq %r15\n"
    "subq $8, %rsp\nstmxcsr (%rsp)\nfnstcw 4(%rsp)\n"
    "movq %rsp, (%rdi)\nmovq %rsi, %rsp\n"
    "ldmxcsr (%rsp)\nfldcw 4(%rsp)\naddq $8, %rsp\n"
    "popq %r15\npopq %r14\npopq %r13\npopq %r12\npopq %rbx\npopq %rbp\nret\n");
#elif defined(__aarch64__)
enum { KEPT = 20, RETURNS_TO = 11 };
__asm__(
    ".text\n.globl " SYMBOL "\n.p2align 4\n" SYMBOL ":\n"
    "sub sp, sp, #160\n"
    "stp x19, x20, [sp]\nstp x21, x22, [sp, #16]\nstp x23, x24, [sp, #32]\nstp x25, x26, [sp, #48]\n"
    "stp x27, x28, [sp, #64]\nstp x29, x30, [sp, #80]\n"
    "stp d8, d9, [sp, #96]\nstp d10, d11, [sp, #112]\nstp d12, d13, [sp, #128]\nstp d14, d15, [sp, #144]\n"
    "mov x9, sp\nstr x9, [x0]\nmov sp, x1\n"
    "ldp x19, x20, [sp]\nldp x21, x22, [sp, #16]\nldp x23, x24, [sp, #32]\nldp x25, x26, [sp, #48]\n"
    "ldp x27, x28, [sp, #64]\nldp x29, x30, [sp, #80]\n"
    "ldp d8, d9, [sp, #96]\nldp d10, d11, [sp, #112]\nldp d12, d13, [sp, #128]\nldp d14, d15, [sp, #144]\n"
    "add sp, sp, #160\nret\n");
#else
#error "coroutine.c doesn't know this processor"
#endif

struct Coroutine { void *at, *stack; void (*run)(void); };
static void *back;
static Coroutine *entered;

static void start(void)
{
    entered->run();
    abort();
}

Coroutine *coroutine_new(void (*run)(void))
{
    Coroutine *c = malloc(sizeof *c);
    void *stack = malloc(STACK);
    if (!c || !stack) { free(c); free(stack); return NULL; }
    /* as if it had switched away right before `start`, its first function */
    uint64_t *end = (uint64_t *)(((uintptr_t)stack + STACK) & ~(uintptr_t)15) - 2;
    uint64_t *at = end - KEPT;
    for (int i = 0; i < KEPT + 2; i++) at[i] = 0;
    at[RETURNS_TO] = (uint64_t)(uintptr_t)start;
#if defined(__x86_64__)
    __asm__("stmxcsr %0\nfnstcw %1" : "=m"(((uint32_t *)at)[0]), "=m"(((uint32_t *)at)[1]));
#endif
    *c = (Coroutine){at, stack, run};
    return c;
}

void coroutine_enter(Coroutine *c)
{
    entered = c;
    coroutine_switch(&back, c->at);
}

void coroutine_leave(void) { coroutine_switch(&entered->at, back); }

void coroutine_delete(Coroutine *c)
{
    if (!c) return;
    free(c->stack);
    free(c);
}
#endif
