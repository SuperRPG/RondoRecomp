/* The story's pictures in a wide picture (the intro, and the prologue before the first stage). Most are painted for the
 * game's own 256 pixels and stay as they are, in the middle; some have more of themselves in video memory than the game
 * ever shows, or go on evenly. Which one is up is read from the game's own script (decomp/src/scenes/opening.c and
 * scene_script.c), so it is right for every disc and from any save state. No SDL here (the headless tool uses it too). */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

/* The picture the running script has put up last: which scene's, times 256, and its number in that scene's table of
 * tiles. 0: no scene, or no picture yet. */
enum { STORY_OPENING = 1, STORY_TITLE = 1, STORY_PROLOGUE, STORY_MARIA, STORY_TERA, STORY_IRIS, STORY_ANNETTE, STORY_CAPTIVE,
       STORY_ENDING, STORY_ENDING_MARIA };
int pictures_now(const Pce *p);

/* Before a frame of the logo, the intro or a story scene, for a picture `side` pixels wider at each side: what is beside
 * the game's own 256 (video.h: vdc_set_side_source). mirrors: paintings go on mirrored, else black. sprites_beside: what
 * the game puts past its screen's edges is to be seen. False: no such scene. */
bool pictures_wide(const Pce *p, int side, bool mirrors, bool *sprites_beside);
/* After it. */
void pictures_after_frame(Pce *p);
