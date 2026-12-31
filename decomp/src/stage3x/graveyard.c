/* The graveyard at night, where stage 3' begins, but for the mud (mudmen.c) and the giant skull (giant_skull.c): bats
 * that keep coming, gravestones that turn out to be alive, and two secrets.
 *
 * One secret is the gravestone on the high ledge: the hero can push it aside, and goes down into the grave under it, to
 * a room below. The other is a door behind the wall at the end, for those who break it. */
#include "objects.h"

enum { BAT = 0x34, HERO_GOES_DOWN = 0xA7 };                  /* kinds */
enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 3, WEAPONS = 5 };                /* obj.hit_by */
enum { TO_ANOTHER_ROOM = 2, THROUGH_A_DOOR = 3 };            /* game.leaving */

/* ---- the bats ---- */

#define next_in_high obj.timer                               /* frames until the next */
#define next_in_low obj.v1

/* Not where the giant skull is met. (A picture in slot $54 would keep them away too, but nothing has been seen in that
 * slot here.) */
void graveyard_bats_come(u8 x)
{
    enum { SKULLS_PAGE = 3 };
    u8 bat;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.picture[0x54] == 4) return;
    if (layers.x_page[0] == SKULLS_PAGE && layers.x[0] == 0) return;
    if ((next_in_high[x] | next_in_low[x]) != 0) {
        add_pair(&next_in_high[x], &next_in_low[x], -1);
        return;
    }
    if (!free_slot_from_30(&bat, NULL)) return;
    object_make(BAT, x, bat);
    set_pair(&next_in_high[x], &next_in_low[x], nth(0xB927, obj.param[x]));
}

void graveyard_bat_works(u8 x)
{
    /* 0 graveyard_bat_comes_in, 1 graveyard_bat_flies */
    run_nth(0xB93D, obj.state[x], x);
}

/* Is there still some way to go to the right? */
bool graveyard_goes_on(void)
{
    if (game.part != 0) return true;
    u8 pages = layers.last_page - layers.x_page[0];
    return pages >= 2 || (pages != 0 && layers.x[0] < 0xE0);
}

/* A little above the hero, from the left; but from the right if they are far to the left themselves, or in the middle
 * on their way to the right. */
void graveyard_bat_comes_in(u8 x)
{
    enum { MIDDLE = 0x40, MIDDLE_END = 0xC0, HIGHEST = 0x30 };

    object_set_up(x, NULL);
    u8 hero_at = obj.x[HERO];
    bool from_right = hero_at < MIDDLE;
    if (hero_at >= MIDDLE && hero_at < MIDDLE_END) from_right = graveyard_goes_on() && obj.left[HERO] == 0;
    if (from_right) {
        set_x(x, 0x0120);
        from_the_edge(x);
        set_speed_x(x, -0x0140);
    } else {
        obj.left[x] = 1;
        set_x(x, -0x0020);
        from_the_edge(x);
        set_speed_x(x, 0x0140);
    }
    obj.y_page[x] = obj.y_page[HERO];
    obj.y[x] = obj.y[HERO];
    obj.speed_y[x] = -16;
    object_moves_y(x);
    if (obj.y[HERO] < HIGHEST) obj.y[x] = HIGHEST;
}

void graveyard_bat_flies(u8 x)
{
    animate(x, 0xB9F6);
    bat_flutters(x);
}

/* ---- the gravestone that is alive ---- */

/* It looks like the others until the hero is near. Then it shakes, leaps at them, and waits again where it has come
 * down. */
enum { STONE_WAITS = 1, STONE_SHAKES, STONE_FLIES, STONE_BREAKS };           /* its states */
#define stone_wakes_within obj.param                         /* pixels */

void gravestone_works(u8 x)
{
    gravestone_dies_when_beaten(x);
    /* 0 object_set_up, 1 gravestone_waits, 2 gravestone_shakes, 3 gravestone_flies, 4 gravestone_breaks */
    run_nth(0xB3D2, obj.state[x], x);
}

void gravestone_dies_when_beaten(u8 x)
{
    enum { DEAD = 0x80 };                                    /* obj.traits */
    if (obj.traits[x] & DEAD) obj.state[x] = STONE_BREAKS;
}

void gravestone_waits(u8 x)
{
    if (distance_x(x, NULL) >= stone_wakes_within[x]) return;
    obj.side[x] = 2;
    obj.timer[x] = 0x20;
    obj.state[x]++;
}

/* The farther the hero, the farther it leaps. */
void gravestone_shakes(u8 x)
{
    obj.speed_x[x] = rd(0xB43F + (obj.timer[x] & 7));
    object_moves_x(x);
    if (--obj.timer[x] != 0) return;
    set_speed_x(x, nth(0xB447, distance_x(x, NULL) >> 5));
    obj.speed_y[x] = -6;
    obj.state[x]++;
    obj.left[x] = way_to_hero(x) & 1;
    if (obj.left[x] != 0) turn_speed_x(x);
}

