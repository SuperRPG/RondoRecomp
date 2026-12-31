/* Plays a recorded run (its pads frame by frame of the game's own, as decomp/tools/lockstep.c does) from one of the
 * states the tour tool keeps (KEYS), for headless captures of any part of the game. */
#pragma once

#include "pce/pce.h"

/* The state into the machine and the pads ready; NULL, or what is wrong. */
const char *replay_start(Pce *p, const char *state_path, const char *pads_path);
/* Keeps the machine as it is now as one of those states, for the tour tool. */
void replay_keep(Pce *p, const char *state_path);
unsigned replay_frame(void);         /* the run's frame the game is at */
uint8_t replay_pad(void);            /* its pad: a long frame reads it after the screen has ended */
