/* The decompiled code in the running port. */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

/* For pce_set_native(). Runs the function at the machine's PC in C, if there is one and it never waits, and
 * returns from it: the cycles it is to take, or -1: not run. */
int decomp_call(Pce *p);
/* For tools/lockstep.c --times: told of each function that has run by itself, or as an object's work, how often it went to
 * memory and the cycles its block transfers take; of the objects' loop, what is its own. */
extern void (*decomp_took)(int function, long accesses, long transfers);
extern bool decomp_slows;          /* the code takes about the time the original took: the game slows down where it did.
                                    * Off: only the System Card's calls take any */
extern bool decomp_in_play_only;   /* The intro, the story's scenes and the menus run on the machine. They go by its time:
                                    * pictures are loaded while voices play, and what is shown before them still needs
                                    * the video RAM they go to. */
/* Set: asked at each word an object, in `slot`, writes to the background map (`wide` by `high` cells) at mx, my; true:
 * it doesn't go there. */
extern bool (*decomp_object_draws)(int slot, int mx, int my, int wide, int high, uint16_t entry);
/* For pce_set_patch_hook(): what the host changes runs on the machine, as changed. bank -1: a state was restored. */
void decomp_patched(Pce *p, int bank, int off, int len, bool after);
