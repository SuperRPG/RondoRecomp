/* decomp_call: for pce_set_native(). Runs the function at the machine's PC in C, if there is one and it
 * never waits, and returns from it: the cycles its System Card calls took, or -1: not run. Its own work
 * takes no time. */
#pragma once

#include "game.h"

int decomp_call(Pce *p);
