/* A second stack: what runs on it can stop anywhere, and go on from there later. */
#pragma once

typedef struct Coroutine Coroutine;

/* One that will do `run`, which must not return. NULL: no memory. */
Coroutine *coroutine_new(void (*run)(void));
/* Goes on with it, until it leaves. Not to be called by one itself. */
void coroutine_enter(Coroutine *c);
/* By the one that runs: back to where it was entered. */
void coroutine_leave(void);
/* Not the one that runs. What it was doing is simply dropped. */
void coroutine_delete(Coroutine *c);
