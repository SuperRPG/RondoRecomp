/* STAGE CLEAR: what is left of the health and the hearts is counted into the score, and who took no damage gets a
 * life.
 *
 * The signs of the text light up one by one, in random order. They are drawn into the pictures of sprites, a plane
 * at a time, so that each comes in four steps. After the last stage there is no tally, only the music. */
#include "../level/status_bar.h"
#include "../system/system.h"

#define frames_to_wait obj.v1[HERO]
#define hearts_kept obj.timer[STAGE_NUMBER]                  /* meanwhile game.hearts is counted down */

enum { LAST_STAGE = 0x10, HEALTH_FULL = 0x5C };
enum { NO_DAMAGE = 0x53 };                                   /* that line's slot; no picture if there was some */
enum { SOUND_COUNTS = 1, SOUND_LIFE = 0x52, MUSIC_CLEAR = 0x5D, MUSIC_LAST = 0x5E };

/* The signs: their numbers in the font, from 1 on, and in the two high bits the plane that comes next; 0: all there.
 * The first ten are the big ones of STAGE CLEAR, the others small, 8 in a row. */
#define signs buffer
enum { BIG_SIGNS = 10, SIGNS = 0x3E, SIGN = 0x3F, A_PLANE = 0x40, LAST_PLANE = 0xC0, DIGITS = 1 };
enum { LIFE_TENS = 0x11, LIFE_ONES, HEARTS_TENS = 0x21, HEARTS_ONES };

bool stage_clear_waits(void)
{
    if (frames_to_wait == 0) return false;
    frames_to_wait--;
    return true;
}

/* ---- the signs ---- */

u8 split_into_tens(u8 number, u8 *r_tens)
{
    u8 tens = 0;
    for (; number >= 10; number -= 10) tens++;
    if (r_tens) *r_tens = tens;
    return number;
}

void tally_digits_set(void)
{
    u8 tens, ones = split_into_tens(game.health, &tens);
    if (tens != 0) signs[LIFE_TENS] = tens + DIGITS;
    signs[LIFE_ONES] = ones + DIGITS;
    tens = game.hearts >> 4;
    if (tens != 0) signs[HEARTS_TENS] = tens + DIGITS;
    signs[HEARTS_ONES] = (game.hearts & 0x0F) + DIGITS;
}

/* where the plane of `sign` that comes next is in a tile of 16 x 16 dots */
static u8 plane_at(u8 sign)
{
    return (sign & LAST_PLANE) >> 2;
}

static void big_sign_put(u8 n, u8 sign)
{
    enum { BIG_SIGNS_AT = 0x5D80, BIG_FONT = 0xC034 };       /* in video RAM; 32 bytes each, the left half first */
    u16 at = BIG_SIGNS_AT + n * 0x40 + plane_at(sign);
    u16 dots = BIG_FONT + ((sign - 1) & SIGN) * 32;
    vram_write_at(at, at >> 8);
    for (int row = 0; row < 16; row++) {
        io_wr(0x0002, rd(dots + 16 + row));
        io_wr(0x0003, rd(dots + row));
    }
}

/* A small one: two share the lower half of a tile. Each row of 8 is in two pictures, half of it in each.
 * takes tmp[0]: the sign */
void tally_sign_put(u8 n)
{
    enum { SMALL_SIGNS_AT = 0x5008, SMALL_FONT = 0xBF54 };
    n -= BIG_SIGNS;
    u8 cell = (n & 3) | (n >> 1 & 0x1C) | (n & 4 ? 0x20 : 0);
    u16 at = SMALL_SIGNS_AT + (cell >> 1) * 0x40 + plane_at(tmp[0]);
    u16 dots = SMALL_FONT + ((tmp[0] - 1) & SIGN) * 8;
    vram_change_at_end(at, at >> 8);
    for (int row = 0; row < 8; row++) {
        u8 low = io_rd(0x0002);
        io_wr(0x0002, cell & 1 ? rd(dots + row) : low);
        u8 high = io_rd(0x0003);
        io_wr(0x0003, cell & 1 ? high : rd(dots + row));
    }
}

/* All that is left of a sign at once. */
void tally_sign_done(u8 n)
{
    tmp[0] = signs[n];
    tally_sign_put(n);
    while (signs[n] < LAST_PLANE) {
        signs[n] += A_PLANE;
        tmp[0] = signs[n];
        tally_sign_put(n);
    }
}

/* The numbers as they are now; a 0 in front goes. */
void tally_puts_life(void)
{
    bank_digits_there();
    tally_digits_set();
    tally_sign_done(LIFE_ONES);
    if (game.health >= 10) tally_sign_done(LIFE_TENS);
    else vram_clears_tiles(1, 0x40, 0x54);
}

