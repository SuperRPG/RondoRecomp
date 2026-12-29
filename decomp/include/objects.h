/* What the code of the objects is made of: their slots (ram.h: obj.kind[x], obj.state[x] and so on; slot HERO is the hero's),
 * and the routines nearly all of them use. */
#pragma once

#include "ram.h"
#include "view.h"
#include "functions.h"

enum { HERO = 0, OBJECTS_START = 0x10, SLOTS = 0x58 };

/* speeds and places as one number each: pixels in the high bytes, 256ths in the low one for speeds; places are whole pixels */
#define set_speed_x(slot, v) set_pair(&obj.speed_x[slot], &obj.speed_x_part[slot], v)
#define set_speed_y(slot, v) set_pair(&obj.speed_y[slot], &obj.speed_y_part[slot], v)
#define add_speed_x(slot, v) add_pair(&obj.speed_x[slot], &obj.speed_x_part[slot], v)
#define add_speed_y(slot, v) add_pair(&obj.speed_y[slot], &obj.speed_y_part[slot], v)
#define set_x(slot, v) set_pair(&obj.x_page[slot], &obj.x[slot], v)
#define set_y(slot, v) set_pair(&obj.y_page[slot], &obj.y[slot], v)
#define add_x(slot, v) add_pair(&obj.x_page[slot], &obj.x[slot], v)
#define add_y(slot, v) add_pair(&obj.y_page[slot], &obj.y[slot], v)
QUICK void set_pair(u8 *high, u8 *low, int value)
{
    *low = value;
    *high = value >> 8;
}
QUICK void add_pair(u8 *high, u8 *low, int value)
{
    set_pair(high, low, (*high << 8 | *low) + value);
}

/* the n-th of a table of routines, for the object: what it does in its state, mostly */
QUICK void run_nth(u16 table, u8 n, u8 x)
{
    call_at_x(go(nth(table, n)), x);
}

/* The next step of the animation at `pictures`: pairs of how long and which picture, 0 at the end, where it starts over.
 * True when it has gone on to another picture; animation_ended: at the end. */
QUICK bool animate(u8 x, u16 pictures)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, NULL);
}
QUICK bool animation_ended(u8 x, u16 pictures)
{
    bool ended;
    SET16(arg[0], pictures);
    animate_step(x, NULL, &ended);
    return ended;
}

/* ---- the loop over them (objects/update.c), for the running port (port.c), which has its own way to an object's work ---- */
extern bool (*object_works)(u8 x, Regs *r);          /* false: it does it as the original does */
extern long objects_took;          /* cycles, in the original: what object_works adds */
extern u8 object_at_work;          /* the slot whose turn it is, or was last */
