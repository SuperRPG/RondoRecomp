/* The menus, the continue screen and the ending drawn wide: the VDC draws extra columns on both sides of the
 * 256-pixel picture (vdc.wide), and their backgrounds are carried on into them. Play itself is wide by the game's
 * own code (widescreen.h). No SDL here, so the headless tool uses it too.
 *
 * Up to 1.6, play was widened by small changes to the game's machine code, put in as it ran, and save states of
 * those versions hold them: they are taken out here, each checked against its bytes first. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pce/pce.h"

/* How far past each side of the game's 256 pixels those versions' picture reached at most (16:9, square pixels) */
#define WIDE_MAX 72

typedef struct Wide {
    int want;              /* requested extension per side, pixels (0 = off) */
    bool edges;            /* level edges: the picture moves over at a room's end instead
                            * of showing black past its wall */
    bool menus;            /* the title and file menus drawn wide too (their backgrounds
                            * carried on past the sides) */
    bool near_spawns;      /* objects made where the 4:3 game makes them (64 px out), not
                            * further out to come into the wider picture from beyond it */
    bool room_sides;       /* rooms and scenes kept 4:3 shown mirrored beside the picture,
                            * fading to black (else black) */
    bool open_arenas;      /* boss rooms one screen wide with no wall at their sides shown
                            * wide and walkable to the picture's edges */
    /* results of the last wide_screens(), for the frame that follows it */
    int active;            /* extension drawn (0 = original 4:3 picture) */
    bool zoom;             /* the picture's original 256 pixels to be shown filling the wide
                            * screen, its top and bottom cut alike (the ending's scenes: the
                            * host scales them at the screen's own size, the frame keeps 4:3) */
    int menu_good;         /* frames in a row a menu's sides could be filled (to MENU_FRAMES) */
    int menu_bad;          /* ... and since then could not */
    int menu_bxr, menu_moved;   /* a menu's sideways scroll last frame, frames it has not moved */
} Wide;

/* frames in a row a menu's sides must fill before it is drawn wide */
#define MENU_FRAMES 8
/* frames a wide menu stays wide with its last sides while they cannot be filled */
#define MENU_HOLD 60

/* Call before every emulated frame: sets the menus', the continue screen's and the ending's width. */
void wide_screens(Wide *w, Pce *p);
/* Takes those changes out of the game, for when its C takes over from the CPU (port.h: decomp_takes_over). */
void wide_undo(Pce *p);
