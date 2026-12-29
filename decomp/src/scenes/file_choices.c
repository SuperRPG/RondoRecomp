/* The file menu's second page. Either it lists the three files, one to be chosen for a new game or another name, to
 * be deleted or to be copied; or it is a file's own page, from where its game starts. Button II leads back to the
 * first page. */
#include "file_menu_pages.h"
#include "../system/system.h"

enum { PAUSE = 0x80 };                                       /* frames until a file is deleted or copied */

void menu_goes_back(void)
{
    menu_goes_to(TO_FIRST_PAGE);
}

void menu_back_on_cancel(void)
{
    if (pads_pressed[0] & PAD_II) menu_goes_back();
}

/* ---- one of the three files is chosen ---- */

/* False when one has been: item_at says which, and *r_empty whether there is no game in it. */
bool file_choice_goes_on(bool *r_empty)
{
    bool z;
    if (r_empty) *r_empty = LEFTOVER(z);
    menu_item_up_or_down(CHOICE_ITEMS);
    menu_flames_move();
    if ((pads_pressed[0] & PAD_I) && item_at == CHOICE_END) {
        menu_goes_back();
        return true;
    }
    if ((pads_pressed[0] & PAD_I) && item_at != NO_CHOICE) {
        bool empty = menu_item_is_off(item_at - CHOICE_FILE + FIRST_FILE);
        if (r_empty) *r_empty = empty;
        return false;
    }
    menu_back_on_cancel();
    return true;
}

void name_page_is_next(void)
{
    wr(NAMED_FILE, item_at - CHOICE_FILE + FIRST_FILE);
    menu_goes_to(TO_THIRD_PAGE);
}

/* a new game: an empty one; */
void name_entry_choose_file(void)
{
    bool empty;
    if (file_choice_goes_on(&empty)) return;
    if (empty) name_page_is_next();
    else menu_back_on_cancel();
}

/* another name: one with a game */
void name_change_choose_file(void)
{
    bool empty;
    if (file_choice_goes_on(&empty)) return;
    if (empty) menu_back_on_cancel();
    else name_page_is_next();
}

/* ---- a file is deleted ---- */

/* file_delete_choose, file_delete_crumbles */
void file_delete_works(void)
{
    call_at(nth(0x9346, game.substep));
}

/* Its name turns into skulls, which crumble. */
void file_delete_choose(void)
{
    enum { NAMES_IN_LIST = 0xA89A, SOUND_CRUMBLES = 0x3C };
    bool empty;
    if (file_choice_goes_on(&empty)) return;
    if (empty) {
        menu_back_on_cancel();
        return;
    }
    cells_write_from(nth(NAMES_IN_LIST, item_at - CHOICE_FILE));
    for (int n = 0; n < NAME_LETTERS; n++) cell_put(CRUMBLING_SKULL, DIGITS);
    play_sound(SOUND_CRUMBLES);
    wr(COUNTDOWN, PAUSE);
    menu_next_substep();
}

/* Until they are gone, button II brings the file back. */
void file_delete_crumbles(void)
{
    enum { IN_LIST = 3, IN_LIST_LIT = 7 };                   /* entries for file_name_put and menu_item_lit */
    menu_flames_move();
    u8 file = item_at - CHOICE_FILE;
    if (pads_pressed[0] & PAD_II) {
        file_name_put(IN_LIST + file);
        game.substep--;
        return;
    }
    wr(COUNTDOWN, rd(COUNTDOWN) - 1);
    if (rd(COUNTDOWN) != 0) return;
    u8 number = file + 1, start = file_start(number);
    wr(FILE_STAGE - 1 + number, 0);
    wr(FILE_HERO - 1 + number, 0);
    for (int n = 0; n < FILE_SIZE; n++) wr(FILE_MAIDENS + (u8)(start + n), 0);
    menu_item_off(number);
    menu_item_lit(IN_LIST_LIT + file, false);
    file_name_skulls(IN_LIST + file);
    game.substep--;
}

/* ---- a file is copied: first from which, then to which ---- */

/* file_copy_choose_from, file_copy_shows_free, file_copy_choose_to, file_copy_happens */
void file_copy_works(void)
{
    menu_flames_move();
    call_at(nth(0x93DA, game.substep));
}

void file_copy_choose_from(void)
{
    enum { CHOSEN_TILES = 2 };                               /* the first of three */
    menu_item_up_or_down(COPY_ITEMS);
    if (!(pads_pressed[0] & PAD_I)) {
        menu_back_on_cancel();
        return;
    }
    if (item_at == COPY_LIST_END) {
        menu_goes_back();
        return;
    }
    u8 file = item_at - COPY_LIST_FILE, number = file + 1;
    wr(COPY_FROM, number);
    if (menu_item_is_off(number)) {
        menu_back_on_cancel();
        return;
    }
    tiles_copy(CHOSEN_TILES + file, 0);
    menu_next_substep();
}

void file_copy_shows_free(void)
{
    file_copy_shows_files(1);
    menu_next_substep();
}

