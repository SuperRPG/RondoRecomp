/* Play in the rooms of a stage: what its parts (room_change.c, way_on.c, room_start.c, dying.c, status_frame.c)
 * share. */
#pragma once

#include "../system/system.h"

/* game.phase, while the game is in play */
enum { PLAY_STARTS, PLAY_RUNS, PLAY_CHANGES_ROOM, PLAY_GOES_ON, PLAY_HERO_DIES, PLAY_SHOWS_TITLE, PLAY_STAGE_CLEAR };

/* game.flags */
enum {
    TITLE_WAS_SHOWN = 1,
    PLACES_STAY = 2,                 /* a room's record leaves the camera and the hero where they are */
    BOSS_BAR_SHOWN = 4,
    CHIP_PLAYS = 8,                  /* the sound chip has the music, game.chip_tune */
    MUSIC_IS_OVER = 0x10,
    BAR_IS_RIGHT = 0x20,             /* the health bar has filled up once: refilling sounds from then on */
    BAR_FILLS = 0x40,
    VIEW_CENTERS = 0x80              /* view_centers_on_hero */
};

/* What is called by its address: each of the areas has these, with tables of its own behind them, */
enum {
    PLAY_BACKGROUND_MOVES = 0x80BF, PLAY_LAYERS_STOP = 0x80C5,
    PART_COMES_NEXT = 0x866A, LEVEL_GRID_FILL = 0x8882, PART_PICTURES_LOAD = 0x88B1, ROOM_LAYERS_DRAW = 0x8905,
    ROOM_RECORD_READ = 0x8952, ROOM_LIST_WORKS = 0x8A36, ROOM_OBJECTS_START = 0x8A5F,
    STATUS_SET_UP = 0x8B53, STATUS_WORKS = 0x8B6D
};
/* and these each of the heroes (bank_in_actors) */
enum {
    HERO_ARRIVES = 0xA003, HERO_WEAPONS_WORK = 0xA009, HERO_DIES = 0xA00C, HERO_IS_DYING = 0xA00F,
    HERO_PICTURE_LOADS = 0xA012, HERO_WEAPONS_CLEAR = 0xA015
};
enum { ARRIVES_ANEW = 0, ARRIVES_IN_PART = 2 };              /* game.arrival */
enum { ALL_SOUNDS_OFF = 0xFF, CHIP_MUSIC_FADES = 0xFE };     /* numbers for play_sound */

/* The hero's pad is held by the game for so many frames (obj.v1), and like this (obj.v2). */
static inline void hero_is_led(u8 frames, u8 pad)
{
    obj.v1[HERO] = frames;
    obj.v2[HERO] = pad;
}

/* where the layers are and how they move, but for their speeds */
static inline void layers_clear(void)
{
    clear_ram(0x3E00, 0x30);
    clear_ram(0x3E66, 0x88);
}
