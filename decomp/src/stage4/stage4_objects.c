/* What is left of stage 4's objects: the way into those whose code is in other banks, the spikes at the bottom of the
 * pits, the wheel at the top of the stone balls' shaft, and two that are never seen: where one part of the stage ends
 * and the next begins, and exits by stairs to the rooms from 16 on. */
#include "objects.h"

/* ---- code in other banks: it comes into window 6, or 4, for as long as it runs ---- */

enum { BALLS_AND_STAIRS = 4, WALL = 0x0C, CHAINS_AND_ITEMS = 0x19 };         /* banks of the area */

void bank_in_objects(void)
{
    set_bank(6, game.first_bank + 9);
}

void buried_item_s4_in_bank(u8 x)
{
    set_bank(6, game.first_bank + CHAINS_AND_ITEMS);
    buried_item_s4_works(x);
    bank_in_objects();
}

void chained_ball_in_bank(u8 x)
{
    set_bank(6, game.first_bank + CHAINS_AND_ITEMS);
    chained_ball_works(x);
    bank_in_objects();
}

void chain_link_in_bank(u8 x)
{
    set_bank(6, game.first_bank + CHAINS_AND_ITEMS);
    chain_link_works(x);
    bank_in_objects();
}

void powder_keg_in_bank(u8 x)
{
    set_bank(6, game.first_bank + WALL);
    powder_keg_works(x);
    bank_in_objects();
}

void falling_stairs_in_bank(u8 x)
{
    set_bank(4, game.first_bank + BALLS_AND_STAIRS);
    falling_stairs_work(x);
    bank_in_tables();
}

void ball_carrier_in_bank(u8 x)
{
    set_bank(4, game.first_bank + BALLS_AND_STAIRS);
    ball_carrier_works(x);
    bank_in_tables();
}

void ball_lift_in_bank(u8 x)
{
    set_bank(4, game.first_bank + BALLS_AND_STAIRS);
    ball_lift_works(x);
    bank_in_tables();
}

void ball_room_in_bank(u8 x)
{
    set_bank(4, game.first_bank + BALLS_AND_STAIRS);
    ball_room_works(x);
    bank_in_tables();
}

/* ---- the scenery ---- */

/* The spikes themselves are the background's: this is only the box that hurts. */
void pit_spikes_s4_work(u8 x)
{
    if (obj.state[x] == 0) pit_spikes_s4_set_up(x);
}

void pit_spikes_s4_set_up(u8 x)
{
    object_set_up(x, NULL);
}

/* The ropes of the balls' platforms (stone_balls.c) run over it. */
void lift_wheel_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
    }
    animate(x, 0xBD3D);
}

/* ---- not to be seen ---- */

/* An exit by stairs as in level/room_change.c, but its room is one of 16 to 31: once it has unpacked its parameter it
 * is one of those. */
void stairs_exit_s4_set_up(u8 x)
{
    enum { STAIRS_EXIT = 0xBB, ROOMS_FROM = 0x10 };

    object_set_up(x, NULL);
    obj.side[x] += 0x80;
    obj.v1[x] = (obj.param[x] & 0x0F) | ROOMS_FROM;          /* the room */
    obj.v2[x] = obj.param[x] >> 6;                           /* the entrance there */
    obj.timer[x] = obj.param[x] >> 4 & 3;                    /* on which flight the hero has to be */
    obj.kind[x] = STAIRS_EXIT;
}

/* It decides which part of the stage this is, by the side of it that the hero is on. The other sort does so once, for
 * a hero who has come into the third part by the stairs: that part's ground has to be loaded then. */
void part_border_s4_works(u8 x)
{
    enum { THIRD_PART = 2, SHAPE_LISTS = 0x9CEB };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.param[x] == 0) {
        game.part = rd(0xB0E4 + (way_to_hero(x) & 1));
        return;
    }
    game.part = THIRD_PART;
    shapes_set_up(SHAPE_LISTS);
    game.room_before = 2;
    object_clear(x);
}
