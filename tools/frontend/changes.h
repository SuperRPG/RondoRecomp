/* What objects change in the level: walls that break, bridges, doors. They write it to the background map in video RAM,
 * which holds the level to 64 pixels past the game's screen and goes round every 512. A widened picture has objects at
 * work further out than that: what they draw there is remembered here, for the picture's sides (level.c), and gets to
 * the map with the part of the level it belongs to. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pce/pce.h"

void changes_go_with_states(void);
void changes_loaded(void);             /* one was loaded */
/* From now on (off: no longer) for `p`. as_the_game: they are only remembered, and the map in video RAM is left to
 * the game (a demo). */
void changes_keep(Pce *p, bool on, bool as_the_game);
/* A room starts: it is as the level has it. (But where the game hasn't drawn it anew: the last bosses, one after
 * the other in the same room.) */
void changes_room_starts(void);
/* To be called at every vertical blank interrupt: `left`, `right`: how far the picture reaches past the game's screen. */
void changes_at_blank(int left, int right);

/* The game's own screen shows `entry` at column cx, row cy of the level, which has `plain` there: so it stays once it
 * is only on the picture's sides. */
void changes_seen(int cx, int cy, uint16_t entry, uint16_t plain);

/* The entry an object has put at column cx, row cy of the level, or `entry` if none has. */
uint16_t changes_cell(int cx, int cy, uint16_t entry);
/* The same for the picture's sides, which show what there was when changes_show was last called. */
uint16_t changes_shown(int cx, int cy, uint16_t entry);
void changes_show(void);

/* Diagnostics: the changes there are, each to `tell`. */
void changes_list(void (*tell)(int cx, int cy, uint16_t entry, int slot, int kind));
