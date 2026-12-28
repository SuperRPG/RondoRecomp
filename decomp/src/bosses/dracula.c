/* Dracula, the last boss. */
#include "view.h"
#include "lifted.h"

enum { PLACES = 0xB305, FLOOR = 0x76, LIGHT = 0x26, LIGHT_SLOT = 0x18 };

/* Gone for a while (A_3510): then the pillar of light he comes back in, at one of eight places on the screen. */
void f_70_B2DE_fd5d(u8 x)
{
    if (--A_3510[x] != 0) return;
    f_69_5A9A_c478(NULL);
    A_2BC8[x] = rd(PLACES + (B_2023 & 7));
    if (view.arena) A_2B70[x] = 0;               /* (4:3: he can't have left the screen) */
    A_2CD0[x] = FLOOR;
    f_69_405D_7b08(LIGHT_SLOT);
    f_6A_615C_0cc6(LIGHT, x, LIGHT_SLOT);
    A_3568[x]++;
    A_2800[x]++;
}
