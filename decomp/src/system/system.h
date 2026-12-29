/* What the resident code works with: memory's windows, the video chip, the modes of the game. */
#pragma once

#include "objects.h"

/* Two zero bytes in the resident code: work RAM is cleared by copying them over and over. */
enum { ZEROS = 0x4003 };
static inline void clear_ram(u16 from, u16 bytes) { tai(ZEROS, from, bytes); }

/* boot.c: what runs before all else. It doesn't come back. */
void boot_program(void);

/* The windows for code and data are of 8 KB: 4 is $8000, 5 $A000, 6 $C000. The banks are counted from game.first_bank.
 * The resident code is always at $4000-$7FFF (windows 2 and 3); what a mode of the game brings along is in window 4. */
enum {
    RESIDENT = 2, PROGRAM = 3, EFFECTS = 4, EFFECTS_DATA = 7, SPRITES = 0x0A, EFFECTS_PICTURES = 0x0C, SOUND = 0x0D
};
static inline void set_window(int window, u8 bank) { set_bank(window, game.first_bank + bank); }

/* the effects' entries, and the program's: each mode has its own there */
enum { COLORS_WORK = 0x8003 };
enum {
    PROGRAM_WORKS = 0x8000, TITLE_LEAVES_WORKS = 0x8003, TITLE_WORKS = 0x8006, TITLE_FIGURES_WORK = 0x8009,
    FILE_MENU_WORKS = 0x800C
};

/* ---- the video chip ---- */
enum {                                                       /* its registers */
    CHIP_WRITES_AT, CHIP_READS_AT, CHIP_DATA, CHIP_CONTROL = 5, CHIP_SPLIT_LINE, CHIP_SCROLL_X, CHIP_SCROLL_Y,
    CHIP_LINE_STARTS = 0x0A, CHIP_LINE_SHOWN, CHIP_LINES = 0x0D, CHIP_SPRITE_TABLE = 0x13
};
/* in register 5: which interrupts there are, and what is shown */
enum { SPLIT_WANTED = 4, BLANK_WANTED = 8, SPRITES_ON = 0x40, BACKGROUND_ON = 0x80 };
enum { IT_IS_A_SPLIT = 4, IT_IS_THE_BLANK = 0x20 };                                      /* game.interrupts */

static inline void chip_put(u16 value)
{
    io_wr(0x0002, value);
    io_wr(0x0003, value >> 8);
}
static inline void chip_set(u8 chip_register, u16 value)
{
    vdc_select(chip_register);
    chip_put(value);
}

/* What the chip is told for a split where line n of the picture (from 0) begins something new: its count starts at $40,
 * and the interrupt comes a line early. ROW(n) is the height to scroll to there for row n of the map: the chip goes on
 * from the one it is given. */
#define LINE(n) ((n) + 0x3F)
#define ROW(n) ((n) - 1)
enum { SPLITS = 0x44E9 };                    /* the routines for that (splits.c), by game.raster */

/* the color chip: which of the 512 colors comes next */
static inline void color_select(u16 color)
{
    io_wr(0x0402, color);
    io_wr(0x0403, color >> 8);
}

/* ---- the modes of the game (game.mode) ---- */
enum { LOGO, TITLE_LEAVES, TITLE, DEMO, FILE_MENU, PLAY, NEXT_AREA, GAME_OVER, DEMO_ENDS, SCENE, PROLOGUE };

enum { NOBODY = 0xFF, NO_AREA = 0xFF };                      /* game.hero_loaded, game.area */
enum { NO_FILE = 0x80 };                                     /* game.file */

/* what else is wanted (game.wants): a routine sets one of these, and the mode sees it in the same frame */
enum { WANTS_LAST_ROOMS = 1, WANTS_RESCUE = 2, WANTS_ENDING = 4, WANTS_PROLOGUE = 8, WANTS_TACTIC = 0x10 };

/* data_load: what is on the disc, by number. Of most there are two: the pictures, and the program with its tables. */
enum {
    DATA_MARIA_RESCUED = 2, DATA_MENUS = 4, DATA_PLAY = 5, DATA_MENU_PICTURES = 6, DATA_PROLOGUE = 7,
    DATA_TERA_RESCUED = 0x0A, DATA_IRIS_RESCUED = 0x0C, DATA_ANNETTE_RESCUED = 0x0E, DATA_ENDINGS = 0x58,
    DATA_CAPTIVE = 0x5C, DATA_LAST_ROOMS = 0x5E
};
enum { SAMPLES_LAST_ROOMS = 0x22, SAMPLES_MENUS = 0x24 };    /* samples_load */
