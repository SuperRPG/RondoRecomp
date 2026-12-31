/* A channel reads its commands (handlers.c has the list of them) up to its next note, or to its end. */
#include "objects.h"

enum { GATES = 0x60, VOLUMES = 0x70, REST = 0xE0, TIE = 0xE1, FIRST_SPECIAL = 0xE2 };
enum { HANDLERS = 0xB7C2 };                                  /* the routines for those from FIRST_SPECIAL on, less one */

/* True at the end of the channel's data. */
bool channel_reads(u8 x)
{
    for (;;) {
        command_read(x);
        u8 command = driver.command;
        if (command >= FIRST_SPECIAL) {
            Regs r = call_regs(nth(HANDLERS, command - FIRST_SPECIAL) + 1, (Regs){.x = driver.at_work});
            if (r.leave) return true;                        /* command_return */
        } else if (command == REST) {
            command_rest(x);
            break;
        } else if (command == TIE) {
            command_tie(x);
            break;
        } else if (command >= VOLUMES) {
            channel.usual_volume[x] = command & 0x0F;
        } else if (command >= GATES) {
            channel.usual_gate[x] = command & 0x0F;
        } else {
            channel.rests[x] = 0;
            driver.args[1] = channel.usual_gate[x];
            driver.args[2] = channel.usual_volume[x];
            note_set(x);
            break;
        }
    }
    channel_place_kept(x);
    return false;
}
