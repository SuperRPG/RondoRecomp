/* What happens at a place in a room without an object that does it: entries of the kind EVENT in the rooms' lists
 * (objects/spawn.c) name one of these. It is run once, when the camera gets there. */
#include "objects.h"

/* Stage 2: what the Behemoth does begins no more, and it doesn't come (game.stage_flag is also set when it dies). */
void event_behemoth_stays_away(void)
{
    game.stage_flag = 1;
}

/* Stages 2' and 3: from here on the slots' sprites are drawn in another order. (What for isn't known.) */
void event_sprites_reordered(void)
{
    game.sprite_order = 1;
}

/* Stage 3', below the fall into the water: while falling nothing could hit the hero. */
void event_hero_can_be_hit(void)
{
    obj.side[HERO] = 1;
}

/* Stages 5 and 5': the sound chip begins a tune of its own. */
void event_tune_starts(void)
{
    play_sound(0x58);
}

/* Stage 5: and that fades out. */
void event_music_fades(void)
{
    enum { FADE_OUT = 0xFE };
    play_sound(FADE_OUT);
}

/* Stage 7: what is in slot $41 there is 8 pixels farther to the right for Maria. */
void event_marias_object_moves(void)
{
    if (game.character != 0) obj.x[0x41] += 8;
}
