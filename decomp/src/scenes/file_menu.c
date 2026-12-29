/* The file menu: how it opens, its first page, and the way from page to page.
 *
 * The backup RAM's contents are read first; without it the game says so and can still be played. The three pages lie
 * side by side in the background's map, and the picture scrolls from one to the next: a page is drawn while it is
 * still out of sight. */
#include "file_menu_pages.h"

enum { MENU_TUNE = 0x0E };

/* Its step (game.substep) is one of a screen's own: their routines are in `steps`. */
static void screen_step(u16 steps)
{
    call_at(nth(steps, game.substep));
}

/* ---- it opens ---- */

/* file_menu_finds_files, file_menu_loads_signs */
void file_menu_opens(void)
{
    screen_step(0x925A);
}

static void menu_tells_trouble(u8 what)
{
    game.choice = what;
    menu_goes_to(SAVE_TROUBLE_PAGE);
}

/* False: there is no backup RAM to work with. If the game has no file in it yet, it gets an empty one. */
static bool files_are_read(void)
{
    enum { NOT_FOUND = 1, NOT_FORMATTED = 0xFF, NO_ROOM = 1 };
    enum { NOT_SAVED = 0, NOT_READ = 1 };                    /* what is told */
    u8 result = backup_read();
    if (result == 0) return true;
    if (result != NOT_FOUND) {
        if (result != NOT_FORMATTED) {
            menu_tells_trouble(NOT_READ);
            return false;
        }
        backup_format();
    }
    for (int n = 0; n < 3 * FILE_SIZE; n++) wr(FILE_MAIDENS + n, 0);
    result = backup_write();
    if (result == 0) return true;
    while (result != NO_ROOM) idle();                        /* forever */
    menu_tells_trouble(NOT_SAVED);
    return false;
}

/* gives spare[0], spare[1] */
void file_menu_finds_files(void)
{
    screen_start_over();
    if (!files_are_read()) return;
    music_play(MENU_TUNE);
    for (int n = 0; n < 3; n++) wr(FILE_HERO + n, 0);
    for (int n = 0; n < 3; n++) wr(FILE_TUNE + n, 0);
    for (int file = 0; file < 3; file++) {
        game.file = file;
        wr(FILE_STAGE + file, file_last_stage());
    }
    menu_next_substep();
}

void file_menu_loads_signs(void)
{
    menu_items_all_off();
    tiles_put_0(0x0D);
    tiles_copy(0, 7);
    tiles_copy(1, 6);
    menu_goes_on();
}

/* ---- the first page: a file, or what to do with them ---- */

/* main_page_set_up, main_page_lists_files, main_page_choose */
void main_page_works(void)
{
    screen_step(0x9C29);
}

void main_page_set_up(void)
{
    enum { MAIN_FIGURES = 0 };
    tiles_put_0(0x0F);
    menu_puts_figures(MAIN_FIGURES);
    menu_flames_put_at(FIRST_FILE);
    menu_next_substep();
}

void main_page_lists_files(void)
{
    colors_animate_0(0x0E);
    file_list_shows();
    menu_next_substep();
}

void main_page_choose(void)
{
    if ((pads_pressed[0] & PAD_I) && !menu_item_is_off(item_at)) {
        wr(MAIN_ITEM, item_at);
        menu_goes_on();
        return;
    }
    menu_item_up_or_down(MAIN_ITEMS);
    menu_flames_move();
}

/* ---- scrolling ---- */

/* The page's figures go with the background; layers.moved_x and .moved_y (low and high) are where it was. */
void menu_objects_scroll(void)
{
    enum { FIRST = 0x10, END = 0x40 };
    int moved = (layers.moved_y[0] << 8 | layers.moved_x[0]) - (layers.x_high[0] << 8 | layers.x[0]);
    layers.moved_x[0] = moved;
    layers.moved_y[0] = moved >> 8;
    for (int x = FIRST; x < END; x++) add_x(x, moved);
}

static void remember_scroll(void)
{
    layers.moved_x[0] = layers.x[0];
    layers.moved_y[0] = layers.x_high[0];
}

/* Faster and faster. (From the middle on it should be slower again, but the pixels count up there too when the
 * 256ths have run out: 2.00, 3.C0, 3.80 ...) */
static void scroll_speed_changes(u8 pixels)
{
    enum { MIDDLE = 0x80, CHANGE = 0x40 };
    if (pixels < MIDDLE) {
        add_pair(&layers.speed_x[0], &layers.speed_x_part[0], CHANGE);
    } else {
        if (layers.speed_x_part[0] < CHANGE) layers.speed_x[0]++;
        layers.speed_x_part[0] -= CHANGE;
    }
}

static int scroll_speed(void)
{
    return layers.speed_x[0] << 8 | layers.speed_x_part[0];
}

static void scroll_stands(void)
{
    layers.speed_x_part[0] = 0;
    layers.speed_x[0] = 0;
}

