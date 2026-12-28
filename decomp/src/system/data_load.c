/* Loading from the disc by lists: each group of data (a hero, a stage's code, a scene) has a list of commands that
 * says which records go to which banks, and what is to be done with them then.
 *
 *   00 b4 b5 b6     banks for windows 4, 5 and 6, counted from the game's first
 *   01-7F at n      n records, `at` records after the group's start, to one of a few addresses
 *   80, 82, 83      pictures: from the banks into video RAM
 *   81              what is at $C000 goes to window 5, into bank 4
 *   C0 low high     the list goes on there
 *   anything else   the end */
#include "disc.h"

enum { BANKS = 0, PICTURES = 0x80, MOVE_DOWN, PICTURES_OF_SCENE, PICTURES_2, GOES_ON_AT = 0xC0 };
enum { DESTINATIONS = 0x70F8, PICTURE_LISTS = 0x72C8 };      /* tables: where records go; lists for tiles_put_list */

/* tmp[]: where the group is on the disc, its number, and how far its list has been done. (tiles_put_list counts in
 * tmp[8], but only the last command of a list calls it.) */
#define group_entry tmp[0]
#define group_number tmp[2]
#define list_at tmp[8]

void data_load(u8 group)
{
    group_number = group;
    bios.al = group;
    bios.bl = DATA_BYTES;
    card_63();
    data_find_list();
}

void data_find_list(void)
{
    SET16(group_entry, DATA_LISTS + PTR(bios.cl));
    SET16(list_at, rd16(PTR(group_entry) + 3));
    data_list_goes_on();
}

/* Most scenes have a list of pictures of their own. */
static u8 scene_pictures(void)
{
    switch (group_number) {
    case DATA_MARIA_RESCUED: case DATA_ENDINGS: case DATA_ENDINGS + 2: case DATA_CAPTIVE: return 0x0C;
    case DATA_ANNETTE_RESCUED: return 0x06;
    case DATA_IRIS_RESCUED: return 0x0A;
    case DATA_TERA_RESCUED: return 0x08;
    case DATA_PROLOGUE + 1: return 0x0E;
    default: return 0x10;
    }
}

void data_list_goes_on(void)
{
    u8 command;
    while ((command = rd(PTR(list_at))) == GOES_ON_AT) SET16(list_at, rd16(PTR(list_at) + 1));
    switch (command) {
    case BANKS:
        for (int n = 0; n < 3; n++) set_window(4 + n, rd(PTR(list_at) + 1 + n));
        data_list_next(4);
        break;
    case PICTURES:
        pictures_unpack(0);
        pictures_unpack(4);
        data_list_next(1);
        break;
    case PICTURES_OF_SCENE:
        pictures_unpack(scene_pictures());
        data_list_next(1);
        break;
    case PICTURES_2:
        pictures_unpack(2);
        data_list_next(1);
        break;
    case MOVE_DOWN:
        set_window(5, EFFECTS);
        tii(0xC000, 0xA000, 0x1400);
        data_list_next(1);
        break;
    default:
        if (command < 0x80) data_read_into(command);
    }
}

void data_list_next(u8 bytes)
{
    SET16(list_at, PTR(list_at) + bytes);
    data_list_goes_on();
}

/* ---- reading, over and over until it works ---- */

void data_read_into(u8 destination)
{
    SET16(bios.bl, nth(DESTINATIONS, destination));
    data_read();
}

void data_read(void)
{
    enum { TO_ADDRESS = 1 };
    disc_place(PTR(group_entry));
    bios.dh = TO_ADDRESS;
    disc_place_moves(rd(PTR(list_at) + 1));
    bios.al = rd(PTR(list_at) + 2);
    data_is_read(card_3());
}

/* (After an error the original takes its number for the destination's.) */
void data_is_read(u8 error)
{
    if (error != 0) data_read_into(error);
    else data_list_next(3);
}

void pictures_unpack(u8 list)
{
    set_window(4, EFFECTS);
    SET16(arg[4], rd16(PICTURE_LISTS + list));
    tiles_put_list(0);
}