void gravestone_flies(u8 x)
{
    enum { UPRIGHT = 0x27 };                                 /* a picture */

    animate(x, 0xB47F);
    if (!fall_and_probe(8, x, NULL)) return;
    play_sound(0x4A);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.picture[x] = UPRIGHT;
    obj.state[x] = STONE_WAITS;
}

/* Chips fly off at two heights. */
void gravestone_breaks(u8 x)
{
    obj.speed_y[x] = -16;
    object_moves_y(x);
    hero_splash_drops(1, x);
    obj.speed_y[x] = 0x20;
    object_moves_y(x);
    hero_splash_drops(1, x);
    obj.speed_y[x] = -16;
    object_moves_y(x);
    object_clear(x);
}

/* ---- the gravestone that can be pushed ---- */

void loose_gravestone_works(u8 x)
{
    /* 0 object_set_up, 1 loose_gravestone_is_pushed, 2 does_nothing */
    run_nth(0xB1EB, obj.state[x], x);
}

/* The hero can stand on it too. It gives way a little in every frame they lean against it; 20 pixels to the left the
 * grave is open. */
void loose_gravestone_is_pushed(u8 x)
{
    enum { GRAVE_IS_OPEN = 0x01FC, SLOT = 0x41 };            /* its place in the level then */

    SET16(tmp[8], 0x260E);
    hero_lands_on(x);
    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= WEAPONS) return;
    set_speed_x(x, nth(0xB24B, way_to_hero(x) & 1));
    object_moves_x(x);
    if ((u16)((layers.x_page[0] << 8 | layers.x[0]) + AT_X(x)) != GRAVE_IS_OPEN) return;
    play_sound(0x3A);
    mark_gone(x);
    object_make(HERO_GOES_DOWN, HERO, SLOT);
    obj.state[x]++;
}

/* The hero sinks into the ground: this object, which is behind the background, shows them in their place. */
void hero_goes_down_grave(u8 x)
{
    enum { ROOM_BELOW = 0x0B };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.side[HERO] = 0;
        obj.behind[x] = 0x80;
        obj.timer[x] = 0xB8;
        obj.speed_y_part[x] = 0x40;
        return;
    }
    if (--obj.timer[x] == 0) {
        game.room = ROOM_BELOW;
        game.entrance = 1;
        game.leaving = TO_ANOTHER_ROOM;
        obj.picture[HERO] = 0;
        return;
    }
    object_moves_y(x);
    obj.v1[HERO] = 0x10;                                     /* the pad is held so long, with nothing pressed */
    hero.in_scene = 2;
    obj.v2[HERO] = 0;
    obj.sheet[x] = obj.sheet[HERO];
    obj.picture[x] = obj.picture[HERO];
    obj.left[x] = obj.left[HERO];
    obj.picture[HERO] = 0;
}

/* ---- the door behind the wall ---- */

void hidden_door_works(u8 x)
{
    /* 0 hidden_door_set_up, 1 hidden_door_lets_in, 2 hidden_door_waits_for_room, 3 hidden_door_is_through,
       4 hidden_door_is_done, 5 object_next_state, 6 does_nothing */
    run_nth(0xD463, obj.state[x], x);
}

/* Its place in the list is one in the level: from there to the screen. */
void hidden_door_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.y[x] -= layers.y[0];
}

/* Only when the wall before it is broken: then this tile is in the background. */
void hidden_door_lets_in(u8 x)
{
    enum { CELL = 0x05BE, BROKEN = 0x17 };                   /* a place in the background's map, and a tile */

    if (hero.goes_out == 0) return;
    if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    vdc_select_read();
    io_wr(0x0002, CELL & 0xFF);
    io_wr(0x0003, CELL >> 8);
    vdc_select_data();
    u8 tile = io_rd(0x0002);
    io_read(0x0003);
    if (tile != BROKEN) return;
    game.exit++;
    game.leaving = THROUGH_A_DOOR;
    tiles_put(0x85, 6);
    obj.state[x]++;
}

/* From here on it goes as with the doors that can be seen (level/door.c). */
enum { ROOM_IS_THERE = 2, EXIT_DONE = 0x80 };                /* game.way_step, game.exit */

void hidden_door_waits_for_room(u8 x)
{
    if (game.way_step == ROOM_IS_THERE) obj.state[x]++;
}

void hidden_door_is_through(u8 x)
{
    obj.state[x]++;
    game.exit |= EXIT_DONE;
}

void hidden_door_is_done(u8 x)
{
    if (!(game.exit & EXIT_DONE)) object_next_state(x);
}

/* ---- far away ---- */

/* A small black figure moving on the aqueduct behind the graveyard. (It may be a wolf.) */
void far_figure_moves(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
    }
    animate(x, 0xD1BC);
}
