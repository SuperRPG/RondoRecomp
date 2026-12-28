/* What there is of the Dullahan (dullahan.c) besides its head: its sword, the pillars of ice, the rocks from the
 * ceiling, and the pieces of its armor. */
#include "dullahan.h"

/* The sword is part of the knight's pictures; this is only where it hurts, by the picture. */
void dullahan_sword_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place(DULLAHAN_SLOT, x);
    obj.left[x] = obj.left[DULLAHAN_SLOT];
    if (obj.side[DULLAHAN_SLOT] == 0) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u16 box = 0xC024 + 2 * (u8)((obj.picture[DULLAHAN_SLOT] - 1) << 1);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2) + 8;
    obj.box_h[x] = rd(box + 3);
}

/* ---- a pillar of ice: out of the floor and back, five times, each time further on and to another height ---- */

#define pillar_angle obj.timer                               /* from 0x80 to 0x100, half a turn: up and down again */
#define pillar_comes_up obj.v1

void ice_pillar_works(u8 x)
{
    enum { UNDER_FLOOR = 0xF0, TIMES = 5 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.y[x] = UNDER_FLOOR;
        obj.speed_x[x] = rd(0xB86D + obj.left[x]);
        object_moves_x(x);
        obj.speed_x[x] = rd(0xB86F + obj.left[x]);
        pillar_angle[x] = 0x80;
        return;
    }
    SET16(tmp[0], 0x0C00);
    cosine_times(pillar_angle[x]);
    obj.speed_y[x] = arg[5];
    obj.speed_y_part[x] = arg[4];
    object_moves_y(x);
    pillar_angle[x] += 8;
    if (pillar_angle[x] >= 8) return;
    pillar_angle[x] = 0x80;
    obj.y[x] = UNDER_FLOOR;
    object_moves_x(x);
    if (++pillar_comes_up[x] >= TIMES) {
        object_clear(x);
        return;
    }
    set_y(x, nth(0xB8C0, pillar_comes_up[x]));
}

/* ---- a rock from the ceiling, of one of four sizes; on the floor it goes up in flames ---- */

void hall_rock_works(u8 x)
{
    enum { FLOOR = 1, STAND = 8 };                           /* probe_level */
    enum { ON_FLOOR = 1 };                                   /* what it says, in arg[3] */

    if (obj.state[x] != 0) {
        add_speed_y(x, 0x20);
        object_moves(x);
        arg[4] = 6;
        probe_level(FLOOR | STAND, x);
        if (!(arg[3] & ON_FLOOR)) return;
        obj.kind[x] = SMALL_FLAMES;
        obj.state[x] = 0;
        return;
    }
    object_set_up(x, NULL);
    obj.x_page[x] = 0;
    set_y(x, -16);
    random_next(NULL);
    set_speed_x(x, nth(0xBBC8, game.random & 0x0F));
    random_next(NULL);
    u16 look = 0xBBC0 + ((game.random & 3) << 1);
    obj.picture[x] = rd(look);
    obj.box_w[x] = rd(look + 1);
    obj.box_h[x] = rd(look + 1);
}

/* Nothing in the game makes this one, so what it was for isn't seen: it goes through its pictures once. */
void dullahan_spare_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (animation_ended(x, 0xBC91)) object_clear(x);
}

/* ---- a piece of the armor (obj.param: which of 15): it falls at half the speed, bounces three times and lies there,
 * burning, until the knight has become the orb ---- */

#define bounces obj.timer

void armor_piece_works(u8 x)
{
    /* 0 armor_piece_set_up, 1 armor_piece_falls, 2 armor_piece_lies */
    run_nth(0xBDD2, obj.state[x], x);
}

/* From where it was on the knight. */
void armor_piece_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.palette[x] |= FLICKERS;
    obj.picture[x] = obj.param[x] + 0x4E;
    u16 place = 0xBE2F + (u8)(obj.param[x] << 1);
    obj.speed_x[x] = rd(place);
    obj.speed_y[x] = rd(place + 1);
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves(x);
    u16 speeds = 0xBE4D + (u8)(obj.param[x] << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    if (obj.left[x] != 0) turn_speed_x(x);
}

void armor_piece_falls(u8 x)
{
    enum { FLOOR_Y = 0xB9, BOUNCES = 3 };
    armor_piece_burns(x);
    if (game.frame & 1) return;
    gravity_to_limit(x);
    object_moves(x);
    if (obj.y[x] < FLOOR_Y) return;
    obj.y[x] = FLOOR_Y;
    if (bounces[x] >= BOUNCES) {
        obj.state[x]++;
        return;
    }
    set_speed_y(x, nth(0xBEE6, bounces[x]));
    bounces[x]++;
}

/* Flames on it now and then: one frame of sixteen, by chance. */
void armor_piece_burns(u8 x)
{
    u8 flames;

    random_next(NULL);
    if ((game.random & 0x0F) != 0 || !free_slot_from_30(&flames, NULL)) return;
    play_sound(0x13);
    object_make(SMALL_FLAMES, x, flames);
}

void armor_piece_lies(u8 x)
{
    armor_piece_burns(x);
    if (obj.kind[DULLAHAN_SLOT] != DULLAHAN) object_clear(x);
}
