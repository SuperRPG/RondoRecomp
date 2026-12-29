/* Richter as he is in Symphony of the Night: his pictures and his moves, in place of this game's (Gameplay >
 * Symphony's Richter; the decompiled game only, off by default).
 *
 * The player gives a disc image of their own copy of Symphony of the Night (PlayStation, the American version), once:
 * his pictures, their colors and how long each is shown are read from it and kept in a file in the profile folder.
 * Nothing of that game comes with the port. symphony.c reads and draws, symphony_moves.c moves. */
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

/* Before every frame: does he play so, and is the Run control held? Nothing changes with `on` false. */
void symphony_frame(Pce *p, bool on, bool run_held);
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

/* symphony_moves.c: puts what the game's code asks for in place, or takes it away */
void symphony_moves_on(Pce *p, bool on, bool run_held);
void symphony_moves_go_with_states(void);
