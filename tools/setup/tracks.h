/* Discs whose audio tracks aren't CD audio: some copies, of the translated disc above all, come with MP3, Ogg Vorbis
 * or FLAC tracks, WAVs of another rate, or samples with their bytes the other way round. Played as CD audio those are
 * loud noise. */
#pragma once

#include <stdbool.h>

/* For Setup's own copy of a disc: such tracks are written as CD audio next to the others, and the cue sheet names
 * those. A disc that needs none of it is left as it is. False: a track couldn't be read or written (g_err). */
bool tracks_to_cd_audio(const char *cue);
