/* Stairs that come from above (stage 4). A hit on a certain spot of the room brings a switch up out of the floor;
 * when the hero has stood on that, they have to stay and look up for a while, and eleven steps drop in one after
 * another, the lowest first, each above and to the left of the one before. It is one object, which draws a step
 * into the map where it lands and falls again as the next. */
#include "../hero/hero.h"

enum { SWITCH_NUMBER = 0x7B };                               /* in room_list.gone, once it has been pressed */

#define steps_left obj.param
#define falls_in obj.timer                                   /* frames */

void falling_stairs_work(u8 x)
{
    /* 0 falling_stairs_set_up, 1 falling_stairs_wait, 2 falling_stairs_fall, 3 does_nothing */
    run_nth(0x92AE, obj.state[x], x);
}

void falling_stairs_set_up(u8 x)
{
    obj.flags[x] = 2;
    obj.sheet[x] = 6;
    obj.picture[x] = 0x63;
    obj.state[x]++;
}

void falling_stairs_wait(u8 x)
{
    u8 byte;

    u8 bit = bit_of_number(SWITCH_NUMBER, &byte);
    if ((room_list.gone[byte] & bit) == 0) return;
    scripted_pad[HERO] = UP;
    scripted_for[HERO] = 0xA0;
    obj.state[x]++;
}

void falling_stairs_fall(u8 x)
{
    if (falls_in[x] != 0) {
        falls_in[x]--;
        return;
    }
    object_moves_y(x);
    gravity_to_limit(x);
    u8 lands_at = rd(0x9340 + steps_left[x]);
    if (obj.y_page[x] != 0 || obj.y[x] < lands_at) return;
    obj.y[x] = lands_at;
    obj.y_part[x] = 0;
    play_sound(0x4A);
    falling_stairs_draw_step(x);
    steps_left[x]--;
    if ((s8)steps_left[x] < 0) {
        level_grid[0x34] = 8;                                /* the same part of the room, with stairs to walk on */
        mark_gone(x);
        object_clear(x);
        return;
    }
    falls_in[x] = rd(0x934B + steps_left[x]);
    obj.speed_x[x] = -8;
    object_moves_x(x);
    set_y(x, -0x0010);
}

static void put_tile(u16 tile)
{
    io_wr(0x0002, tile);
    io_wr(0x0003, tile >> 8);
}

void falling_stairs_draw_step(u8 x)
{
    u16 map_cell = nth(0x938F, steps_left[x]);
    vdc_step_1();
    vdc_select_write();
    put_tile(map_cell);
    vdc_select_data();
    put_tile(0x01CF);
    put_tile(0x017E);
}
