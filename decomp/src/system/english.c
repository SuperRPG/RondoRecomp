/* What the English patch changed in the game's code. Its letters are half as wide as the Japanese ones, two in the place
 * of one, from a font of its own; and among the pieces of three tile lists are pictures that lie elsewhere. All else in
 * the patch is data, which the game reads as it does the original's. */
#include "english.h"
#include "objects.h"

enum { JSR = 0x20, CARD_GIVES_LETTER = 0xE060 };

/* Two letters, bios.ah and bios.al, as the System Card's font gives a Japanese one: 16 rows of two bytes, 12 by 12 dots
 * of them used. false: the disc isn't that patch's, or the letter is a Japanese one after all; the System Card has it. */
bool english_letters(EnglishFont which)
{
    enum { LAST = 0x7A, ROWS = 12, WIDTH = 6 };
    static const struct {
        u16 call;                                  /* where the game asked the System Card */
        u8 window, bank;
        u16 glyphs;                                /* a byte a row */
        u8 first;                                  /* the letter the font starts with */
        u16 to;
        bool capitals;                             /* what comes before them is the System Card's */
    } fonts[] = {
        [ENGLISH_OPENING] = {0xA074, 6, 0x72, 0xDBB0, ' ', 0x3B44},
        [ENGLISH_FERRY_2X] = {0xB039, 6, 0x72, 0xCD30, '@', 0x3B42, true},
        [ENGLISH_FERRY_4X] = {0xDADD, 5, 0x79, 0xBBB0, ' ', 0x3B42},
    };
    const typeof(fonts[0]) *f = &fonts[which];

    if (rd(f->call) == JSR && rd16(f->call + 1) == CARD_GIVES_LETTER) return false;
    u8 one = bios.ah, two = bios.al;
    if (one > LAST || (f->capitals && one < f->first)) return false;
    if (one < ' ') one = ' ';
    if (two > LAST) two = ' ';
    else if (two < ' ') two = f->first;

    u8 was = bank_at(f->window);
    set_bank(f->window, f->bank);
    for (int row = 0; row < 16; row++) {
        u8 left = 0, right = 0;
        if (row < ROWS) {
            left = rd(f->glyphs + (u8)(one - f->first) * ROWS + row);
            right = rd(f->glyphs + (u8)(two - f->first) * ROWS + row);
        }
        wr(f->to + row * 2, left | right >> WIDTH);
        wr(f->to + row * 2 + 1, right << (8 - WIDTH));
    }
    set_bank(f->window, was);
    return true;
}

/* In a list for tiles_put_packed: what would go on at a place the video RAM hasn't got is a picture to be copied from
 * another bank, to where it is at. Gives how long that piece of the list is; 0: it is none. */
u8 english_picture(u16 piece)
{
    enum { GOES_ON = 0x8267, JMP = 0x4C, OPENING = 0x9B00, WINDOW = 6 };
    if (rd(GOES_ON) != JMP || !(rd(piece + 2) & 0x80)) return 0;

    u8 bank, size;
    u16 from;
    int bytes;
    if (rd16(GOES_ON + 1) == OPENING) {
        if (rd(piece + 2) != 0xFF) return 0;
        bank = rd(piece + 3);
        from = rd(piece + 4) << 8 | rd(piece + 5);
        bytes = (rd(piece + 6) << 8 | (rd(piece + 7) & 0x1F)) + 1;
        size = 8;
    } else {
        bytes = rd(piece + 3);
        size = 1 + rd(piece + 4);
        from = rd(piece + 5) << 8 | rd(piece + 6);
        bank = rd(piece + 7);
        if (bytes == 0) bytes = 256;
    }
    u8 was = bank_at(WINDOW);
    set_bank(WINDOW, bank);
    for (int n = 0; n < bytes; n++) io_wr(0x0002 + (n & 1), rd(from + n));
    set_bank(WINDOW, was);
    return size;
}
