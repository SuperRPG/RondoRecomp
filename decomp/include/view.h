/* A picture wider than the game's own 256 pixels. All zero: the game as it was, which is what check.c and
 * lockstep.c compare. */
#pragma once

#include "game.h"

typedef struct {
    bool on;
    int left, right;                 /* how far the picture reaches past the game's 256 pixels now */
} View;
extern View view;

/* The port's (tools/frontend/view.c). view_camera_moved: called when the camera has moved for the frame,
 * before anything is made, moved or drawn for where it is now; sets `view`. view_cell: the background map's
 * entry at a pixel of the level, from the area's data; what the map in video RAM doesn't hold. */
extern void (*view_camera_moved)(void);
extern u16 (*view_cell)(int x, int y);

/* What the wide picture has to remember goes with the save states: work RAM the game leaves alone. */
#define VIEW_RAM (&ram[0x0600])
enum { VIEW_RAM_SIZE = 0x80 };

/* an object's place on the game's screen, which starts at 0, 0 */
#define AT_X(x) ((s16)(A_2B70[x] << 8 | A_2BC8[x]))
#define AT_Y(x) ((s16)(A_2C78[x] << 8 | A_2CD0[x]))

/* Is it past the picture's sides? In 4:3: is its X outside the 256 pixels, as the game asks with X's high byte. */
static inline bool out_of_sight(int x) { return x < -view.left || x >= 256 + view.right; }
