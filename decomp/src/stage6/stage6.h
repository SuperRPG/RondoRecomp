/* Stage 6's last hall: what the files of its bosses share. Shaft calls four of them there, one after the other
 * (shaft_summons.c): the great bat, Medusa, the mummy and the creature; then he fights himself (shaft.c, shaft_orbs.c). */
#pragma once

#include "../hero/hero.h"

enum { BOSS = 0x10 };                                        /* the slot of the one who fights; what goes with it is behind */
enum { LAST_BOSS = 4 };                                      /* game.stage_flag, the bosses beaten: Shaft is next */
enum { SPLINTER = 0x2B };                                    /* a kind all may make; and those of every stage: */
enum { SMALL_HEART = 0x83, FLAMES = 0x9C, EXPLOSION = 0x9E };
enum { DEAD = 0x80 };                                        /* obj.traits: its life has run out */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it was the hero */
enum { WALLS = 2, KEEP_OUT = 0x20 };                         /* probe_level: at a wall? and put it out of it */

/* the shapes of the hall's tiles (level/shapes.c), and which tiles are the ledges on its walls */
enum { TILE_SHAPES = 0x7D00, LEDGE_TILES = 0x2C, LEDGE_TILES_END = 0x34 };

/* ---- */

static inline void make_in(u8 slot, u8 kind, u8 from)
{
    object_clear(slot);
    object_make(kind, from, slot);
}

static inline void animation_starts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* A frame of an animation: is there another picture, is it at its end? */
static inline bool animate_and_tell(u8 x, u16 pictures, bool *ended)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, ended);
}

static inline void changes_to(u8 x, u8 state)
{
    obj.state[x] = state;
    obj.step[x] = 0;
}

/* (their pictures look to the left: obj.left is set when the hero is to the right) */
static inline void turns_to_hero(u8 x)
{
    obj.left[x] = way_to_hero(x) & 1;
}

/* ---- moving ---- */

static inline void stands_still(u8 x)
{
    set_speed_x(x, 0);
    set_speed_y(x, 0);
}

static inline void set_speed_at(u8 x, u8 angle, u16 speed)
{
    SET16(tmp[0], speed);
    set_speed_by_angle(angle, x);
}

/* An angle that turns toward another by so much. */
static inline u8 turned(u8 angle, u8 wanted, u8 by)
{
    tmp[0] = by;
    tmp[1] = angle;
    tmp[2] = wanted;
    return turn_angle_towards();
}

/* The angle to a place on the screen, and to one so far from the hero. */
static inline u8 angle_to_place(u8 x, int at_x, int at_y)
{
    SET16(tmp[8], at_x);
    SET16(tmp[0xA], at_y);
    return angle_to_point(x);
}
static inline u8 angle_beside_hero(u8 x, int right, int down)
{
    SET16(tmp[8], right);
    SET16(tmp[0xA], down);
    return angle_to_hero_offset(x);
}

/* A step across, and back again where there is a wall. `places`: which list of places to feel for it. */
static inline void moves_to_wall(u8 x, u8 places)
{
    object_moves_x(x);
    arg[4] = places;
    probe_level(WALLS, x);
    u8 side = (s8)obj.speed_x[x] < 0 ? 0 : 2;
    if (!((probes.kind[side] | probes.kind[side + 1]) & WALL)) return;
    turn_speed_x(x);
    object_moves_x(x);
}

/* Falls, kept out of the walls; true on the floor. */
static inline bool falls_down_to(u8 x, u8 floor, u8 places)
{
    arg[4] = places;
    probe_level(WALLS | KEEP_OUT, x);
    object_moves(x);
    gravity_to_limit(x);
    if (obj.y[x] < floor) return false;
    obj.y[x] = floor;
    return true;
}

static inline u8 chance(u8 of)
{
    random_next(NULL);
    return game.random & (of - 1);
}

/* ---- pictures ---- */

/* No sprites are drawn from this line of the screen on (system/splits.c): what is there is behind the front of the floor. */
static inline void floor_hides_from(u8 line)
{
    game.raster = 0x0B;
    game.raster_line = line;
}
static inline void floor_hides_nothing(void)
{
    game.raster = 0;
    game.raster_line = 0;
}

/* One dot of 64 goes out of these cells of a picture in video RAM (objects/dissolving.c); `cells`: where they are. */
static inline void cells_lose_dot(u8 dot, u16 cells, u8 cell, u8 end)
{
    dots_choose(dot);
    do {
        SET16(bios.cl, nth(cells, cell));
        dots_clear();
    } while (++cell < end);
}
