/* The names after the ending, as they go up over the meadow (ending.c). One object has the list: how long to wait,
 * and which text comes next. Each text is an object of its own, a line of sprites whose tiles are drawn here while it
 * is still below the picture, a letter in each frame. There are six strips of tiles in video RAM, and so six lines at
 * a time.
 *
 * A text: where its line starts, its palette, and its letters: single bytes for the ready-made ones, or those of the
 * System Card's font, which get a shadow here. */
#include "../system/system.h"

enum { STRIPS = 6, ROLL_LINE = 1 };                          /* ROLL_LINE: a line's kind */
/* the list (roll_makes_lines): the lines' slots, then a wait and a text each; a wait of 0 ends it */
enum { LIST_WAIT = STRIPS, LIST_TEXT };
#define roll_wait obj.v1
#define roll_strip obj.v2                                    /* of the last line */
#define roll_at obj.timer
/* a line */
#define line_text obj.timer
#define line_strip obj.param
#define line_letter obj.v3
#define line_wait obj.v4                                     /* frames until it shows itself */
enum { TEXTS = 0x89E2, STRIP_TILES = 0x8E72, STRIP_PICTURES = 0x8E7E, STRIP_SHEETS = 0x8E84 };
enum { TEXT_PALETTE = 1, TEXT_LETTERS = 2 };                 /* in a text */

/* A letter of the font: 16 rows of 16 dots, two bytes each */
#define left_half (&buffer[0])
#define right_half (&(&buffer[1])[0])
enum { ROWS = 16 };
#define plane tmp[8]                                         /* the bit of the color to draw into: 0, or 0x10 */
#define rows_down bios.al

/* ---- the list ---- */

void roll_makes_lines(u8 x, u16 list)
{
    if (obj.state[x] == 0) {
        roll_wait[x]++;
        obj.state[x]++;
        return;
    }
    if (--roll_wait[x] != 0) return;
    if (++roll_strip[x] == STRIPS) roll_strip[x] = 0;
    u8 line = rd(list + roll_strip[x]);
    object_clear(line);
    line_text[line] = rd(list + LIST_TEXT + (u8)(roll_at[x] << 1));
    line_strip[line] = roll_strip[x];
    obj.kind[line] = ROLL_LINE;
    set_y(line, 0x0170);
    roll_at[x]++;
    u8 wait = rd(list + LIST_WAIT + (u8)(roll_at[x] << 1));
    if (wait == 0) {
        object_clear(x);
        return;
    }
    roll_wait[x] = wait;
}

/* ---- a line ---- */

void roll_line_works(u8 x)
{
    /* 0 roll_line_starts, 1 roll_line_draws, 2 roll_line_comes, 3 object_only_rises */
    run_nth(0x87BD, obj.state[x], x);
}

void roll_line_starts(u8 x)
{
    vdc_select_write();
    chip_put(nth(STRIP_TILES, line_strip[x]));
    vdc_select_data();
    set_speed_y(x, -0x0060);
    for (int n = 0; n < 0x400; n++) chip_put(0);
    obj.palette[x] = rd(nth(TEXTS, line_text[x]) + TEXT_PALETTE);
    line_wait[x] = 0x12;
    obj.state[x]++;
}

/* The next letter. Texts with bit 7 in their palette are of ready-made ones and end with a byte of $80 or more; the
 * others have two bytes for each letter and end with 0. */
void roll_line_draws(u8 x)
{
    enum { READY_MADE = 0x80, SPACE = 0x20, LETTERS = 0xB000, OWN = 0xE0, OWN_LETTER = 0x88C6 };
    line_wait[x]--;
    SET16(arg[0], nth(TEXTS, line_text[x]));
    u16 text = PTR(arg[0]);
    if (!(obj.palette[x] & READY_MADE)) {
        u8 at = (line_letter[x] + 1) << 1;
        bios.ah = rd(text + at);
        if (bios.ah == OWN) {                                /* one that the font doesn't have */
            for (int n = 0; n < 2 * ROWS; n++) left_half[n] = rd(OWN_LETTER + n);
        } else {
            bios.al = rd(text + at + 1);
            SET16(bios.bl, 0x3B40);
            bios.dh = 0;
            card_32();
        }
        roll_kanji_drawn(x);
        return;
    }
    plane = 0;
    rows_down = 0;
    roll_letter_select(x);
    u8 letter = rd(text + (u8)(line_letter[x] + TEXT_LETTERS));
    if (letter == SPACE) {
        line_letter[x]++;
        return;
    }
    u16 picture = LETTERS | letter << 7;
    for (int n = 0; n < 0x80; n += 2) chip_put(rd16(picture + n));
    line_letter[x]++;
    if (rd(text + (u8)(line_letter[x] + TEXT_LETTERS)) & 0x80) roll_line_is_drawn(x);
}

/* takes arg[0], arg[1]: the text */
void roll_kanji_drawn(u8 x)
{
    roll_kanji_put(x);
    line_letter[x]++;
    if (rd(PTR(arg[0]) + (u8)((line_letter[x] + 1) << 1)) == 0) roll_line_is_drawn(x);
}

/* takes arg[0], arg[1]: the text */
void roll_line_is_drawn(u8 x)
{
    obj.x[x] = rd(PTR(arg[0]));
    obj.y_page[x] = 0;
    line_letter[x] = 0;
    obj.state[x]++;
}

void roll_line_comes(u8 x)
{
    if (--line_wait[x] != 0) return;
    obj.picture[x] = rd(STRIP_PICTURES + line_strip[x]);
    obj.sheet[x] = rd(STRIP_SHEETS + line_strip[x]);
    obj.state[x]++;
}

/* (one of stage 6's objects does no more than this either) */
void object_only_rises(u8 x)
{
    object_moves_y(x);
}

/* ---- the font's letters ---- */

/* Adds the letter to what is there, as many rows of it. */
static void add_rows(u8 x, int rows)
{
    roll_letter_select(x);
    for (int n = 0; n < 2 * rows; n += 2) {
        io_wr(0x0002, io_rd(0x0002) | right_half[n]);
        io_wr(0x0003, io_rd(0x0003) | left_half[n]);
    }
}

/* The letter in one bit of the color, and its shadow in the other: a row down, a dot to the right, and both. */
void roll_kanji_put(u8 x)
{
    plane = 0;
    rows_down = 0;
    add_rows(x, ROWS);
    rows_down++;
    plane = 0x10;
    add_rows(x, ROWS - 1);
    rows_down = 0;
    roll_kanji_moves_right();
    add_rows(x, ROWS);
    rows_down++;
    add_rows(x, ROWS - 1);
}

void roll_kanji_moves_right(void)
{
    for (int n = 0; n < 2 * ROWS; n += 2) {
        u16 dots = (left_half[n] << 8 | right_half[n]) >> 1;
        left_half[n] = dots >> 8;
        right_half[n] = dots;
    }
}

/* What is written and read next is the line's letter at work, in the plane and from the row on that are asked for.
 * takes tmp[8], bios.al */
void roll_letter_select(u8 x)
{
    u16 strip = nth(STRIP_TILES, line_strip[x]);
    u16 at = (strip & 0xFF00 | (u8)(strip + rows_down)) + (line_letter[x] << 6 | plane);
    vdc_select_write();
    chip_put(at);
    vdc_select_read();
    chip_put(at);
    vdc_select_data();
}
