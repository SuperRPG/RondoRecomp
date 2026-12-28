/* The decompiled code in the running port. */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

/* For pce_set_native(). Runs the function at the machine's PC in C, if there is one and it never waits, and
 * returns from it: the cycles its System Card calls took, or -1: not run. Its own work takes no time. */
int decomp_call(Pce *p);
/* For pce_set_patch_hook(): what the host changes runs on the machine, as changed. bank -1: a state was restored. */
void decomp_patched(Pce *p, int bank, int off, int len, bool after);
