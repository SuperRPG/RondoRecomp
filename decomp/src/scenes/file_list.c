/* The file menu's lists of the three files: name and percentage of each, eight skulls for one that is empty. The first
 * page has one, and below it what else can be done: a new game, another name, delete, copy. Those lead to a page with a
 * list of its own, where the files that can't be taken for that are dark. */
#include "file_menu.h"

/* where on the background; three entries for each list, one for each file */
enum { NAME_PLACES = 0xA894, PERCENT_PLACES = 0xA845 };
enum { FIRST_PAGE = 0, CHOICE = 3, COPY = 9 };               /* the lists' first entries there */
enum { CHOICE_ITEMS = 7, COPY_ITEMS = 10 };                  /* ... and the first of their files as items to be lit */

/* the first page's items, by their number as chosen; menu_item_lit counts from 0 */
enum { FIRST_FILE = 1, NEW_GAME = 4, CHANGE_NAME, DELETE_FILE, COPY_FILE };
#define page_item rd(0x7DFF)                                 /* the one taken */

static void item_can_be_chosen(u8 item, bool can)
{
    menu_item_lit(item - 1, can);
    if (can) menu_item_on(item);
    else menu_item_off(item);
}

static u8 file_of(u8 entry)
{
    return entry % 3;
}

/* ---- the entries ---- */

void file_name_put(u8 entry)
{
    cells_write_from(nth(NAME_PLACES, entry));
    u8 start = rd(FILES + file_of(entry));
    for (int n = 0; n < 8; n++) cell_put(rd(FILE_NAME + (u8)(start + n)), TEXT);
}

/* gives tmp[8], tmp[9] */
void file_percent_put(u8 entry)
{
    enum { BLANK = 0x20 };
    cells_write_from(nth(PERCENT_PLACES, entry));
    file_counts_percent(file_of(entry));
    if (tmp[9] == 0) {
        cell_put(BLANK, TEXT);
        menu_puts_two_digits(tmp[8]);
    } else {
        menu_puts_digit(1);                                   /* 100 */
        menu_puts_two_digits(0);
    }
}

/* ---- the lists ---- */

#define games bios.bl                                        /* how many files have one */

/* The first page. A new game needs an empty file, a new name or deleting one with a game, copying both.
 * gives tmp[8], tmp[9] */
void file_list_shows(void)
{
    games = 0;
    for (u8 file = 0; file < 3; file++) {
        bool has_game = rd(FILE_REACHED + rd(FILES + file)) & 1;
        if (has_game) {
            menu_item_on(FIRST_FILE + file);
            file_name_put(FIRST_PAGE + file);
            games++;
        } else {
            menu_item_off(FIRST_FILE + file);
            file_name_skulls(file);
        }
        file_percent_put(FIRST_PAGE + file);
        menu_item_lit(file, has_game);
    }
    item_can_be_chosen(CHANGE_NAME, games != 0);
    item_can_be_chosen(DELETE_FILE, games != 0);
    if (games == 0 || games == 3) {
        item_can_be_chosen(NEW_GAME, games == 0);
        item_can_be_chosen(COPY_FILE, false);
    } else {
        item_can_be_chosen(COPY_FILE, true);
        file_list_new_game_on();
    }
}

void file_list_new_game_on(void)
{
    item_can_be_chosen(NEW_GAME, true);
}

/* Which file: an empty one for a new game, otherwise one with a game. */
void file_choice_shows(void)
{
    bool wants_game = page_item != NEW_GAME;
    for (int file = 2; file >= 0; file--) {
        bool empty = menu_item_is_off(FIRST_FILE + file);
        if (!empty) file_name_put(CHOICE + file);
        menu_item_lit(CHOICE_ITEMS + file, empty != wants_game);
    }
}

/* COPY: which file (0), and then which of the empty ones it goes to (1).
 * gives tmp[8], tmp[9] */
void file_copy_shows_files(u8 to)
{
    for (int file = 2; file >= 0; file--) {
        bool empty = menu_item_is_off(FIRST_FILE + file);
        if (!empty) {
            file_name_put(COPY + file);
            file_percent_put(COPY + file);
        }
        menu_item_lit(COPY_ITEMS + file, !empty ^ to);
    }
}

/* ---- a page's figures ---- */

/* The objects that are on it, by a list: the first one's slot, the picture it is on (they are side by side), and for
 * each its place and picture. The slot after the last one is empty then. */
void menu_puts_figures(u8 page)
{
    enum { FIGURE_LISTS = 0xA55A, FIGURES = 4 };              /* (and their sheet) */
    u16 at = nth(FIGURE_LISTS, page);
    u8 slot = rd(at), x_page = rd(at + 1);
    object_clear(slot);
    for (at += 2; rd(at) != 0; at += 3) {
        obj.x[slot] = rd(at);
        obj.x_page[slot] = x_page;
        obj.y[slot] = rd(at + 1);
        obj.picture[slot] = rd(at + 2);
        obj.sheet[slot] = FIGURES;
        slot++;
        object_clear(slot);
    }
}

/* ---- a game starts ---- */

/* What the chosen file knows is the game's from here on. */
void file_sets_progress(void)
{
    enum { MAIDENS = 0, CONTINUES = 1, REACHED = 3, REACHED_MARIA = 8, CLEARED = 0x0D, CLEARED_MARIA = 0x12 };
    u8 start = file_starts();
    progress[MAIDENS] = rd(FILE_MAIDENS + start);
    progress[CONTINUES] = rd(FILE_CONTINUES + start);
    progress[CONTINUES + 1] = rd(FILE_CONTINUES + 1 + start);
    for (int n = 0; n < 5; n++) {
        u8 at = start + n;
        progress[REACHED + n] = rd(FILE_REACHED + at);
        progress[REACHED_MARIA + n] = rd(FILE_REACHED_MARIA + at);
        progress[CLEARED + n] = rd(FILE_CLEARED + at);
        progress[CLEARED_MARIA + n] = rd(FILE_CLEARED_MARIA + at);
    }
}
