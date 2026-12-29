/* The ferry across the river (stage 2'), and what is met on the way. The ferryman stands in his boat with a
 * lantern. When the hero steps in he says that he'll take them to a good place, the hero waits until he has, and he
 * rows off to the left, for as long as the hero is aboard. A second boat, further on, is the same with pictures of
 * its own; there he asks whether they are ready, and rows off at once. On the way mermen leap out of the water. */
#include "../hero/hero.h"
#include "../system/system.h"
#include "english.h"

enum { WORDS = 0x33, LEAPING_MERMAN = 0x46 };                /* kinds */
enum { WORDS_SLOT = 0x10 };
enum { DECK = 0x1630 };                                      /* for hero_lands_on: 0x30 to each side, 0x16 up */
enum { FLOATS_AT = 0x9C, DIPS = 0x0140 };                    /* the boat's height, and its speed as the hero lands */
enum { STAYS_ON_SCREEN = 1 };                                /* obj.flags; the boat then sees to its place by itself */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { TO_THE_RIGHT = 1 };                                   /* way_to_hero */

/* the ferry, and its words */
#define second_ferry obj.param                               /* 1 for that */
#define hero_aboard obj.timer
#define waits_for obj.v1                                     /* frames */
#define strokes obj.v2                                       /* counts them; nobody asks */
/* the words */
#define letters_shown obj.timer
#define next_letter_low obj.v1                               /* its address (two bytes a letter, 0 at the end) */
#define next_letter_high obj.v2
#define words_stay_for obj.v3
/* who sends the mermen */
#define sends_every obj.param                                /* so many frames */
#define next_merman_in obj.timer
/* a merman */
#define dark_for obj.v4

/* ---- the boat ---- */

static bool hero_stands_in(u8 x)
{
    SET16(tmp[8], DECK);
    return hero_lands_on(x);
}

void ferry_works(u8 x)
{
    /* 0 object_set_up, 1 ferry_waits, 2 ferryman_speaks, 3 ferry_sails */
    run_nth(0xD9BE, obj.state[x], x);
}

void ferry_waits(u8 x)
{
    if (second_ferry[x] & 1) obj.picture[x] = 7;
    if (!hero_stands_in(x)) return;
    object_clear(WORDS_SLOT);
    object_make(WORDS, x, WORDS_SLOT);
    if (second_ferry[x] & 1) {
        ferry_holds_hero(0x40, x);
        second_ferry[WORDS_SLOT] = 1;
        object_state_ends(x);                                /* it doesn't wait for the words */
        return;
    }
    set_speed_y(x, DIPS);
    hero_aboard[x] = 1;
    waits_for[x] = 0x80;
    ferry_holds_hero(0x80, x);
}

/* The hero stands still for so many frames, and looks. */
void ferry_holds_hero(u8 frames, u8 x)
{
    obj.v1[HERO] = frames;
    hero.in_scene = 2;
    obj.v2[HERO] = 0;                                        /* nothing pressed */
    obj.flags[x] |= STAYS_ON_SCREEN;
    object_state_ends(x);
}

void ferryman_speaks(u8 x)
{
    hero_stands_in(x);
    floats_up_to(FLOATS_AT, x);
    if (--waits_for[x] == 0) obj.state[x]++;
}

/* When the hero leaves the boat it doesn't notice them for eight frames. */
void ferry_sails(u8 x)
{
    moves_with_layer_exactly(x);
    floats_up_to(FLOATS_AT, x);
    ferryman_rows(x);
    if (waits_for[x] != 0) {
        waits_for[x]--;
        return;
    }
    if (!hero_stands_in(x)) {
        if (hero_aboard[x]) waits_for[x] = 8;
        hero_aboard[x] = 0;
        return;
    }
    game.hero_flags = (game.hero_flags | CARRIED_ACROSS) & ~(OBJECT_RIGHT | OBJECT_LEFT);
    game.carried_x_part = obj.speed_x_part[x];
    game.carried_x = obj.speed_x[x];
    if (!hero_aboard[x] && obj.y[x] == FLOATS_AT) set_speed_y(x, DIPS);
    hero_aboard[x] = 1;
}

/* Each stroke drives the boat on to the left, and it slows down until the next. */
void ferryman_rows(u8 x)
{
    enum { PICTURES = 6 };                                   /* of a ferry: the second one's come after them */

    if (animate(x, 0xDB15)) {
        u8 second = second_ferry[x];
        if (second) obj.picture[x] += PICTURES;
        if (obj.picture[x] == rd(0xDB1E + second)) {
            strokes[x]++;
            set_speed_x(x, -0x0190);
            object_moves_x(x);
            return;
        }
    }
    add_speed_x(x, 4);
    if ((s8)obj.speed_x[x] >= 0) set_speed_x(x, 0);
    object_moves_x(x);
}

/* ---- the ferryman's words: Japanese, one letter after another, each with a sound ---- */

enum { LETTERS = 0x0C00, LETTER_WORDS = 64 };                /* in video RAM; the picture has 16, of 16 by 16 dots */
enum { SPACE_HIGH = 0x81, SPACE_LOW = 0x40 };

