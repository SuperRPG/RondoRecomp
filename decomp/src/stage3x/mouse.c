/* A mouse in stage 3', before the staircase to the giant eye. It sits there and looks about; when the hero comes near,
 * it runs to its hole in a pillar and is gone. Who strikes it in time gets something: the fewer lives, the better. */
#include "objects.h"

enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { SMALL_FLAMES = 0x9B };                                /* a kind */

#define pillar obj.param                                     /* the slot of the piece of wall it runs behind */

static void starts_animation(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* The mouse becomes an item that hops up, and there are flames. */
static void mouse_is_struck(u8 x)
{
    enum { MOST_LIVES = 4, PRIZES = 0xC160 };                /* kinds, for 0 to 4 lives and more */
    u8 flames;

    mark_gone(x);
    obj.kind[x] = rd(PRIZES + (game.lives < MOST_LIVES ? game.lives : MOST_LIVES));
    obj.state[x] = 0;
    set_speed_x(x, 0);
    starts_animation(x);
    set_speed_y(x, -0x0500);
    obj.v11[x] = 0x16;                                       /* it cannot be hit for so long */
    if (free_slot_from_50(&flames)) object_make(SMALL_FLAMES, x, flames);
}

void mouse_works(u8 x)
{
    enum { SET_UP, SITS, HAS_SEEN_HERO, RUNS };

    if (obj.state[x] == SET_UP) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 1;
        obj.speed_x[x] = 4;
        return;
    }
    if (obj.hit_by[x] >= HIT_BY_WEAPON) {
        mouse_is_struck(x);
        return;
    }
    if (obj.state[x] == SITS) {
        mouse_sits(x);
        if ((s8)layers.x[0] >= 0) return;                    /* the camera is not halfway across the page yet */
        starts_animation(x);
        obj.state[x]++;
    }
    if (obj.state[x] == HAS_SEEN_HERO) {
        if (mouse_sits(x)) obj.state[x]++;                   /* it looks about to the end first */
        return;
    }
    animate(x, 0xC191);
    object_moves(x);
    if (obj.x[pillar[x]] == obj.x[x] || SEEN_PAGE(x) != 0) object_gone_for_good(x);
}

/* True when it has looked about once. */
bool mouse_sits(u8 x)
{
    return animation_ended(x, 0xC196);
}

/* The piece of the pillar before the mouse's hole, as a sprite: so the mouse runs behind it. It is there only as long
 * as the background has a certain tile there. (Where the hero comes in at the left, that part of the background isn't
 * drawn yet when the room's objects come, and this one is gone at once.) */
void wall_before_mouse_works(u8 x)
{
    enum { CELL = 0x05FB, WALL_TILE = 0x43 };                /* in the background's map */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 7;
    }
    vdc_select_read();
    io_wr(0x0002, CELL & 0xFF);
    io_wr(0x0003, CELL >> 8);
    vdc_select_data();
    u8 tile = io_rd(0x0002);
    io_read(0x0003);
    if (tile != WALL_TILE) object_gone_for_good(x);
}
