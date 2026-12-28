/* The backgrounds' code again (backgrounds.c), as it is loaded for stage 6 and for the end of stage 5. All kinds of
 * room are there, though these areas have few of them. */
#include "backgrounds.h"

/* ---- stage 6 ---- */

void background_s6_moves(void)
{
    background_frame(background_s6_by_kind);
}

/* (its rooms have only ACROSS and BOSS_ROOM) */
void background_s6_by_kind(void)
{
    background_routine(0xA46F);
}

void village_s6_scrolls(void)
{
    village_layers(&STAGE6_COPY);
}

void town_s6_scrolls(void)
{
    town_layers(&STAGE6_COPY);
}

void castle_gate_s6_scrolls(void)
{
    castle_gate_layers(&STAGE6_COPY);
}

void garden_s6_scrolls(void)
{
    garden_layers(&STAGE6_COPY);
}

void shaking_room_s6_scrolls(void)
{
    shaking_room_layers(&STAGE6_COPY);
}

void far_scenery_s6_scrolls(void)
{
    far_scenery_layers(&STAGE6_COPY);
}

void dark_corridor_s6_scrolls(void)
{
    dark_corridor_layers(&STAGE6_COPY);
}

void waterfall_s6_scrolls(void)
{
    waterfall_layers(&STAGE6_COPY);
}

void harbor_s6_scrolls(void)
{
    harbor_layers(&STAGE6_COPY);
}

void ship_s6_rocks(void)
{
    ship_layers(&STAGE6_COPY);
}

void castle_wall_s6_scrolls(void)
{
    castle_wall_layers(&STAGE6_COPY);
}

void lake_s6_scrolls(void)
{
    lake_layers(&STAGE6_COPY);
}

void ship_deck_s6_rocks(void)
{
    clouds_pass();
    ship_s6_rocks();
}

/* ---- the end of stage 5 ---- */

void background_s5_end_moves(void)
{
    background_frame(background_s5_end_by_kind);
}

/* (DOWN_TOO, and RIVER for the fight) */
void background_s5_end_by_kind(void)
{
    background_routine(0xA476);
}

void village_s5_end_scrolls(void)
{
    village_layers(&STAGE5_END_COPY);
}

void town_s5_end_scrolls(void)
{
    town_layers(&STAGE5_END_COPY);
}

void castle_gate_s5_end_scrolls(void)
{
    castle_gate_layers(&STAGE5_END_COPY);
}

void garden_s5_end_scrolls(void)
{
    garden_layers(&STAGE5_END_COPY);
}

void shaking_room_s5_end_scrolls(void)
{
    shaking_room_layers(&STAGE5_END_COPY);
}

void far_scenery_s5_end_scrolls(void)
{
    far_scenery_layers(&STAGE5_END_COPY);
}

void dark_corridor_s5_end_scrolls(void)
{
    dark_corridor_layers(&STAGE5_END_COPY);
}

void waterfall_s5_end_scrolls(void)
{
    waterfall_layers(&STAGE5_END_COPY);
}

void harbor_s5_end_scrolls(void)
{
    harbor_layers(&STAGE5_END_COPY);
}

void ship_s5_end_rocks(void)
{
    ship_layers(&STAGE5_END_COPY);
}

void castle_wall_s5_end_scrolls(void)
{
    castle_wall_layers(&STAGE5_END_COPY);
}

void lake_s5_end_scrolls(void)
{
    lake_layers(&STAGE5_END_COPY);
}

void ship_deck_s5_end_rocks(void)
{
    clouds_pass();
    ship_s5_end_rocks();
}
