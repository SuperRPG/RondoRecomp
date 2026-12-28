/* The walk along a room's list of what appears in it. A line runs 320 pixels ahead of the camera's left edge and one 64
 * behind it; whatever lies where a line passes is made or done (spawn.c has the lines and what the list looks like,
 * records.c what its records do). The list is sorted, so its pointer only goes on or back by a few records each time.
 *
 * What must not appear again has a bit in room_list.gone, by the number the record gives it. */
#include "objects.h"

enum { RECORD_SIZE = 10, LIST_END = 0xFFFF };       /* the place of a record before the first and after the last */

#define line PTR(tmp[4])
#define reach tmp[6]                                         /* how far the line has moved in this frame */
#define record PTR(arg[0])
#define place PTR(arg[2])                                    /* the record's */
#define distance PTR(arg[4])
/* the walk through all of a room: how many pixels are left, how far to go each time */
#define pixels_left (spare[0] << 8 | spare[1])
#define pixels_each (spare[3] << 8 | spare[2])

static void take_record(u16 at)
{
    SET16(arg[0], at);
    SET16(arg[2], rd16(at));
}

/* As a room starts: the line goes through it a pixel at a time. */
void list_scan_room(void)
{
    do {
        take_record(PTR(room_list.at[0]));
        if (pixels_each & 0x8000) list_scan_back();
        else list_scan_on();
        SET16(tmp[4], line + pixels_each);
        int left = pixels_left - 1;
        spare[1] = left;
        spare[0] = left >> 8;
    } while (pixels_left != 0);
}

/* The camera goes on: the records from here up to the line. */
void list_scan_on(void)
{
    for (;;) {
        list_distance();
        if (distance < reach) {
            list_does_record();
        } else if (place == LIST_END) {
            SET16(room_list.at[0], record - RECORD_SIZE);
            return;
        } else if (place >= line) {
            return;
        }
        take_record(record + RECORD_SIZE);
        SET16(room_list.at[0], record);
    }
}

/* It goes back: the records down to the line. */
void list_scan_back(void)
{
    for (;;) {
        list_distance();
        if (distance < reach) {
            list_does_record();
        } else if (place == LIST_END) {
            SET16(room_list.at[0], record + RECORD_SIZE);
            return;
        } else if (place < line) {
            return;
        }
        SET16(arg[0], record - RECORD_SIZE);
        if (rd(record + 1) & 0x80) return;
        SET16(room_list.at[0], record);
        take_record(record);
    }
}

void list_distance(void)
{
    SET16(arg[4], place >= line ? place - line : line - place);
}

/* An object from the list, unless its slot is taken: then it doesn't appear at all. */
void list_makes_object(void)
{
    if (obj.kind[tmp[0xB]] == 0) record_puts_object_anew();
}

/* ---- what doesn't appear again ---- */

/* The bit of a number in a row of bytes, and which byte it is in. */
u8 bit_of_number(u8 number, u8 *r_byte)
{
    if (r_byte) *r_byte = number >> 3;
    return 1 << (number & 7);
}

void mark_number_gone(u8 number)
{
    u8 byte;
    u8 bit = bit_of_number(number, &byte);
    room_list.gone[byte] |= bit;
}

/* The object itself knows whether it is one of those: bit 7 of its layer. */
void mark_gone(u8 x)
{
    if (obj.layer[x] & 0x80) mark_number_gone(obj.number[x]);
}
