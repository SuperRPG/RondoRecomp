/* The letters for a file's name: four rows of eight, and END below them. Button I adds the letter in the rings, II
 * takes the last one back or, when there is none, leaves. A row of skulls stands for what is still free; the next
 * one of them crumbles.
 *
 * Saving the name is what makes a game of an empty file. One name brings more with it. */
#include "file_menu_pages.h"

/* the menu's notes for this page */
enum {
    KEPT_ROW = 0x7DE6,                                       /* where the rings were before they went to END */
    KEPT_COLUMN = 0x7DE7,
    LETTERS_DONE = 0x7DE8,
    LETTERS = 0x7DE9,                                        /* the name so far */
    REPEATS_IN = 0x7DF2,                                     /* for each of the pad's bits, in how many frames */
    PAD_REPEATED = 0x7DFA
};
enum { NAME_CELL = 0x00D0 };                                 /* where on the background */
enum { ROWS = 5, END_ROW = 4, COLUMN = 7 };
enum { FIRST_REPEAT = 0x18, NEXT_REPEAT = 0x0C };

/* ---- the pad, repeated while it is held ---- */

void name_pad_set_up(void)
{
    wr(PAD_REPEATED, 0);
    for (int n = 7; n >= 0; n--) wr(REPEATS_IN + n, FIRST_REPEAT);
}

void name_pad_repeats(void)
{
    u8 pad = 0;
    for (int n = 0; n < 8; n++) {
        u8 bit = 1 << n;
        if (pads_pressed[0] & bit) {
            wr(REPEATS_IN + n, FIRST_REPEAT);
            pad |= bit;
        } else if (pads_held[0] & bit) {
            wr(REPEATS_IN + n, rd(REPEATS_IN + n) - 1);
            if (rd(REPEATS_IN + n) != 0) continue;
            wr(REPEATS_IN + n, NEXT_REPEAT);
            pad |= bit;
        } else {
            wr(REPEATS_IN + n, 0);
        }
    }
    wr(PAD_REPEATED, pad);
}

/* ---- the name ---- */

/* The next letter's place: free, and crumbling. */
void name_mark_put(void)
{
    u8 n = rd(LETTERS_DONE);
    cells_write_from((u8)(NAME_CELL + n));
    cell_put(CRUMBLING_SKULL, DIGITS);
    wr(LETTERS + n, BLANK);
}

void name_letter_added(void)
{
    enum { LETTERS_THERE_ARE = 0x9645 };
    u8 n = rd(LETTERS_DONE), letter = rd(LETTERS_THERE_ARE + (u8)(ring_row * 8 + ring_column));
    cells_write_from((u8)(NAME_CELL + n));
    cell_put(letter, TEXT);
    wr(LETTERS + n, letter);
    wr(LETTERS_DONE, n + 1);
    if (n + 1 != NAME_LETTERS) name_mark_put();
}

void name_letter_taken_back(void)
{
    u8 n = rd(LETTERS_DONE);
    cells_write_from((u8)(NAME_CELL + n));
    cell_put(SKULL, TEXT);
    wr(LETTERS_DONE, n - 1);
    name_mark_put();
}

/* Who doesn't enter one gets one, each file its own. */
void name_by_default(void)
{
    enum { DEFAULT_NAMES = 0x980D };
    u8 name = (rd(NAMED_FILE) - 1) * NAME_LETTERS;
    for (int n = 0; n < NAME_LETTERS; n++) wr(LETTERS + n, rd(DEFAULT_NAMES + (u8)(name + n)));
}

/* ---- the page ---- */

/* name_page_set_up, name_page_choose, name_page_is_full */
void name_page_works(void)
{
    call_at(nth(0x9593, game.substep));
}

void name_page_set_up(void)
{
    object_clear(LETTER_RINGS + 1);
    object_clear(LETTER_RINGS);
    for (int x = LETTER_RINGS; x < LETTER_RINGS + 2; x++) {
        obj.sheet[x] = FLAME_SHEET;
        obj.x[x] = 0x80;
        obj.y[x] = 0x80;
    }
    letter_rings_go(LETTER_RINGS);
    name_pad_set_up();
    for (int n = NAME_LETTERS - 1; n >= 0; n--) wr(LETTERS + n, BLANK);
    wr(LETTERS_DONE, 0);
    name_mark_put();
    menu_next_substep();
}