/* To the page on the right. */
void pages_scroll_on(void)
{
    file_page_heroes_move();
    menu_flames_move();
    scroll_speed_changes(layers.x[0]);
    int at = (layers.x_high[0] << 16 | layers.x[0] << 8 | layers.x_part[0]) + scroll_speed();
    remember_scroll();
    layers.x_part[0] = at;
    layers.x[0] = at >> 8;
    layers.x_high[0] = at >> 16;
    bool there = layers.x_high[0] == rd(PAGE_WANTED);
    if (there) {
        layers.x[0] = 0;
        layers.x_part[0] = 0;
    }
    menu_objects_scroll();
    if (there) menu_next_substep();
}

/* And back to the left. */
void pages_scroll_back_start(void)
{
    scroll_stands();
    for (int n = 2; n >= 0; n--) wr(SCROLLED + n, 0);
    wr(PAGE_WANTED, layers.x_high[0]);
    menu_flames_go_to(HEADLINE);
    menu_flames_move();
    menu_next_substep();
}

void pages_scroll_back(void)
{
    enum { PAGE = 0x10000 };
    file_page_heroes_move();
    menu_flames_move();
    scroll_speed_changes(rd(SCROLLED + 1));
    int far = (rd(SCROLLED) << 16 | rd(SCROLLED + 1) << 8 | rd(SCROLLED + 2)) + scroll_speed();
    bool there = (u8)(far >> 16) != 0;
    if (there) far &= ~(PAGE - 1);
    wr(SCROLLED, far >> 16);
    wr(SCROLLED + 1, far >> 8);
    wr(SCROLLED + 2, far);
    remember_scroll();
    int at = (rd(PAGE_WANTED) << 16) - far;
    layers.x_part[0] = at;
    layers.x[0] = at >> 8;
    layers.x_high[0] = at >> 16;
    menu_objects_scroll();
    if (there) menu_next_substep();
}

/* ---- on to the second page: a file's own, or a list of the files ---- */

/* second_page_put, second_page_filled, pages_scroll_on, second_page_starts */
void to_second_page_works(void)
{
    screen_step(0x9935);
}

/* A new page is drawn to the right of this one, and the flames go up to its headline. */
static void next_page_put(u8 page_tiles)
{
    tiles_put_0(page_tiles);
    wr(PAGE_WANTED, layers.x_high[0] + 1);
    menu_flames_go_to(HEADLINE);
    menu_flames_move();
    menu_next_substep();
}

void second_page_put(void)
{
    enum { PAGES = 0x9964, WITHOUT_MARIA = 0x12, WITH_MARIA };
    u8 item = rd(MAIN_ITEM), page = rd(PAGES + item);
    if (page == 0) page = file_has_choice(file_start(item)) ? WITH_MARIA : WITHOUT_MARIA;
    next_page_put(page);
}

/* The heroes and maidens on a file's page: those it has. */
static void file_page_shows_people(u8 number)
{
    enum { HEROES = 0x33, HERO_NAME = 0x34, HERO_NAMES = 0x9A38 };
    static const u8 MAIDENS[] = {0x31, 0x32, 0x2F, 0x30};
    u8 player = rd(FILE_HERO - 1 + number), free = rd(FILE_MAIDENS + file_start(number));
    obj.param[HEROES] = player;
    obj.timer[HEROES] = player;
    if (file_has_choice(file_start(number))) obj.picture[HERO_NAME] = rd(HERO_NAMES + player);
    for (int n = 0; n < 4; n++) {
        if (!(free >> n & 1)) obj.picture[MAIDENS[n]] = 0;
    }
    if (third_hero_ready) file_page_third_starts();
}

void second_page_filled(void)
{
    enum { FIGURES = 0x9A30, WITH_MARIA = 3, WITHOUT_MARIA = 5, STAGE_SELECT_SIGN = 0x2B };
    enum { THIRD_STAGE = 4, IN_FILE_PAGE = 6 };              /* in FILE_REACHED; entry for file_name_put */
    u8 item = rd(MAIN_ITEM);
    wr(NO_STAGE_SELECT, false);
    if (item == COPY_FILE) {
        file_copy_shows_files(0);
    } else if (!main_item_is_file(item)) {
        tiles_put_0(item + 0x10);
        file_choice_shows();
    } else {
        if (!(rd(FILE_REACHED + rd(FILES + (u8)(item - 1))) & THIRD_STAGE)) {
            tiles_put_0(0x1C);
            wr(NO_STAGE_SELECT, true);
        }
        game.file = item - 1;
        file_page_shows_numbers();
        file_page_puts_number();
        file_name_put(IN_FILE_PAGE + game.file);
        file_percent_put(IN_FILE_PAGE + game.file);
    }
    u8 figures = rd(FIGURES + item);
    bool shows_people = figures == 0;
    if (shows_people) figures = file_has_choice(file_start(item)) ? WITH_MARIA : WITHOUT_MARIA;
    menu_puts_figures(figures);
    if (rd(NO_STAGE_SELECT)) obj.picture[STAGE_SELECT_SIGN] = 0;
    if (shows_people) file_page_shows_people(item);
    else if (third_hero_ready) file_page_third_leaves();
    scroll_stands();
    menu_flames_move();
    menu_next_substep();
}

