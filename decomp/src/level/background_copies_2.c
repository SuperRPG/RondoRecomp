/* The backgrounds' code again (backgrounds.c), the other half of background_copies.c: the rooms of stages 2' and 3 and
 * their other routes. None of stage 6's rooms or of those at the end of stage 5 is like them, but for the river. */
#include "backgrounds.h"

/* ---- stage 6 ---- */

void bridge_s6_scrolls(void)
{
    bridge_s6_scrolls_part(3);
}

void bridge_broken_s6_scrolls(void)
{
    bridge_s6_scrolls_part(4);
}

void bridge_s6_scrolls_part(u8 a)
{
    sky_and_level_layers(&STAGE6_COPY, a, 0x60);
}

void river_s6_scrolls(void)
{
    sky_and_level_layers(&STAGE6_COPY, 8, 0);
}

void sky_and_level_s6_scroll(u8 a)
{
    sky_and_level_layers(&STAGE6_COPY, layers.squares[0], a);
}

void church_s6_scrolls(void)
{
    church_layers(&STAGE6_COPY);
}

void candles_s6_scroll(void)
{
    candles_layers(&STAGE6_COPY);
}

void grotto_s6_scrolls(void)
{
    grotto_layers(&STAGE6_COPY);
}

void lake_cave_s6_scrolls(void)
{
    lake_cave_layers(&STAGE6_COPY);
}

void stairs_early_s6_scroll(void)
{
    stairs_layers(&STAGE6_COPY, 3);
}

void stairs_s6_scroll(void)
{
    stairs_layers(&STAGE6_COPY, 7);
}

void stairs_s6_scroll_across(void)
{
    level_scrolls_across_s6();
}

/* ---- the end of stage 5 ---- */

void bridge_s5_end_scrolls(void)
{
    bridge_s5_end_scrolls_part(3);
}

void bridge_broken_s5_end_scrolls(void)
{
    bridge_s5_end_scrolls_part(4);
}

void bridge_s5_end_scrolls_part(u8 a)
{
    sky_and_level_layers(&STAGE5_END_COPY, a, 0x60);
}

/* the fight on the mast */
void river_s5_end_scrolls(void)
{
    sky_and_level_layers(&STAGE5_END_COPY, 8, 0);
}

void sky_and_level_s5_end_scroll(u8 a)
{
    sky_and_level_layers(&STAGE5_END_COPY, layers.squares[0], a);
}

void church_s5_end_scrolls(void)
{
    church_layers(&STAGE5_END_COPY);
}

void candles_s5_end_scroll(void)
{
    candles_layers(&STAGE5_END_COPY);
}

void grotto_s5_end_scrolls(void)
{
    grotto_layers(&STAGE5_END_COPY);
}

void lake_cave_s5_end_scrolls(void)
{
    lake_cave_layers(&STAGE5_END_COPY);
}

void stairs_early_s5_end_scroll(void)
{
    stairs_layers(&STAGE5_END_COPY, 3);
}

void stairs_s5_end_scroll(void)
{
    stairs_layers(&STAGE5_END_COPY, 7);
}

void stairs_s5_end_scroll_across(void)
{
    level_scrolls_across_s5_end();
}
