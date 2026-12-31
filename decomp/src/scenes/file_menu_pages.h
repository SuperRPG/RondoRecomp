/* The file menu's three pages, which lie side by side: what file_menu.c, file_choices.c, name_page.c and
 * file_flames.c share.
 *
 * The first one lists the files, and what can be done with them. The second one is the page of the file chosen
 * there, or the list to choose from for a new game, another name, deleting or copying. The third is for the letters
 * of a name, or a file's tactics or sound test. */
#pragma once

#include "file_menu.h"

/* where a file starts, by its number on the screen: 1 to 3 */
#define file_start(number) rd(FILES - 1 + (number))
enum { FILE_SIZE = 0x30, NAME_LETTERS = 8, SKULL = 0x3D, CRUMBLING_SKULL = 0xFF, BLANK = 0x20 };

/* the menu's notes */
enum {
    NO_STAGE_SELECT = 0x7DDB,        /* not yet, for this file */
    WANTS_TACTICS = 0x7DDC,          /* on the third page: 1 the tactics, 0 the sound test */
    COPY_TO = 0x7DE6,
    COPY_FROM = 0x7DE7,
    NAMED_FILE = 0x7DF1,             /* which file gets a name */
    PAGE_WANTED = 0x7DFB,            /* where the scrolling ends, or where it began when it goes back */
    SCROLLED = 0x7DFC,               /* going back, how far: pages, pixels, 256ths */
    COUNTDOWN = 0x7DFE,              /* (and this) */
    MAIN_ITEM = 0x7DFF               /* what has been chosen on the first page */
};

/* the screens (game.phase) that file_menu.h doesn't have; 3 to 6 are the lists for NEW_GAME to COPY_FILE */
enum { FIRST_PAGE_WORKS = 1, TO_FIRST_PAGE = 8, TO_THIRD_PAGE,
       NAME_PAGE = 0x0B, STAGE_SELECT_PAGE, SAVE_TROUBLE_PAGE, SOUND_TEST_PAGE, TACTICS_PAGE };

/* What can be chosen: where the red flames are. */
#define item_at obj.timer[HERO]
enum {
    HEADLINE = 0,                    /* no choice: they burn there while the pages scroll */
    /* the first page */
    FIRST_FILE = 1, NEW_GAME = 4, CHANGE_NAME, DELETE_FILE, COPY_FILE,
    /* the second: the lists of the three files, and a file's own page */
    NO_CHOICE = 8, CHOICE_FILE, CHOICE_END = 0x0C,
    COPY_LIST_FILE = 0x0E, COPY_LIST_END = 0x11,
    START_GAME = 0x13, OTHER_HERO, STAGE_SELECT, TACTICS, SOUND_TEST,
    /* the third */
    LETTERS_TITLE = 0x18, TUNES_ITEM = 0x1C, TACTICS_ITEM
};
/* menu_item_up_or_down: which of them belong together */
enum { MAIN_ITEMS, CHOICE_ITEMS, COPY_ITEMS, FILE_ITEMS };
#define main_item_is_file(item) ((item) < NEW_GAME)

/* the objects */
enum { RED_FLAMES = 0, LETTER_RINGS = 2, FLAME_SHEET = 4 };
#define goal_x obj.v2
#define goal_y obj.v3
#define on_its_way obj.v1
#define ring_column obj.timer[LETTER_RINGS]                  /* which letter is chosen */
#define ring_row obj.v4[LETTER_RINGS]
