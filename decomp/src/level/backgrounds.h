/* What a room's background does each frame, by kind of room (layers.background, from the room's data). The code is on
 * the disc three times, with its tables and what it calls at other addresses: for most areas, for stage 6, and for the
 * end of stage 5. The bodies (..._layers) are written once, for all three. */
#pragma once

#include "objects.h"

/* the kinds, in the order all three tables of routines have */
enum {
    ACROSS, DOWN, BOTH_WAYS,                                 /* the level alone, scrolling these ways */
    GARDEN,                                                  /* stage 2: trees and statues in the rain */
    SHAKING_ROOM, SHAKING_ROOM_TOO,                          /* stage 2: something big is coming */
    FAR_SCENERY,                                             /* stage 2's end, stage 3': objects far behind the room */
    STAIRS_EARLY,                                            /* in no room */
    CHURCH, CANDLES,                                         /* stage 3 */
    BRIDGE, BRIDGE_BROKEN,                                   /* stage 2'; the first in stage 5' too */
    RIVER,                                                   /* stage 2', below the bridge; stage 5's end */
    BOSS_ROOM,
    GROTTO,                                                  /* stage 3' */
    FOREST,                                                  /* the prologue */
    CASTLE_GATE,                                             /* stage 1's end */
    SKY_ALONE,                                               /* in no room */
    VILLAGE, TOWN,                                           /* stage 1, both on fire */
    HARBOR,                                                  /* stages 5 and 5' */
    SHIP, SHIP_DECK,                                         /* stage 5 */
    WATERFALL,                                               /* stage 4' */
    DOWN_TOO,
    CASTLE_WALL,                                             /* stage 7 */
    STAIRS,                                                  /* stage 3 */
    LAKE,                                                    /* the last stage */
    DARK_CORRIDOR,                                           /* stage 4 */
    LAKE_CAVE                                                /* stage 3' */
};

typedef struct {
    u16 signs;                                               /* for layer_moves_x and layer_moves_y */
    void (*scrolls_across)(void);                            /* level_scrolls_across, level_scrolls_part */
    void (*scrolls_part)(u8 squares, u8 y);
    void (*column_if_due)(u8 layer, u8 left);
    void (*row_if_due)(u8 layer, u8 up);
} Copy;
extern const Copy MAIN_COPY, STAGE6_COPY, STAGE5_END_COPY;

/* a frame of it, and the routine of the room's kind */
void background_frame(void (*by_kind)(void));
void background_routine(u16 routines);

void village_layers(const Copy *copy);
void town_layers(const Copy *copy);
void castle_gate_layers(const Copy *copy);
void garden_layers(const Copy *copy);
void shaking_room_layers(const Copy *copy);
void far_scenery_layers(const Copy *copy);
void sky_and_level_layers(const Copy *copy, u8 squares, u8 y);
void church_layers(const Copy *copy);
void candles_layers(const Copy *copy);
void grotto_layers(const Copy *copy);
void lake_cave_layers(const Copy *copy);
void stairs_layers(const Copy *copy, u8 first_page);
void dark_corridor_layers(const Copy *copy);
void waterfall_layers(const Copy *copy);
void harbor_layers(const Copy *copy);
void ship_layers(const Copy *copy);
void clouds_pass(void);
void castle_wall_layers(const Copy *copy);
void lake_layers(const Copy *copy);
