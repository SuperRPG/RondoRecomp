/* Drawing a subtitle (subtitles.h) over the picture: one or two lines, light letters with a
 * dark edge, centered near the bottom of the picture; `above` the game's own captions. */
#pragma once

#include <SDL3/SDL.h>
#include <stdbool.h>

/* picture: where the game's picture is on the screen (video_draw) */
void subtitle_draw(SDL_Renderer *ren, SDL_FRect picture, const char *text, bool above, float fade);