/* The flames go to the first file that can be chosen: an empty one for a new game, else one with a game. */
void second_page_starts(void)
{
    enum { FIRST_ITEMS = 0x9AFF };
    file_page_heroes_move();
    u8 chosen = rd(MAIN_ITEM), item = rd(FIRST_ITEMS + chosen);
    if (item != START_GAME) {
        u8 file = 1;
        while (file < 3 && menu_item_is_off(file) != (chosen == NEW_GAME)) file++;
        item += file - 1;
    }
    menu_flames_go_to(item);
    second_page_goes_on();
}

void second_page_goes_on(void)
{
    menu_flames_move();
    u8 item = rd(MAIN_ITEM);
    menu_goes_to(main_item_is_file(item) ? FILE_PAGE : item - 1);
}

/* ---- back to the first page ---- */

/* back_to_main_starts, pages_scroll_back, back_to_main_ends */
void back_to_main_works(void)
{
    screen_step(0x9B3C);
}

void back_to_main_starts(void)
{
    file_page_heroes_move();
    file_list_shows();
    pages_scroll_back_start();
}

void back_to_main_ends(void)
{
    enum { CHOOSE = 2 };                                     /* main_page_choose */
    file_page_heroes_move();
    menu_flames_go_to(rd(MAIN_ITEM));
    menu_goes_to(FIRST_PAGE_WORKS);
    menu_substep_set(CHOOSE);
}

/* ---- on to the third page: the letters, or a file's tactics or sound test ---- */

/* third_page_put, third_page_filled, pages_scroll_on, third_page_starts */
void to_third_page_works(void)
{
    screen_step(0x985D);
}

void third_page_put(void)
{
    enum { LETTERS_PAGE = 0x11, SOUND_TEST_TILES = 0x1A };   /* and the tactics' after it */
    next_page_put(main_item_is_file(rd(MAIN_ITEM)) ? SOUND_TEST_TILES + rd(WANTS_TACTICS) : LETTERS_PAGE);
}

void third_page_filled(void)
{
    enum { LETTERS_FIGURES = 4, SOUND_TEST_FIGURES = 6, TACTICS_FIGURES, IN_TACTICS = 0x0C };
    u8 figures = LETTERS_FIGURES;
    if (!main_item_is_file(rd(MAIN_ITEM))) {
        name_page_puts_number();
    } else if (rd(WANTS_TACTICS)) {
        tactics_puts_number();
        file_name_put(IN_TACTICS + game.file);
        tactics_show_gold();
        obj.timer[HERO] = 0;                                 /* the list from its start on */
        obj.v4[HERO] = 0;
        tactics_list_put();
        figures = TACTICS_FIGURES;
    } else {
        sound_test_shows_tune();
        figures = SOUND_TEST_FIGURES;
    }
    menu_puts_figures(figures);
    scroll_stands();
    menu_flames_move();
    menu_next_substep();
}

void third_page_starts(void)
{
    enum { GREEN = 0x88, NONE = 0 };
    menu_flames_move();
    if (!main_item_is_file(rd(MAIN_ITEM))) {
        menu_flames_go_to(LETTERS_TITLE);
        obj.palette[RED_FLAMES] = GREEN;
        obj.palette[RED_FLAMES + 1] = GREEN;
        menu_goes_to(NAME_PAGE);
    } else if (rd(WANTS_TACTICS)) {
        menu_flames_go_to(TACTICS_ITEM);
        menu_goes_to(TACTICS_PAGE);
    } else {
        menu_flames_go_to(TUNES_ITEM);
        wr(TUNE_PLAYING, NONE);
        menu_goes_to(SOUND_TEST_PAGE);
    }
}

/* The number after PLAYER in a page's headline. */
void player_number_put(u8 number)
{
    cell_put(DIGITS + number, TEXT);
}

void name_page_puts_number(void)
{
    cells_write_from(0x00CE);
    player_number_put(rd(NAMED_FILE));
}

/* (the place's low byte is there already) */
void player_number_put_at(void)
{
    io_wr(0x0003, 1);
    vdc_select_data();
    player_number_put(rd(MAIN_ITEM));
}

void file_page_puts_number(void)
{
    vdc_select_write();
    io_wr(0x0002, 0x2B);
    player_number_put_at();
}

void tactics_puts_number(void)
{
    vdc_select_write();
    io_wr(0x0002, 0xC7);
    player_number_put_at();
}

/* ---- and back to the second ---- */

/* pages_scroll_back_start, pages_scroll_back, back_to_second_ends */
void back_to_second_works(void)
{
    screen_step(0x9B0C);
}

void back_to_second_ends(void)
{
    tiles_put_0(0x0F);
    u8 item;
    if (!main_item_is_file(rd(MAIN_ITEM))) item = CHOICE_FILE - 1 + rd(NAMED_FILE);
    else item = rd(WANTS_TACTICS) ? TACTICS : SOUND_TEST;
    menu_flames_go_to(item);
    second_page_goes_on();
}
