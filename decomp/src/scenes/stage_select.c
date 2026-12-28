/* The makers' stage select, which nobody gets to see: the names of the 23 stages, one at a time, for UP and DOWN, and
 * RUN or I starts there. It is still in place between the title and the file menu, but its second step already leaves
 * it.
 *
 * What draws the names is here too, two letters at a time from the font of the System Card. No recording of the game
 * has come through any of this but the first two steps. */
#include "../system/system.h"

enum { I = 1, RUN = 8, UP = 0x10, DOWN = 0x40 };
enum { STAGES_TO_SELECT = 0x17, STAGE_NUMBERS = 0x82BE, STAGE_NAMES = 0x82D5 };
enum { VOICES = 0x8268 };                                    /* the sound that answers, by character */

void stage_select_works(void)
{
    /* 0 stage_select_clears, 1 stage_select_starts, 2 stage_select_chooses */
    call_at_y(nth(0x81FF, game.phase), LEFTOVER(y));
}

void stage_select_clears(void)
{
    screen_clear();
    obj.picture[HERO] = 0;
    obj.picture[0x22] = 0;
    obj.picture[0x23] = 0;
    obj.picture[8] = 0;
    obj.picture[9] = 0;
    tiles_put_0(1);
    colors_animate_0(3);
    game.not_read = 0;                                              /* nothing reads it */
    scene_clock[1] = 0;
    game.phase++;
}

/* The last line switches it off: the first stage, and on to the file menu. */
void stage_select_starts(void)
{
    select_line = 0;
    select_character = 0;
    play_sound(0xFD);
    game.phase++;
    game.stage = 0;
    stage_select_leaves();
}

void stage_select_leaves(void)
{
    game.step++;
}

/* There is no button for the character, but the prologue (line 0) would not have started for Maria. */
void stage_select_chooses(void)
{
    u8 pressed = pads_pressed[0];
    if (pressed & (RUN | I) && !(select_character == 1 && select_line == 0)) {
        game.stage = rd(STAGE_NUMBERS + select_line);
        game.character = select_character;
        play_sound(rd(VOICES + select_character));
        stage_select_leaves();
        return;
    }
    if (!(pressed & (UP | DOWN))) return;
    play_sound(1);
    if (pressed & DOWN) {
        if (++select_line == STAGES_TO_SELECT) select_line = 0;
    } else {
        select_line--;
        if ((s8)select_line < 0) select_line = STAGES_TO_SELECT - 1;
    }
    SET16(tmp[0], nth(STAGE_NAMES, select_line));
    text_writes_line();
}

/* ---- the names ---- */

/* Two letters of 12 by 16 dots, two bytes a row, become three cells beside each other. */
enum { LETTER_BYTES = 16 * 2, FIRST_LETTER = 0x3B40, SECOND_LETTER = FIRST_LETTER + LETTER_BYTES };
#define first_letter buffer
#define second_letter (&buffer[0x20])
#define text PTR(tmp[0])                                     /* letters' codes, high byte first, until 0 */

void text_next_byte(void)
{
    SET16(tmp[0], text + 1);
}

static void copy_own_letter(u8 *to, u16 from)
{
    for (int n = 0; n < LETTER_BYTES; n++) to[n] = rd(from + n);
}
static void get_font_letter(u16 to)
{
    enum { SIZE_12 = 1 };
    SET16(bios.bl, to);
    bios.dh = SIZE_12;
    card_32();
}

/* The next letter's code to bios.ax. */
static void read_code(void)
{
    bios.ah = rd(text);
    text_next_byte();
    bios.al = rd(text);
    text_next_byte();
}

/* Where it goes comes before the letters: in the map (tmp[8]), and its picture in video RAM (arg[0]). */
void text_writes_line(void)
{
    tmp[8] = rd(text);
    text_next_byte();
    tmp[9] = rd(text);
    text_next_byte();
    arg[0] = rd(text);
    text_next_byte();
    arg[1] = rd(text);
    text_next_byte();
    while (rd(text) != 0) {
        text_draws_two();
        text_puts_two_on_map();
    }
}

/* The font lacks some rarer characters in the names; the game has these itself. As the first of the two it can only be
 * the one at $8620.
 * arg[0]: where in video RAM, for the next two too */
void text_draws_two(void)
{
    vdc_select_write();
    u16 cells = PTR(arg[0]);
    chip_put(cells);
    SET16(arg[0], cells + 6 * 16);
    vdc_select_data();

    read_code();
    if (bios.ah == 0x9C) copy_own_letter(first_letter, 0x8620);
    else get_font_letter(FIRST_LETTER);

    if (rd(text) == 0) {
        for (int n = 0; n < LETTER_BYTES; n++) second_letter[n] = 0;
    } else {
        read_code();
        switch (bios.ah << 8 | bios.al) {
        case 0x9CC9: copy_own_letter(second_letter, 0x8600); break;
        case 0x9C72: copy_own_letter(second_letter, 0x8640); break;
        case 0xE081: copy_own_letter(second_letter, 0x85E0); break;
        default: get_font_letter(SECOND_LETTER);
        }
    }

    /* The second starts in the middle of the second cell. */
    for (int at = 0; at < LETTER_BYTES; at += 2) {
        u16 row = (second_letter[at] << 8 | second_letter[at + 1]) >> 4;
        second_letter[at] = row >> 8;
        second_letter[at + 1] = row;
        first_letter[at + 1] |= row >> 8;
    }

    enum { LEFT = 0, MIDDLE = 1, RIGHT = LETTER_BYTES + 1, LOWER = 16 };
    text_puts_cell(LEFT);
    text_puts_cell(MIDDLE);
    text_puts_cell(RIGHT);
    text_puts_cell(LEFT + LOWER);
    text_puts_cell(MIDDLE + LOWER);
    text_puts_cell(RIGHT + LOWER);
}

/* Color $F on $E. */
void text_puts_cell(u8 at)
{
    text_puts_planes(at);
    text_puts_planes(at);
}

void text_puts_planes(u8 at)
{
    for (int row = 0; row < 8; row++) {
        io_wr(0x0002, first_letter[at + row * 2]);
        io_wr(0x0003, 0xFF);
    }
}
