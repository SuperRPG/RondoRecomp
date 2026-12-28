/* Dracula, the last boss. */
#include "objects.h"

enum { PLACES = 0xB305, FLOOR = 0x76, LIGHT = 0x26, LIGHT_SLOT = 0x18 };

/* Gone for a while (obj.v1): then the pillar of light he comes back in, at one of eight places on the screen. */
void count_is_away(u8 x)
{
    if (--obj.v1[x] != 0) return;
    random_next(NULL);
    obj.x[x] = rd(PLACES + (game.random & 7));
    if (view.arena) obj.x_page[x] = 0;               /* (4:3: he can't have left the screen) */
    obj.y[x] = FLOOR;
    object_clear_y(LIGHT_SLOT);
    object_make(LIGHT, x, LIGHT_SLOT);
    obj.v2[x]++;
    obj.step[x]++;
}