void name_page_leaves(void)
{
    obj.palette[RED_FLAMES] = 0;                             /* red again */
    obj.palette[RED_FLAMES + 1] = 0;
    object_clear(LETTER_RINGS);
    object_clear(LETTER_RINGS + 1);
    menu_goes_to(FILE_PAGE_BACK);
}

static void rings_follow_pad(void)
{
    u8 pad = rd(PAD_REPEATED);
    if (!(pad & (PAD_LEFT | PAD_DOWN | PAD_RIGHT | PAD_UP))) return;
    if ((pad & PAD_LEFT) && ring_row != END_ROW) ring_column = (ring_column - 1) & COLUMN;
    if (pad & PAD_DOWN) ring_row = ring_row + 1 == ROWS ? 0 : ring_row + 1;
    if ((pad & PAD_RIGHT) && ring_row != END_ROW) ring_column = (ring_column + 1) & COLUMN;
    if (pad & PAD_UP) ring_row = (s8)(ring_row - 1) < 0 ? END_ROW : ring_row - 1;
    letter_rings_go(LETTER_RINGS);
}

void name_page_choose(void)
{
    enum { SOUND_LETTER = 0x3B };
    name_pad_repeats();
    rings_follow_pad();
    letter_rings_move();
    menu_flames_move();
    if (pads_pressed[0] & PAD_I) {
        if (ring_row == END_ROW) {
            name_page_saves();
            return;
        }
        name_letter_added();
        play_sound(SOUND_LETTER);
        if (rd(LETTERS_DONE) != NAME_LETTERS) return;
        wr(KEPT_COLUMN, ring_column);
        wr(KEPT_ROW, ring_row);
        ring_row = END_ROW;
        letter_rings_go(LETTER_RINGS);
        menu_next_substep();
    } else if ((pads_pressed[0] & PAD_II) && ring_row != END_ROW) {
        if (rd(LETTERS_DONE) == 0) name_page_leaves();
        else name_letter_taken_back();
    }
}

/* All eight letters: END, or back to the last one. */
void name_page_is_full(void)
{
    name_pad_repeats();
    letter_rings_move();
    menu_flames_move();
    if (pads_pressed[0] & PAD_I) {
        name_page_saves();
    } else if (pads_pressed[0] & PAD_II) {
        ring_column = rd(KEPT_COLUMN);
        ring_row = rd(KEPT_ROW);
        letter_rings_go(LETTER_RINGS);
        wr(LETTERS_DONE, rd(LETTERS_DONE) - 1);
        name_mark_put();
        game.substep--;
    }
}

/* ---- END ---- */

void name_page_saves(void)
{
    enum { SECRET_NAME = 0x97EF, FIRST_STAGE = 1 };
    if (rd(LETTERS_DONE) == 0) name_by_default();
    u8 start = file_start(rd(NAMED_FILE));
    if (rd(MAIN_ITEM) != CHANGE_NAME) wr(FILE_REACHED + start, FIRST_STAGE);
    bios.al = 0;
    for (int n = 0; n < NAME_LETTERS; n++) {
        u8 letter = rd(LETTERS + n);
        wr(FILE_NAME + (u8)(start + n), letter);
        if (letter == rd(SECRET_NAME + n)) bios.al++;
    }
    if (bios.al == NAME_LETTERS) {                           /* all stages, by all ways */
        wr(FILE_REACHED + start, 0xC5);
        wr(FILE_REACHED + 1 + start, 0xFF);
        wr(FILE_REACHED + 2 + start, 0x7F);
        wr(FILE_REACHED + 3 + start, 0x45);
        wr(FILE_REACHED + 4 + start, 0x01);
    }
    menu_item_on(rd(NAMED_FILE));
    file_choice_shows();
    name_page_leaves();
}
