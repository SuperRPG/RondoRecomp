/* How the scenery's layers follow the camera: each goes half as fast as the one before it. */
#include <stdlib.h>

#include "view.h"
#include "lifted.h"

/* An open arena (view.h) stands still in the picture while the camera goes along with the hero, so its scenery has to
 * go as fast as the camera to stand still too. How far that has put a layer ahead of its place is made up for once
 * the fight is over: it goes slower than it would one way, faster the other, until it is where it belongs. */
static int with_the_picture(u8 x, u8 y, int before)
{
    static s16 more[8];                          /* than the layer would go in the 4:3 game, this frame */
    int *ahead = &LAYERS_AHEAD[y];
    int own = (x ? before - more[x] : before) >> 1, speed = own;
    if (view.held) {
        speed = before;
    } else if (*ahead) {
        speed += (*ahead > 0) == (own > 0) ? -own / 2 : own / 2;
        if (own && abs(speed - own) >= abs(*ahead)) speed = own - *ahead;
    }
    more[y] = speed - own;
    *ahead += more[y];
    return speed;
}

/* Layer y half as fast as layer x. */
bool f_6F_A132_c20a(u8 x, u8 y)
{
    int before = (s8)A_3E86[x] << 8 | A_3E7E[x];
    int speed = view.on ? with_the_picture(x, y, before) : before >> 1;
    A_3E86[y] = speed >> 8;
    A_3E7E[y] = speed;
    return before & 1;
}
