/* The music driver's command reader. */
#include "game.h"
#include "lifted.h"

/* Reads a channel's commands up to the next note. Returns true at the end of the channel's data. */
bool f_76_B645_1a7b(u8 x)
{
    enum { FIRST_SPECIAL = 0xE2, HANDLERS = 0xB7C2 };
    for (;;) {
        f_76_B6A3_ee3a(x);
        u8 command = B_22E2;
        if (command >= FIRST_SPECIAL) {
            /* the table holds the handlers' addresses less one: the original gets there with RTS */
            u8 at = (u8)((command - FIRST_SPECIAL) * 2);
            Regs r = call_regs((u16)((rd(HANDLERS + at) | rd(HANDLERS + 1 + at) << 8) + 1), (Regs){.x = B_2052});
            if (r.leave) return true;                        /* the end of the data (or of a part played by itself) */
            x = r.x;
        } else if (command == 0xE0) {
            f_75_8AB0_9060(x);
            break;
        } else if (command == 0xE1) {
            f_75_8ACB_1da1(x);
            break;
        } else if (command >= 0x70) {
            A_25C8[x] = command & 0x0F;
        } else if (command >= 0x60) {
            A_25C0[x] = command & 0x0F;
        } else {
            A_2550[x] = 0;
            B_22E4 = A_25C0[x];
            B_22E5 = A_25C8[x];
            f_75_8610_e075(x);
            break;
        }
    }
    f_75_85FC_7c91(x);
    return false;
}
