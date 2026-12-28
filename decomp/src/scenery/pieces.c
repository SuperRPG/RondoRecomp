/* Pieces of scenery that several stages have: what only stands there, the door that the key opens, what floats and
 * gives way under the hero; and stage 6's storm and its loose floor. */
#include "objects.h"

/* Its parameter is its picture. */
void scenery_stands(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    obj.picture[x] = obj.param[x];
    obj.sheet[x] = 6;
}

/* ---- the door that is opened with the key ---- */

enum { DOORS_OPEN = 2 };                                     /* game.way_step */
enum { EXIT_DONE_WITH = 0x80 };                              /* game.exit */

void key_door_waits(u8 x)
{
    if (game.way_step == DOORS_OPEN) obj.state[x]++;
}

/* Four pictures, four frames each; then the hero may go through. */
void key_door_opens(u8 x)
{
    if (--obj.timer[x] != 0) return;
    if (++obj.v1[x] != 4) {
        obj.timer[x] = 4;
        return;
    }
    obj.state[x]++;
    game.exit |= EXIT_DONE_WITH;
}

/* ---- rafts and the like: pushed down when the hero lands on them, they come up again ---- */

/* `at`: where it floats; lower down it is driven up, faster and faster. */
void floats_up_to(u8 at, u8 x)
{
    object_moves_y(x);
    if (obj.y[x] <= at) {
        obj.y[x] = at;
        set_speed_y(x, 0);
        return;
    }
    add_speed_y(x, -0x0040);
}

static void subtract_exactly(u8 *page, u8 *at, u8 *part, s16 by)
{
    int v = (*page << 16 | *at << 8 | *part) - by;
    *part = v;
    *at = v >> 8;
    *page = v >> 16;
}

/* Moves it with its layer to the 256th of a pixel; the others go by whole pixels, and what doesn't stay quite still
 * on the water would be seen to tremble. (Up and down the game forgets to borrow from the pixels for the 256ths.) */
void moves_with_layer_exactly(u8 x)
{
    u8 layer = obj.layer[x] & 0x7F;
    s16 moved_x = (layers.x[layer] << 8 | layers.x_part[layer])
                - (layers.shown_x[layer] << 8 | layers.shown_x_part[layer]);
    s16 moved_y = (layers.y[layer] << 8 | layers.y_part[layer])
                - (layers.shown_y[layer] << 8 | layers.shown_y_part[layer]);
    layers.moved_y_part[layer] = moved_y;
    subtract_exactly(&obj.x_page[x], &obj.x[x], &obj.x_part[x], moved_x);
    obj.y_part[x] -= moved_y;
    add_y(x, -(moved_y >> 8));
}

/* ---- stage 6: the storm over the bridge ---- */

/* Lightning and thunder at random times in the first room; and the clouds, which go half as fast as the ground, are
 * eight copies of the same tiles, each a pixel further. */
void storm_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        return;
    case 1:
        obj.state[x]++;
        if (game.character == 0) {
            storm_waits(0, x);
        } else {
            storm_waits_at_random(x);
        }
        return;
    }
    if (game.room == 0 && --obj.timer[x] == 0) {
        colors_animate(0x89, 5);
        play_sound(0x4F);
        storm_waits_at_random(x);
    }
    tiles_copy(layers.x[0] >> 1 & 7, 4);
}

void storm_waits_at_random(u8 x)
{
    random_next(NULL);
    storm_waits(game.random, x);
}

void storm_waits(u8 frames, u8 x)
{
    obj.timer[x] = frames | 0xC0;
}

/* ---- stage 6: the piece of floor that gives way when the hero is led onto it ---- */

enum { WHOLE = 5, BROKEN = 6 };                              /* the background's pictures of it */
enum { HOLE_ROOM_PAGE = 3, SCENE_ACTOR = 0x50 };

static bool hero_stands_on_floor(u8 x)
{
    SET16(tmp[8], 0x2610);
    return hero_lands_on(x);
}

void loose_floor_works(u8 x, u16 states)
{
    /* 0 loose_floor_set_up, 1 loose_floor_waits, 2 loose_floor_falls */
    run_nth(states, obj.state[x], x);
}

void loose_floor_set_up(u8 x)
{
    object_set_up(x, NULL);
    draw_picture(WHOLE, 0);
}

/* The hero is held as soon as they come into sight of it, until what is in slot 50 has done its part. */
void loose_floor_waits(u8 x)
{
    if (layers.x_page[0] < HOLE_ROOM_PAGE) return;
    obj.v1[HERO] = 3;
    hero.in_scene = 2;
    obj.v2[HERO] = 0;
    hero_stands_on_floor(x);
    if (obj.state[SCENE_ACTOR] < 3) return;
    draw_picture(BROKEN, 0);
    mark_gone(x);
    obj.state[x]++;
}

void loose_floor_falls(u8 x)
{
    hero_stands_on_floor(x);
    add_speed_y(x, 0x0010);
    object_moves_y(x);
}
