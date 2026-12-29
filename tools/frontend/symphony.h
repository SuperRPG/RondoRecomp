/* Richter as he is in Symphony of the Night, with his pictures and his moves, as a third one to play beside this game's
 * Richter and Maria: at PLAYER SELECT and PLAYER CHANGE (Gameplay > Symphony's Richter; the decompiled game only).
 *
 * The player gives a disc image of their own copy of Symphony of the Night (PlayStation, the American version, or Saturn), once:
 * his pictures, their colors and how long each is shown are read from it and kept in a file in the profile folder.
 * Nothing of that game comes with the port. symphony.c reads and draws, symphony_moves.c moves, symphony_page.c has him to
 * choose from. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pce/pce.h"

#define SYMPHONY_FILE "symphony_richter.bin"                  /* in the profile folder */

/* Reads the disc image (.cue, .chd) and writes `file`. False: `err` says why. */
bool symphony_read_disc(const char *disc, const char *file, char *err, int err_len);
/* His pictures from that file; false: it isn't there, or isn't one. */
bool symphony_load(const char *file);
bool symphony_loaded(void);

/* Before every frame: can he be chosen, and is the Run control held? Nothing changes with `ready` false; whoever plays as
 * him then is this game's Richter. */
void symphony_frame(Pce *p, bool ready, bool run_held);
/* Does he play? */
bool symphony_plays(const Pce *p);
/* A state from a version in which he was always Richter has just been loaded: he is the one who plays in it, then. */
void symphony_state_loaded(Pce *p);

/* PLAYER CHANGE: who can come next when there is a choice (he can be chosen). */
bool symphony_can_be_chosen(void);
int symphony_who_plays(const Pce *p);                         /* 0 Richter, 1 Maria, 2 he */
int symphony_next(int player, bool maria, int way);
extern const char *const SYMPHONY_NAMES[3];
/* The one the game's own GAME OVER menu has at PLAYER CHANGE just now; -1: it isn't there. */
int symphony_at_game_over(const Pce *p);
/* PLAYER CHANGE, from the menu on the port's pause screen: the game changes to `player` when its next frame begins, and
 * starts the stage again (-1: it doesn't after all). Has it still to? */
void symphony_change(int player);
bool symphony_changing(void);
/* At the start: what this keeps goes with the save states. After view_start (widescreen.h). */
void symphony_start(void);

/* ---- between the two files ---- */

/* One of his pictures: how far its left edge and top are from his middle, facing right */
typedef struct { int x, y, w, h; } SymphonyPicture;
const SymphonyPicture *symphony_picture(int n);              /* NULL: none */

/* What he does, picture by picture: so many frames, which picture. Behind the last one frames is 0: it starts over at
 * `picture`; or STAYS. */
typedef struct { uint16_t frames, picture; } SymphonyStep;
enum { SYMPHONY_STAYS = 0xFFFF };
enum SymphonyAct {
    SY_LOOKS_UP, SY_STOPS_RUNNING, SY_STANDS, SY_WALKS, SY_LANDS_LOW, SY_CROUCHES, SY_LANDS, SY_GOES_DOWN, SY_GETS_UP,
    SY_JUMPS_UP, SY_JUMPS, SY_COMES_DOWN, SY_FALLS, SY_FLIPS, SY_RUNS, SY_SLIDES, SY_KICKS, SY_TURNS_AWAY, SY_RISES,
    SY_DASHES, SY_ACTS
};
const SymphonyStep *symphony_act(int act);

/* symphony_page.c: on a file's page. The picture for so many frames after he has been chosen (-1: he isn't), and his
 * name's plate from what is in video RAM: straight, tilted away, tilted towards us; 64 by 16, in the page's colors. */
enum { SYMPHONY_PLATES = 3 };
uint8_t symphony_stands(int frames);
const uint8_t *symphony_plate(const Pce *p, int which);

/* symphony_moves.c: puts what the game's code asks for in place, or takes it away */
void symphony_moves_on(Pce *p, bool ready, bool run_held);
void symphony_moves_go_with_states(void);
