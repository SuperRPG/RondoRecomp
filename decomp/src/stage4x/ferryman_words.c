/* What the ferryman says when the hero steps into his boat (stage 4'): Japanese letters that appear one after
 * another with a sound, stay for a while and go. The first time he offers to take them to a good place, then he
 * gives them something good, and something more, and at last he tells them not to come back. They are 16 letters
 * of the console's font at most, written into the pictures of one big sprite. The ferryman of stage 2' has the
 * same. */
#include "objects.h"

enum { APPEAR = 1 };                                         /* the state after the set-up */
enum { SENTENCES = 0xDA19, SPACE_HIGH = 0x81, SPACE_LOW = 0x40 };

#define which_words obj.param
#define letters_shown obj.timer
#define next_letter_low obj.v1                               /* its address (two bytes a letter, 0 at the end) */
#define next_letter_high obj.v2
#define stays_for obj.v3

void ferryman_words_appear(u8 x)
{
    if (obj.state[x] == 0) {
        obj.sheet[x] = 5;
        obj.picture[x] = 0x19;
        obj.flags[x] = 3;
        obj.class[x] = 4;
        obj.state[x]++;
        colors_animate(0x8D, 4);
        ferryman_words_empty();                                    /* no letters yet */
        obj.x[x] = 0xD0;
        obj.y[x] = 0x16;
        set_pair(&next_letter_high[x], &next_letter_low[x], nth(SENTENCES, which_words[x]));
        return;
    }
    if (obj.state[x] != APPEAR) {
        if (--stays_for[x] == 0) object_clear(x);
        return;
    }
    if ((game.frame & 7) != 0) return;
    SET16(tmp[0], next_letter_high[x] << 8 | next_letter_low[x]);
    u8 high = rd(PTR(tmp[0]));
    if (high == 0) {
        stays_for[x] = 0x40;
        obj.state[x]++;
        return;
    }
    if (high != SPACE_HIGH || rd(PTR(tmp[0]) + 1) != SPACE_LOW) play_sound(0x3B);
    ferryman_letter_appears(x, 0xDB53);                               /* draws the letter at tmp[0] */
    letters_shown[x]++;
    add_pair(&next_letter_high[x], &next_letter_low[x], 2);
}
