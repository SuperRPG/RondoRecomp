/* The Japanese subtitles of the opening (opening.c says when each comes): one or two lines at the bottom of the
 * picture, with a shadow. A line is an object, and its text is drawn into the object's tiles while it can't be seen
 * yet, a letter a frame, from the font of the System Card. Then it rises a little as it gets brighter, stays, and sinks
 * as it goes. */
#include "english.h"
#include "objects.h"

/* the slot of the line that has the colors; the other's is the next */
enum { SUBTITLE = 0x2E };
enum { TEXT_COLORS = 7 };
#define strip obj.param                                      /* which part of the video RAM is the line's */
#define text obj.timer
#define stays obj.v1
#define stays_pages obj.v2                                   /* stays's times 256 */
#define letters obj.v3                                       /* drawn so far */
#define frames_left obj.v3                                   /* ... and then, while it rises and sinks */

/* by strip: where the tiles are, the picture made of them, its colors */
enum { STRIPS = 0xA500, PICTURES = 0xA226, SHEETS = 0xA22B };
/* a text: the object's X, then the letters' codes, high byte first, until 0 */
enum { TEXTS = 0xA230 };

/* The letter being drawn: 16 rows of 16 dots, two bytes each. The font's are 12 by 12, from the third row on. */
enum { ROWS = 16, LETTER = 0x3B40, FONT_ROW = 2, FONT_ROWS = 12 };
#define left_half (&buffer[0])
#define right_half (&(&buffer[1])[0])
/* tmp[8]: the bit of the color it is drawn into: the letter's, the shadow's */
enum { LETTER_PLANE = 0, SHADOW_PLANE = ROWS };
/* bios.al: rows down, 1 for the shadow */

void subtitle_works(u8 x)
{
    /* 0 subtitle_starts, 1 subtitle_gets_letter, 2 subtitle_rises, 3 subtitle_stays_on, 4 subtitle_sinks */
    run_nth(0xA012, obj.state[x], x);
}

/* ---- the tiles ---- */

void subtitle_starts(u8 x)
{
    subtitle_strip_clears(x, strip[x] << 1);
}

/* y: twice the strip.
 * gives tmp[0] */
bool subtitle_strip_clears(u8 x, u8 y)
{
    vdc_select_write();
    subtitle_strip_filled(x, y);
    return LEFTOVER(z);
}

/* gives tmp[0] */
void subtitle_strip_filled(u8 x, u8 y)
{
    io_wr(0x0002, rd(STRIPS + y));
    io_wr(0x0003, rd(STRIPS + 1 + y));
    vdc_select_data();
    for (int n = 0; n < 4 * 256; n++) {
        io_wr(0x0002, 0);
        io_wr(0x0003, 0);
    }
    tmp[0] = 0;
    obj.state[x]++;
}

/* Letters are 12 dots apart: every other one starts 4 dots further right. */
void subtitle_gets_letter(u8 x)
{
    enum { SIZE_12 = 1 };
    u16 letter = nth(TEXTS, text[x]);
    u8 at = (letters[x] << 1) + 1;
    bios.ah = rd(letter + at);
    bios.al = rd(letter + (u8)(at + 1));
    SET16(bios.bl, LETTER + FONT_ROW * 2);
    bios.dh = SIZE_12;
    if (!english_letters(ENGLISH_OPENING)) card_32();
    for (int row = 0; row < ROWS; row++) {
        if (row >= FONT_ROW && row < FONT_ROW + FONT_ROWS) continue;
        left_half[row * 2] = 0;
        right_half[row * 2] = 0;
    }
    if (letters[x] & 1)
        for (int n = 0; n < 4; n++) letter_moves_right();
    subtitle_letter_drawn(x);
    letters[x]++;
    if (rd(letter + (u8)((letters[x] << 1) + 1)) != 0) return;

    obj.x[x] = rd(letter);
    obj.picture[x] = rd(PICTURES + strip[x]);
    obj.sheet[x] = rd(SHEETS + strip[x]);
    frames_left[x] = 16;
    if (x == SUBTITLE) colors_fade_in(1, TEXT_COLORS);
    obj.state[x]++;
}

