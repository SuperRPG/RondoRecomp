/* The loop over the objects, for the running port (port.c), which may have to stop it before one. */
#pragma once

#include "game.h"

enum { OBJECTS_START = 0x10, OBJECTS_END = 0x58 };

/* From slot x on (which has moved with the background already, if `moved`). Gives back OBJECTS_END, or the slot whose work
 * object_works, where it is set, has turned down. */
u8 objects_from(u8 x, bool moved, u8 *r_y);
extern bool (*object_works)(u8 x, Regs *r);
extern long objects_took;
extern u8 object_at_work;          /* the slot whose turn it is, or was last */            /* cycles, in the original: the loop's own, and what object_works adds */

void f_70_A000_d30f(u8 *r_y);
