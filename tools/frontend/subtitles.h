/* English subtitles for what is spoken (Audio > Subtitles): the Japanese disc's opening
 * narration (in German, with Japanese captions), its story scenes and both endings, and the
 * lines bosses speak in the stages, which the English patch leaves in Japanese too. The rest of
 * the English patch is dubbed and has none.
 *
 * Translated for this port from what is said, not taken from any release of the game. A line
 * is found by the sound being played (the CD audio track, the voice streamed from the disc,
 * or the voice clip's own bytes) and how far into it the sound is, so it keeps step with the
 * voice through pauses, rewind, save states and Fast-forward. No SDL here, so the headless
 * tool can test it. */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

/* The line to show now, NULL if none. `japanese`: the disc is the Japanese original. *above:
 * the game has captions of its own at the bottom of the picture, so this goes over them.
 * *fade: 0-1, as the line comes and goes. */
const char *subtitles_line(const Pce *p, bool japanese, bool *above, float *fade);
