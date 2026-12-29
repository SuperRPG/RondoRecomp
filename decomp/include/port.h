/* The decompiled code in the running port. */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

/* For pce_set_program(): the game, from the moment the machine first waits for a picture's end. */
extern const PceProgram decomp_program;
/* Told of the game's frames: one starts, before it reads the pads; it is done. */
extern void (*decomp_frame)(Pce *p, bool starts);
/* For the tools: any of the game's functions starts. */
extern void (*decomp_enters)(int function);
/* For tools/lockstep.c --times: told of each function that has run by itself, or as an object's work, how often it went to
 * memory and the cycles its block transfers take; of the objects' loop, what is its own. */
extern void (*decomp_took)(int function, long accesses, long transfers);
enum { DECOMP_BETWEEN = -1, DECOMP_SPLIT = -2 };       /* in the place of a function: what is done between those that are timed; in a split's interrupt */
extern bool decomp_slows;          /* the code takes about the time the original took: the game slows down where it did.
                                    * Off: only the System Card's calls take any */
/* Set: asked at each word an object, in `slot`, writes to the background map (`wide` by `high` cells) at mx, my; true:
 * it doesn't go there. */
extern bool (*decomp_object_draws)(int slot, int mx, int my, int wide, int high, uint16_t entry);
