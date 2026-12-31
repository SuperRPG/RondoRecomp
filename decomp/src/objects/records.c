/* What the records of a room's list do when the camera gets to them (spawn.c finds them and calls these by the
 * record's type): colors begin to move, tiles are put or loaded, an object goes or comes again, or something of
 * the room's own happens.
 *
 * The record is in the scratch bytes from its third byte on: tmp[8] type, tmp[9] and tmp[0xA] the other coordinate
 * or two bytes of its own, and then as below. arg[2] and arg[3] are the place on the way through the room. */
#include "objects.h"

#define record_effect tmp[9]
#define record_line tmp[0xA]
#define record_slot tmp[0xB]
#define record_kind tmp[0xC]
#define record_param tmp[0xD]
#define record_layer tmp[0xE]                                /* bit 7: made only once */
#define record_number tmp[0xF]                               /* its bit among what doesn't come any more */

enum { ONLY_ONCE = 0x80 };
/* room_list.way, the way through the room: down, or across; or across with the list's heights as on the screen */
enum { DOWN = 1, ACROSS_ON_SCREEN = 2 };

void record_was_for_once(void)
{
    if (record_layer & ONLY_ONCE) mark_number_gone(record_number);
}

void record_starts_colors(void)
{
    colors_animate(record_effect, record_line);
    record_was_for_once();
}

/* Only for what is in the first picture of the room. */
void record_puts_tiles(void)
{
    if (game.room_starts == 0) return;
    tiles_put(record_effect, record_line);
    record_was_for_once();
}

void record_copies_tiles(void)
{
    tiles_copy(record_effect, record_line);
    record_was_for_once();
}

void record_removes_object(void)
{
    object_clear(tmp[9]);
    record_was_for_once();
}

/* An object that takes the slot from whatever is in it, unless that is itself. */
void record_puts_object_anew(void)
{
    u8 x = record_slot;
    if (obj.kind[x] != 0 && obj.number[x] == record_number) return;
    object_clear(x);
    obj.kind[x] = record_kind;
    int along = PTR(arg[2]), other = PTR(tmp[9]);
    int camera_x = layers.x_page[0] << 8 | layers.x[0];
    if (room_list.way == DOWN) {
        set_y(x, along - (layers.y_page[0] << 8 | layers.y[0]));
        set_x(x, other - camera_x);
    } else {
        set_x(x, along - camera_x);
        set_y(x, other - (layers.y_page[0] << 8 | layers.list_y));
        if (room_list.way != ACROSS_ON_SCREEN) {
            tmp[9] = (s8)layers.y[0] < 0 ? 0xFF : 0;
            add_y(x, -(tmp[9] << 8 | layers.y[0]));
        }
    }
    obj.param[x] = record_param;
    obj.layer[x] = record_layer;
    obj.number[x] = record_number;
}

/* Something of the room's own: the routine at tmp[9]. */
void record_starts_event(void)
{
    record_calls_event();
    record_was_for_once();
}

void record_calls_event(void)
{
    call_at_axyc(PTR(tmp[9]), LEFTOVER(a), LEFTOVER(x), LEFTOVER(y), LEFTOVER(c));
}