/* ---- a letter ---- */

/* The line starts in the middle of a cell of 16 by 16 dots; so of four letters, the first and the last lie across two.
 * gives tmp[8] */
void subtitle_letter_drawn(u8 x)
{
    /* 0 letter_across_two_cells, 1 letter_inside_a_cell, 2 letter_inside_a_cell, 3 letter_across_two_cells */
    u16 routine = nth(0xA0F2, letters[x] & 3);
    tmp[8] = LETTER_PLANE;
    call_at_x(routine, x);
}

/* The letter, and as its shadow the same again a dot further down and right.
 * takes tmp[8]; gives tmp[8] */
void letter_across_two_cells(u8 x)
{
    bios.al = 0;
    letter_or_shadow_across(x);
    bios.al++;
    letter_moves_right();
    letter_or_shadow_across(x);
}

/* takes tmp[8]; gives tmp[8] */
void letter_inside_a_cell(u8 x)
{
    bios.al = 0;
    letter_or_shadow_inside(x);
    bios.al++;
    letter_moves_right();
    letter_or_shadow_inside(x);
}

/* gives tmp[8] */
void letter_moves_right(void)
{
    for (int row = FONT_ROW * 2; row < (FONT_ROW + FONT_ROWS) * 2; row += 2) {
        right_half[row] = right_half[row] >> 1 | left_half[row] << 7;
        left_half[row] >>= 1;
    }
    tmp[8] = SHADOW_PLANE;
}

/* Adds dots to a cell's right half (the low bytes) and to its left one; NULL: none. */
static void add_to_cell(const u8 *right, const u8 *left)
{
    for (int row = 0; row < ROWS * 2; row += 2) {
        io_wr(0x0002, io_rd(0x0002) | (right ? right[row] : 0));
        io_wr(0x0003, io_rd(0x0003) | (left ? left[row] : 0));
    }
}

/* which cell each letter starts in */
#define cell_of_letter(n) rd(0xA18F + (n))

/* takes tmp[8] */
void letter_or_shadow_across(u8 x)
{
    subtitle_cell_selected(cell_of_letter(letters[x]), x);
    letter_left_part_added();
    subtitle_cell_selected(cell_of_letter(letters[x]) + 1, x);
    add_to_cell(NULL, right_half);
}

void letter_left_part_added(void)
{
    add_to_cell(left_half, NULL);
}

/* takes tmp[8] */
void letter_or_shadow_inside(u8 x)
{
    subtitle_cell_selected(cell_of_letter(letters[x]), x);
    add_to_cell(right_half, left_half);
}

/* What follows changes this cell of the line's tiles: 64 words each, 16 for a bit of the color.
 * takes tmp[8] */
void subtitle_cell_selected(u8 cell, u8 x)
{
    u16 start = nth(STRIPS, strip[x]);
    u16 at = (start & 0xFF00 | (u8)(start + bios.al)) + (cell * 64 | tmp[8]);
    vdc_select_write();
    io_wr(0x0002, at);
    io_wr(0x0003, at >> 8);
    vdc_select_read();
    io_wr(0x0002, at);
    io_wr(0x0003, at >> 8);
    vdc_select_data();
}

/* ---- the line on the screen ---- */

/* 8 pixels in 16 frames. */
void subtitle_rises(u8 x)
{
    if ((frames_left[x] & 1) == 0) obj.y[x]--;
    if (--frames_left[x] == 0) obj.state[x]++;
}

void subtitle_stays_on(u8 x)
{
    if (--stays[x] != 0) return;
    stays_pages[x]--;
    if ((s8)stays_pages[x] >= 0) return;
    if (x == SUBTITLE) colors_fade_out(6, TEXT_COLORS);
    frames_left[x] = 16;
    obj.state[x]++;
}

void subtitle_sinks(u8 x)
{
    if ((frames_left[x] & 1) == 0) obj.y[x]++;
    if (--frames_left[x] == 0) object_clear(x);
}