void tally_puts_hearts(void)
{
    bank_digits_there();
    tally_digits_set();
    tally_sign_done(HEARTS_ONES);
    if (game.hearts >= 0x10) tally_sign_done(HEARTS_TENS);
    else vram_clears_tiles(1, 0x40, 0x55);
}

/* ---- step by step ---- */

void stage_clear_works(void)
{
    enum { STEPS = 0x934E };                                 /* the routines below, in this order */
    game.frame++;
    status_works_end();
    room_objects_work();
    call_at(nth(STEPS, game.substep));
}

void stage_clear_plays_music(void)
{
    if (stage_clear_waits()) return;
    sounds_stop();
    if (game.stage == LAST_STAGE) {
        play_sound(MUSIC_LAST);
        frames_to_wait--;                                    /* from 0: 255 */
    } else {
        play_sound(MUSIC_CLEAR);
    }
    next_substep();
}

void stage_clear_set_up(void)
{
    enum { TEXTS = 0x96E2, FIRST_TEXT = 5, LAST_TEXT = 7, SIGNS_OF_TEXT = 0x9613 };
    enum { NO_DAMAGE_PICTURE = 0x18, CLEAR_COLORS = 0x16 };
    if (game.stage == LAST_STAGE) {
        if (stage_clear_waits()) return;
        game.continued |= WANTS_ENDING;
        frames_to_wait--;
        screen_start_over();
        return;
    }
    colors_animate_0(CLEAR_COLORS);
    for (int n = FIRST_TEXT; n <= LAST_TEXT; n++) status_object_make(n, TEXTS);
    hearts_kept = game.hearts;
    if (game.health == HEALTH_FULL) obj.picture[NO_DAMAGE] = NO_DAMAGE_PICTURE;
    vram_clears_tiles(0x0E, 0x00, 0x50);
    vram_clears_tiles(0x0C, 0x00, 0x54);
    vram_clears_tiles(BIG_SIGNS, 0x80, 0x5D);
    for (int n = 0; n < SIGNS; n++) signs[n] = rd(SIGNS_OF_TEXT + n);
    next_substep();
    tally_digits_set();
}

static bool signs_are_there(void)
{
    for (int n = SIGNS - 1; n >= 0; n--) {
        if (signs[n] != 0) return false;
    }
    return true;
}

/* A plane of one of them each frame. */
void stage_clear_signs_appear(void)
{
    bank_digits_there();
    if (signs_are_there()) {
        frames_to_wait = 0x40;
        next_substep();
        return;
    }
    u8 n;
    do {
        random_next(NULL);
        n = game.random & 0x3F;
    } while (n >= SIGNS || signs[n] == 0);
    u8 sign = signs[n];
    signs[n] = sign < LAST_PLANE ? sign + A_PLANE : 0;
    tmp[0] = sign;
    if (n < BIG_SIGNS) big_sign_put(n, sign);
    else tally_sign_put(n);
}

void stage_clear_stands(void)
{
    if (stage_clear_waits()) return;
    frames_to_wait = 0x40;
    next_substep();
}

/* First the health, then the hearts, one a frame. */
void stage_clear_counts(void)
{
    enum { A_POINT_OF_LIFE = 1, A_HEART = 0x10 };            /* in tens */
    u8 score;
    if (game.health != 0) {
        game.health--;
        tally_puts_life();
        score = A_POINT_OF_LIFE;
    } else {
        if (stage_clear_waits()) return;
        if (game.hearts == 0) {
            if (obj.picture[NO_DAMAGE] != 0) {
                frames_to_wait = 0x40;
            } else {
                frames_to_wait = 0xC0;
                game.substep += 2;                           /* without the life */
            }
            next_substep();
            return;
        }
        game.hearts = bcd_sub(game.hearts, 1, 1);
        tally_puts_hearts();
        score = A_HEART;
    }
    if (score_add(score)) {
        one_life_more();
        lives_shown = game.lives;                            /* the panel stays with the score */
    }
    status_puts_score();
    if ((game.frame & 3) == 0) play_sound(SOUND_COUNTS);
}

/* No damage taken: the panel turns, */
void stage_clear_shows_lives(void)
{
    if (stage_clear_waits()) return;
    game.holds |= PANEL_TURNS;
    status_turns_if_due();
    if (game.holds & PANEL_TURNS) return;
    frames_to_wait = 0x20;
    next_substep();
}

/* and there is a life more. */
void stage_clear_gives_life(void)
{
    if (stage_clear_waits()) return;
    one_life_more();
    status_puts_lives();
    frames_to_wait = 0x80;
    next_substep();
}

void one_life_more(void)
{
    enum { MOST_LIVES = 0x99 };
    game.lives = bcd_add_carry(game.lives, 1, 0) ? MOST_LIVES : bcd_add(game.lives, 1, 0);
    play_sound(SOUND_LIFE);
}

void stage_clear_ends(void)
{
    if (stage_clear_waits()) return;
    game.hearts = hearts_kept;
    game.step++;
}