void ferryman_s2x_words_appear(u8 x)
{
    enum { APPEAR = 1, STAY };                               /* states */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        colors_animate(0x86, 5);
        ferryman_words_empty();
        obj.x[x] = 0xD0;
        obj.y[x] = 0x16;
        set_pair(&next_letter_high[x], &next_letter_low[x], nth(0xAFC3, second_ferry[x]));
        return;
    }
    if (obj.state[x] != APPEAR) {
        if (--words_stay_for[x] == 0) object_clear(x);
        return;
    }
    if ((game.frame & 7) != 0) return;
    SET16(tmp[0], next_letter_high[x] << 8 | next_letter_low[x]);
    u8 high = rd(PTR(tmp[0]));
    if (high == 0) {
        words_stay_for[x] = 0x40;
        obj.state[x] = STAY;
        return;
    }
    if (high != SPACE_HIGH || rd(PTR(tmp[0]) + 1) != SPACE_LOW) play_sound(0x3B);
    ferryman_letter_appears(x, 0xB0AF);
    letters_shown[x]++;
    add_pair(&next_letter_high[x], &next_letter_low[x], 2);
}

/* No letters in the picture yet. (The ferryman of stage 4' uses this too, and the next one.) */
void ferryman_words_empty(void)
{
    vdc_select_write();
    chip_put(LETTERS);
    vdc_select_data();
    for (int n = 0; n < 16 * LETTER_WORDS; n++) chip_put(0);
}

/* Draws the letter at tmp[0] (its number in the console's font, high byte first) where its turn is in the picture:
 * `places` lists those in video RAM. It has a shadow, a dot further right and down. */
void ferryman_letter_appears(u8 x, u16 places)
{
    enum { ROWS = 16, FONT_12_BY_12 = 1, PLACES_4X = 0xDB53 };
#define left_half (&buffer[0])                               /* of each row of the letter, two bytes */
#define right_half (&(&buffer[1])[0])

    bios.ah = rd(PTR(tmp[0]));
    bios.al = rd(PTR(tmp[0]) + 1);
    if (!english_letters(places == PLACES_4X ? ENGLISH_FERRY_4X : ENGLISH_FERRY_2X)) {
        SET16(bios.bl, 0x3B42);                              /* to the second row on */
        bios.dh = FONT_12_BY_12;
        card_32();
    }
    vdc_select_write();
    chip_put(nth(places, letters_shown[x]));
    vdc_select_data();
    left_half[0] = 0;
    right_half[0] = 0;
    for (u8 row = 0; row < ROWS * 2; row += 2) {             /* into the middle */
        right_half[row] = right_half[row] >> 3 | left_half[row] << 5;
        left_half[row] >>= 3;
    }
    /* the four bits of the color, one after another: the letter, its shadow, and two without anything */
    for (u8 row = 0; row < ROWS * 2; row += 2) chip_put(left_half[row] << 8 | right_half[row]);
    chip_put(0);
    for (u8 row = 0; row < (ROWS - 1) * 2; row += 2) chip_put((left_half[row] << 8 | right_half[row]) >> 1);
    for (int n = 0; n < 2 * ROWS; n++) chip_put(0);
#undef left_half
#undef right_half
}

/* ---- the mermen on the way ---- */

/* Nothing to be seen. None come on the first screen of the way and on the fourth; between those they come fastest. */
void river_sends_mermen(u8 x)
{
    u8 merman;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    u8 screen = layers.x_page[0];
    if (screen == 0 || screen == 3) return;
    if (next_merman_in[x] != 0) {
        next_merman_in[x]--;
        return;
    }
    if (!free_slot_from_20(&merman)) return;
    obj.kind[merman] = LEAPING_MERMAN;
    next_merman_in[x] = screen < 3 ? 0x20 : sends_every[x];
}

/* It shoots up out of the water, dark at first, and falls back; it does nothing else (enemies/merman.c has the one that
 * comes ashore). */
void river_merman_works(u8 x)
{
    enum { DARKEST = 0x8F, DARK = 0x8C, BURNING = 0x8B };    /* obj.palette */
    enum { LEAPS = 1 };                                      /* a state */
    enum { WATER = 0xA0 };                                   /* its height on the screen, to 16 pixels */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.palette[x] = DARKEST;
        random_next(NULL);
        obj.y[x] = rd(0xDD3E + (game.random & 3));
        random_next(NULL);
        obj.x[x] = rd(0xDD42 + (game.random & 7));
        obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
        set_speed_y(x, -0x0980);
        dark_for[x] = 0x40;
        play_sound(0x98);
        return;
    }
    if (obj.state[x] != LEAPS) {
        obj.palette[x] = BURNING;
        object_moves_y(x);
        if (animation_ended(x, 0xDDD9)) object_clear(x);
        return;
    }
    if (obj.traits[x] & DEAD) {
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.side[x] = 0;
        obj.sheet[x] = 3;
        obj.picture[x] = 0;
        set_speed_y(x, -0x0180);
        obj.state[x]++;
        return;
    }
    if (dark_for[x] != 0) {
        obj.palette[x] = DARK + (dark_for[x] >> 4);
        dark_for[x]--;
    }
    if ((obj.y[x] & 0xF0) == WATER) {
        play_sound(0x23);
        hero_splash_drops(0, x);
        obj.palette[x] = DARKEST;
    }
    object_moves(x);
    gravity_to_limit(x);
    animate(x, 0xDDAD);
}
