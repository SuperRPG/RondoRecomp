/* The two heroes: what their files share. Both live in slot HERO, and only the code of the one at play is loaded, in
 * the same place: a function here is Richter's (richter_), Maria's (maria_), or both have the same (hero_). */
#pragma once

#include "objects.h"

/* obj.state[HERO] */
enum {
    STANDS, WALKS, CROUCHES, JUMPS, FALLS,
    UP_RIGHT, UP_LEFT, DOWN_RIGHT, DOWN_LEFT,                /* on stairs */
    HURT, LANDS,
    ROLLS = 0x0D, ROLLS_OFF, SLIDES, IN_SHELL, FIST          /* Maria's; FIST is her double's fight */
};

/* the pad, as in game.pad and game.pressed */
enum { I = 1, II = 2, SELECT = 4, UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80, SIDES = 0xA0, WAYS = 0xF0 };

/* the shapes of the ground (level/ground.c), as in hero.ground. A slope is SLOPE | SOLID; stairs are walked on from
 * their ends, or caught in a fall with UP held, FIRM_STAIRS without that */
enum { SOLID = 1, WALL = 2, STAIRS = 4, WATER = 8, FIRM_STAIRS = 0x20, SLOPE = 0x80 };

/* game.hero_flags: an object (hero_lands_on) is under them, to the right, to the left, or takes them along */
enum { ON_OBJECT = 1, OBJECT_RIGHT = 2, OBJECT_LEFT = 4, CARRIED_ACROSS = 0x10, CARRIED_DOWN = 0x20 };

/* hero_colors_change */
enum { COLORS_OF_STONE = 1, COLORS_FLASH = 8, COLORS_AS_USUAL = 9 };

/* obj.hit_by[HERO]: the low 3 bits say how it throws them, 5 only hurts on stairs, 6 is being crushed; and what else it
 * does */
enum { HIT_KIND = 7, HIT_ON_STAIRS = 5, HIT_CRUSHED = 6, HIT_BURNS = 0x10, HIT_PETRIFIES = 0x20, HIT_SLOWS = 0x40 };

/* what they do, step by step: pictures and times (hero_act_start and so on); and the five places below them to feel the
 * ground at, how far to the side of the middle: facing right, facing left */
enum { MARIA_CALLS = 0x2A, MARIA_CALLS_ON_STAIRS = 0x2B };     /* acts of hers: for an item crash */
enum { RICHTER_ACTS = 0xBC1B, RICHTER_FEET = 0xBB4D, MARIA_ACTS = 0xBF3D, MARIA_FEET = 0xBE69 };

/* the hero's own use of an object's fields */
#define act_step obj.layer                                   /* how far they are in what they do (obj.act, obj.wait) */
#define safe_for obj.anim_wait                               /* frames until something can hurt them again */
#define harm_taken obj.life                                  /* how much the hit takes */
#define scripted_for obj.v1                                  /* so many frames a scene holds the pad: */
#define scripted_pad obj.v2                                  /* like this */
#define state_before obj.v3                                  /* when they were hit */
#define step_before obj.v4
#define hurt_for obj.v5
#define thrown_right obj.v8                                  /* the way a hit throws them */
#define thrown_forward obj.v9                                /* and is it the way they face? */
#define crash_time obj.flags                                 /* how long an item crash goes on */
#define strike_wait obj.number                               /* Maria: frames until she can strike again */
