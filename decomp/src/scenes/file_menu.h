/* The file menu: what its screens share. The contents of the backup RAM lie at $7D00 while it is up, three files of
 * $30 bytes, and the menu's own notes after them. Its figures are objects, its texts are cells of the background. */
#pragma once

#include "objects.h"

/* a file: FILES has where each of the three starts, to be added to these */
enum {
    FILES = 0x9252,
    FILE_MAIDENS = 0x7D00,           /* those set free, a bit for each; bit 0 Maria, who can be played then */
    FILE_REACHED = 0x7D01,           /* five bytes: stages Richter has reached, bits 0-3, and their bosses, bits 4-7 */
    FILE_REACHED_MARIA = 0x7D06,     /* the same for Maria */
    FILE_CLEARED = 0x7D0B,           /* stages (and bosses' ends) finished, for the percentage */
    FILE_CLEARED_MARIA = 0x7D10,
    FILE_NAME = 0x7D15,              /* 8 letters */
    FILE_CONTINUES = 0x7D1D,         /* how often it went on after "game over": decimal, the lowest digits first */
    FILE_GOLD = 0x7D1F,              /* three bytes, the same */
    FILE_TACTICS = 0x7D22,           /* two bytes: a bit for each of the tactics bought */
    FILE_STARTED = 0x7D24            /* it has been played */
};
/* the menu's notes; those of a file by its number */
enum {
    TUNE_PLAYING = 0x7DDA,           /* the sound test's: 0 none yet, $FF stopped */
    FILE_TUNE = 0x7DDD,              /* the one chosen in the sound test */
    FILE_HERO = 0x7DE0,              /* 0 Richter, 1 Maria (more: view.h, PLAYS_GUEST) */
    FILE_STAGE = 0x7DE3              /* 0 to 12: 0, 1, 2, 2', 3, 3', 4, 4', 5, 5', 6, 7, 8 */
};
#define file_starts() rd(FILES + game.file)
#define file_has_maria(start) (rd(FILE_MAIDENS + (start)) & 1)
#define file_has_choice(start) (file_has_maria(start) || guests_ready != 0)     /* of who plays */

/* guests.c: those from another game on a file's page */
void file_page_guests_come(void);
void file_page_guests_leave(void);
void file_page_guests_move(void);
bool file_page_guest_is_chosen(void);
void file_page_changes_hero(u8 before, u8 player);

/* the menu's screens (game.phase) */
enum { FILE_PAGE = 7, FILE_PAGE_BACK = 0x0A, MENU_ENDS = 0x10 };

/* its sounds */
enum { SOUND_MOVES = 0x22, SOUND_CHOSEN = 0x3F, SOUND_REFUSED = 0x41 };

/* what follows goes to the background's cells from `cell` on, and comes from there too */
static inline void cells_write_from(u16 cell)
{
    vdc_select_write();
    io_wr(0x0002, cell);
    io_wr(0x0003, cell >> 8);
    vdc_select_data();
}
static inline void cells_change_from(u16 cell)
{
    vdc_select_read();
    io_wr(0x0002, cell);
    io_wr(0x0003, cell >> 8);
    cells_write_from(cell);
}
/* a letter in one of the palettes for them, or a digit: the font has the same signs in each */
enum { TEXT = 0x11, TEXT_DARK = 0x41, TEXT_BOUGHT = 0x51, TEXT_TOO_DEAR = 0x61, DIGITS = 0x10 };
static inline void cell_put(u8 sign, u8 palette)
{
    io_wr(0x0002, sign);
    io_wr(0x0003, palette);
}

/* A line of Japanese text: its place and colors, then the letters. */
static inline void text_put(u16 text)
{
    SET16(tmp[0], text);
    text_writes_line();
}
