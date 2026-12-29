/* Widescreen on the decompiled game (decomp/include/view.h): works out, each time the game has moved its camera,
 * which part of the level the picture shows, tells the game's code how far that is past its own 256 pixels, and
 * draws it from the level's data (level.h). Any width up to PCE_FB_MAX_W. */
#pragma once

#include <stdbool.h>

#include "pce/pce.h"

typedef struct {
    int side;                /* extra pixels wanted on each side (0: 4:3) */
    bool keep_centered;      /* Level ends off: past a room's end the picture goes on over what is beyond its wall */
    bool walls_black;        /* Room sides off: black past the walls, not the room mirrored */
    bool open_arenas;        /* Open arenas: in a few bosses' the hero can go as far as the picture shows */
    bool near_spawns;        /* Spawn distance near: things are made where the 4:3 game makes them */
} ViewOptions;

/* Once, before any state is saved or loaded: what the picture shows goes with them. */
void view_start(void);
/* Before every emulated frame. */
void view_frame(Pce *p, const ViewOptions *o);

/* Smooth scrolling is told whose sprites come (view.h, sprites_come). */
void view_tell_sprites(void (*come)(int slot));
/* Run is told when the hero has done his part of the frame (view.h, hero_did). */
void view_tell_hero(void (*did)(void));

/* The game plays one of its sounds in the next frame. */
void view_play_sound(int id);

/* Is the game in play, or its last picture of it still up (GAME OVER over it): what view_frame shows wide? */
bool view_in_play(const Pce *p);

/* A story scene shown wide, before each of its frames: what its figures have past the screen's edges is made too, up to
 * `side` pixels. */
void view_of_scene(int side);

/* The extra pixels on each side that fill a window of this shape, the game's 256 pixels being shown at
 * picture_aspect (4:3, or 256:224 with square pixels). */
int view_extent(double window_aspect, double picture_aspect);

/* Diagnostics: where the last picture's room and the picture are, in the level: walls, the picture's left edge. */
typedef struct { int wall_left, wall_right, picture_left, side; } ViewPlace;
ViewPlace view_place(void);
