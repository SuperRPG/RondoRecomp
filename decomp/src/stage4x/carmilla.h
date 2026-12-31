/* The two sisters at the end of stage 4', who share one bar of life: Carmilla on her skull (carmilla.c) and Laura
 * (laura.c). */
#pragma once

#include "../hero/hero.h"
#include "../level/rooms.h"

enum { CARMILLA = 0x10, LAURA = 0x50 };                      /* their slots; the bar shows CARMILLA's life */
enum { CARMILLA_FIGHTS = 5 };                                /* a state of hers */
enum { FIRST_WEAPON = 5 };                                   /* obj.hit_by, from there on */
enum { DEAD = 0x80 };                                        /* obj.traits: its life has run out */
enum { FLAME = 0x9B, SMALL_FLAME };                          /* kinds */
enum { BLINKS = 0x10 };                                      /* a palette: seen every other screen only */

#define carmilla_is_dead obj.v3                              /* of LAURA */

/* Moves it once by so much, which stays its speed. */
static inline void object_goes_by(u8 slot, u8 right, u8 down)
{
    obj.speed_x[slot] = right;
    object_moves_x(slot);
    obj.speed_y[slot] = down;
    object_moves_y(slot);
}

static inline u8 chance_of(u8 numbers)                       /* a power of 2 */
{
    random_next(NULL);
    return game.random & (numbers - 1);
}

/* to somewhere around where it is */
static inline void object_goes_astray(u8 slot, u8 within, u8 left, u8 up)
{
    u8 right = chance_of(within) - left;
    obj.speed_x[slot] = right;
    object_moves_x(slot);
    u8 down = chance_of(within) - up;
    obj.speed_y[slot] = down;
    object_moves_y(slot);
}
