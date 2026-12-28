/* The level as the area's data in memory describes it, whether the game has drawn it yet or not: a
 * widened picture's background comes from here, however wide it is. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pce/pce.h"

/* The background map's entry for the 8-pixel cell at column cx, row cy of the level (each 0-511: 4096
 * pixels, 16 screens a side), or VDC_SIDE_NONE: no screen there, or no level in memory. */
uint16_t level_cell(const Pce *p, int cx, int cy);
/* and without what objects have changed there (changes.h) */
uint16_t level_plain_cell(const Pce *p, int cx, int cy);

void level_goes_with_states(void);
/* From now on (off: no longer) the lines of a widened picture take their sides from the level, each from
 * the scroll layer the game shows on it. */
void level_sides(Pce *p, bool on);

/* A room whose scenery runs round the whole map instead (the carriage in the forest): its lines take their sides from
 * the map in VRAM, but for the map's rows from `lo` up to `hi`, which hold one thing a screen wide, `at` pixels to the
 * right of the game's screen, and nothing beside it. */
void level_runs_round(bool on, int lo, int hi, int at);

/* On: a layer can have been taken past its scenery's ends (an open arena, widescreen.c): the original picture's empty
 * columns there are filled like the sides. */
void level_past_ends(bool on);

/* To be called at every vertical blank interrupt (pce_set_blank_hook) while they do. */
void level_at_blank(Pce *p);
/* and before every picture's first line (pce_set_top_hook) */
void level_at_top(Pce *p);

/* Diagnostics: the layer each line of the last picture was taken from (LEVEL_MAP: the map in VRAM). */
enum { LEVEL_MAP = -1 };
const int8_t *level_line_layers(void);
