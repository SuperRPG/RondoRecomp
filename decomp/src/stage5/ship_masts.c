/* The end of stage 5, but for Death (death.c): the top of the ghost ship's masts, where the way up ends and the way
 * across begins, and the bubbles of a hero who has fallen into the sea. */
#include "../hero/hero.h"
#include "../level/rooms.h"

enum { BUBBLE = 0xA4 };                                      /* a kind */

/* ---- the masts' top ---- */

void mast_top_works(u8 x)
{
    /* 0 object_set_up_entry, 1 mast_top_waits, 2 mast_top_reached */
    run_nth(0xC32B, obj.state[x], x);
}

/* Until the hero stands still with the camera nearly at the top. */
void mast_top_waits(u8 x)
{
    if (layers.y_page[0] != 2 || layers.y[0] >= 0x30 || obj.state[HERO] != STANDS || obj.step[HERO] != 0) return;
    hero_is_led(0x40, UP);
    obj.state[x]++;
}

/* The camera goes up the rest of the way and takes the hero along; then the room goes on across, with its records from
 * that way, and it gets quiet. */
void mast_top_reached(u8 x)
{
    enum { CAMERA_CARRIED = 8 };                             /* game.hero_flags */
    enum { RIVER = 0x0C, MASTS_AND_SEA = 0x1C };             /* layers.background, game.raster */
    enum { FIRST_PAGE = 1, LAST_PAGE = 6, ACROSS_ROOM = 0, RECORDS_ACROSS = 0xB229 };
    if (layers.y[0] != 0) {
        game.carried_y = -1;
        game.hero_flags = ON_OBJECT | CAMERA_CARRIED;
        return;
    }
    layers.y_part[0] = 0;
    scripted_for[HERO] = 1;
    layers.background = RIVER;
    game.raster = MASTS_AND_SEA;
    layers.first_page[0] = FIRST_PAGE;
    layers.last_page = LAST_PAGE;
    room_list.way = ACROSS_ROOM;
    SET16(room_list.at[0], RECORDS_ACROSS);
    game.flags |= MUSIC_IS_OVER;
    play_sound(CHIP_MUSIC_FADES);
    mark_gone(x);
    object_clear(x);
}

/* ---- the sea ---- */

#define bubble_number obj.v2                                 /* of drowning_works: how many there have been */

/* An invisible object that sends up a bubble every 6 to 21 frames while the hero is deep in the water. */
void drowning_works(u8 x)
{
#define next_bubble obj.timer
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    bool deep = (s8)obj.y_page[HERO] > 0 || obj.y_page[HERO] == 0 && obj.y[HERO] >= 0xF0;
    if (deep && next_bubble[x] == 0) {
        tmp[0] = 0;
        drowning_makes_bubble(x);
        if (tmp[0] != 0) {
            random_next(NULL);
            next_bubble[x] = (game.random & 15) + 6;
            bubble_number[x]++;
            return;
        }
    }
    if (next_bubble[x] != 0) next_bubble[x]--;
}

#define bubble_sort obj.v3
#define bubble_size obj.v2
#define bubble_angle obj.timer
#define bubble_angle_part obj.v1
#define bubble_turns obj.v6                                  /* how fast the angle changes */
#define bubble_turns_part obj.v5

/* tmp[0] counts it, if there was a slot for it. */
void drowning_makes_bubble(u8 x)
{
    u8 bubble;

    if (!free_slot_from_30(&bubble, NULL)) return;
    object_clear(bubble);
    object_make(BUBBLE, x, bubble);
    bubble_sort[bubble] = bubble_number[x];
    obj.left[bubble] = obj.param[x];
    tmp[0]++;
}

/* It comes up from below the screen near where the hero is, in one of eight sizes, and wobbles away to one side until
 * it is at the water's surface. */
void drowning_bubble_works(u8 x)
{
    enum { SURFACE = 0x68 };
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        u8 sort = bubble_sort[x] & 7;
        bubble_size[x] = rd(0xC4C5 + sort);
        set_y(x, 0x00DC);
        obj.x[x] = obj.x[HERO];
        add_x(x, nth(0xC4D3, sort));
        set_pair(&bubble_turns[x], &bubble_turns_part[x], nth(0xC4E3, sort));
        drowning_bubble_animates(x);
        return;
    }
    bool far_outside = SEEN_PAGE(x) != 0 && SEEN_LOW(x) >= 0x30 && SEEN_LOW(x) < 0xD0;
    if ((s8)obj.y_page[x] < 0 || obj.y[x] < SURFACE || far_outside) {
        object_clear(x);
        return;
    }
    drowning_bubble_animates(x);
    set_speed_x(x, -0x0140);
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves_x(x);

    SET16(tmp[0], 0x0020);
    sine_times(bubble_angle[x]);
    set_speed_x(x, PTR(arg[4]));
    set_speed_y(x, -0x01C0);
    object_moves(x);
    add_pair(&bubble_angle[x], &bubble_angle_part[x], bubble_turns[x] << 8 | bubble_turns_part[x]);
}

void drowning_bubble_animates(u8 x)
{
    enum { BUBBLES = 6 };                                    /* a sheet */
    animate(x, nth(0xC4C1, bubble_size[x]));
    obj.sheet[x] = BUBBLES;
}