void file_copy_choose_to(void)
{
    enum { CHOSEN_TILES = 5 };
    menu_item_up_or_down(COPY_ITEMS);
    if (pads_pressed[0] & PAD_I) {
        if (item_at == COPY_LIST_END) {
            menu_goes_back();
            return;
        }
        u8 file = item_at - COPY_LIST_FILE, number = file + 1;
        wr(COPY_TO, number);
        if (menu_item_is_off(number)) {
            tiles_copy(CHOSEN_TILES + file, 0);
            obj.timer[0x26] = PAUSE;
            menu_next_substep();
            return;
        }
    }
    if (pads_pressed[0] & PAD_II) file_copy_starts_over();
}

void file_copy_starts_over(void)
{
    file_copy_shows_files(0);
    tiles_put_0(0x17);
    menu_substep_set(0);
}

void file_copy_happens(void)
{
    if (--obj.timer[0x26] != 0) return;
    u8 from = rd(COPY_FROM), to = rd(COPY_TO);
    u8 from_start = file_start(from), to_start = file_start(to);
    for (int n = 0; n < FILE_SIZE; n++) wr(FILE_MAIDENS + (u8)(to_start + n), rd(FILE_MAIDENS + (u8)(from_start + n)));
    wr(FILE_STAGE - 1 + to, rd(FILE_STAGE - 1 + from));
    wr(FILE_HERO - 1 + to, rd(FILE_HERO - 1 + from));
    wr(FILE_TUNE - 1 + to, rd(FILE_TUNE - 1 + from));
    tiles_put(0x18, 1);
    menu_item_on(to);
    file_copy_starts_over();
}

/* ---- a file's own page ---- */

/* The stage it has come to. There is a secret way in: with LEFT, RUN, SELECT and II held on the second pad, and
 * nothing but I on the first and third, it is another list of stages. */
static u8 stage_of_file(void)
{
    enum { STAGES = 0x9574, SECRET_STAGES = 0x9581 };
    enum { SECRET = PAD_LEFT | PAD_RUN | PAD_SELECT | PAD_II };
    u8 stage = rd(FILE_STAGE + game.file);
    bool secret = ((pads_held[0] | pads_held[2]) & ~PAD_I) == 0 && pads_held[1] == SECRET;
    return rd((secret ? SECRET_STAGES : STAGES) + stage);
}

/* The prologue comes before a file's first game; Maria can't play it. */
static void file_starts_game(void)
{
    u8 player = rd(FILE_HERO + game.file);
    if (player == PLAYS_MARIA && rd(FILE_STAGE + game.file) == 0) {
        play_sound(SOUND_REFUSED);
        return;
    }
    plays_now(player);
    game.stage = stage_of_file();
    u16 started = FILE_STARTED + file_starts();
    if (rd(started) == 0) {
        wr(started, 1);
        game.wants |= WANTS_PROLOGUE;
    }
    menu_goes_to(MENU_ENDS);
}

static void other_hero(int way)
{
    enum { HEROES = 0x33, HERO_NAME = 0x34, NAME_TURNS = 2 };
    u8 before = rd(FILE_HERO + game.file), player = next_player(before, file_has_maria(file_starts()), way);
    wr(FILE_HERO + game.file, player);
    if (third_hero_ready) file_page_changes_hero(before, player);
    if (player == PLAYS_THIRD) return;
    obj.param[HEROES] = player;
    if (before != PLAYS_THIRD) obj.timer[HERO_NAME] = NAME_TURNS;
}

/* Now and then one of the maidens looks the other way. */
static void maidens_turn(void)
{
    enum { MAIDENS = 0x2F };
    if (game.ticks & 0x1F) return;
    random_next(NULL);
    if (game.random & 0x0F) return;
    random_next(NULL);
    obj.left[MAIDENS + (game.random & 3)] ^= 1;
}

void file_page_works(void)
{
    file_page_heroes_move();
    if (pads_pressed[0] & PAD_I) {
        switch (item_at) {
        case START_GAME:
            file_starts_game();
            return;
        case OTHER_HERO:
            other_hero(1);
            return;
        case STAGE_SELECT:
            menu_goes_to(STAGE_SELECT_PAGE);
            return;
        case TACTICS:
            wr(WANTS_TACTICS, true);
            menu_goes_to(TO_THIRD_PAGE);
            return;
        case SOUND_TEST:
            wr(WANTS_TACTICS, false);
            menu_goes_to(TO_THIRD_PAGE);
            return;
        }
    }
    /* With a third hero (view.h) LEFT and RIGHT go through them too, as they do at GAME OVER. */
    if (third_hero_ready && item_at == OTHER_HERO && pads_pressed[0] & (PAD_LEFT | PAD_RIGHT)) {
        other_hero(pads_pressed[0] & PAD_RIGHT ? 1 : -1);
        return;
    }
    menu_item_up_or_down(FILE_ITEMS);
    menu_flames_move();
    maidens_turn();
    menu_back_on_cancel();
}
