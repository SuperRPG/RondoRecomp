/* Along the wall to the castle's gate: the torches on their pillars, and what locks the hero in with the wyvern
 * (wyvern_s1.c) at the wall's end. */
#include "../level/rooms.h"

enum { TORCH_FLAME = 0x9C, SCENERY = 0xA0 };                 /* kinds */

/* A weapon breaks it, and it leaves what the room's list says. */
void gate_torch_works(u8 x)
{
    u8 flame;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 7;
        obj.picture[x] = 0x12;
        obj.box_h[x] = 0x14;
        return;
    }
    animate(x, 0xB136);
    if (obj.hit_by[x] < 5) return;
    mark_gone(x);
    obj.kind[x] = obj.param[x];
    obj.v11[x] = 0x10;
    obj.state[x] = 0;
    if (!free_slot_from_50(&flame)) return;
    object_make(TORCH_FLAME, x, flame);
    obj.speed_y[flame] = -6;                                 /* to the torch's top, at once */
    object_moves_y(flame);
    obj.speed_y[flame] = 0;
}

/* When the last screen is reached there is no way back, the music fades, and the castle behind the wall is taken
 * away: its objects, and what of it the background shows. */
void gate_room_locks(u8 x)
{
    enum { LAST_PAGE = 2, CASTLE_LAYER = 2 };
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (layers.x_page[0] != LAST_PAGE) return;
    layers.first_page[0] = LAST_PAGE;
    for (u8 slot = 0x10; slot < 0x54; slot++) {
        if (obj.kind[slot] == SCENERY && (obj.layer[slot] & 0x0F) == CASTLE_LAYER) object_clear(slot);
    }
    game.flags |= MUSIC_IS_OVER;
    play_sound(CHIP_MUSIC_FADES);
    draw_picture(0, 0);
    object_clear(x);
}
