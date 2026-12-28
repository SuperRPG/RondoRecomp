/* The status bar's panel. It shows the score; when a life is gained or lost, and in a pause, it turns over and shows
 * the gold and the lives. The digits are drawn into the panel's picture in the video RAM; those of the score roll
 * upward, like the wheels of a counter, when they change. */
#include "status_bar.h"

enum { DIGIT_LINES = 5 };
enum { THE_PLAY = 1, THE_TALLY = 6 };                        /* game.phase */

/* ---- digits ---- */

/* the font lies behind the area's pictures: these are its banks */
void bank_in_digits(void)
{
    panel_banks_kept(0) = bank_at(5);
    panel_banks_kept(1) = bank_at(6);
    bank_digits_there();
}

void bank_digits_there(void)
{
    enum { FONT_BANK = 0x10 };
    set_bank(5, game.first_bank + FONT_BANK);
    set_bank(6, game.first_bank + FONT_BANK + 1);
}

void bank_out_digits(void)
{
    set_bank(6, panel_banks_kept(1));
    set_bank(5, panel_banks_kept(0));
}

enum { DIGIT_PLACES = 0x8E96 };                              /* in video RAM: a sprite's tile holds two digits */

/* takes tmp[4]: the place, from the right */
void status_digit_place(void)
{
    u16 place = DIGIT_PLACES + (tmp[4] & ~1);
    vram_change_at(rd(place), rd(place + 1));
}

void status_digit_place_end(void)
{
    u16 place = DIGIT_PLACES + (tmp[4] & ~1);
    vram_change_at_end(rd(place), rd(place + 1));
}

/* What a line of a digit's place shows: while the digits roll, the one before goes out at the top and the new one
 * follows. */
static u8 digit_line(u8 line, u16 digit, u16 before)
{
    u8 at = line + (digits_roll ? digits_rolled : DIGIT_LINES);
    return at < DIGIT_LINES ? rd(before + at) : rd(digit + (u8)(at - DIGIT_LINES));
}

/* 5 lines for each digit. (From $40 on, which is none, a carry comes in too.) */
static u16 digit_font(u8 digit)
{
    enum { DIGITS_FONT = 0xC534 };
    int at = (u8)(digit << 2) + digit + (digit >> 6 & 1);
    return DIGITS_FONT + (u8)at + (at >> 8);
}

/* gives tmp[0] to tmp[4] */
u8 status_digit_put(u8 digit, u8 place, u8 before)
{
    u16 font = digit_font(digit), font_before = digit_font(before);
    SET16(tmp[0], font);
    tmp[4] = place;
    call_at(0x8E87);                                         /* status_digit_place */
    if (!(place & 1)) {
        for (int n = 0; n < DIGIT_LINES; n++) {
            SET16(tmp[2], digit_line(n, font, font_before) << 2);
            io_wr(0x0002, (io_rd(0x0002) & 0x0F) | tmp[2]);
            io_wr(0x0003, (io_rd(0x0003) & 0xFC) | tmp[3]);
        }
        return DIGIT_LINES;
    }
    /* one that lies across two tiles */
    for (int n = 0; n < DIGIT_LINES; n++) {
        u8 dots = digit_line(n, font, font_before);
        io_wr(0x0002, io_rd(0x0002));
        io_wr(0x0003, (io_rd(0x0003) & 0x0F) | (u8)(dots << 2));
    }
    tmp[4]++;
    call_at(0x8E87);
    for (int n = 0; n < DIGIT_LINES; n++) {
        tmp[2] = digit_line(n, font, font_before) >> 6;
        io_wr(0x0002, (io_rd(0x0002) & 0xFC) | tmp[2]);
        io_wr(0x0003, io_rd(0x0003));
    }
    return DIGIT_LINES;
}

/* Two digits of the score where they have changed; bios.al: what is there now. */
void status_digits_roll(u8 two, u8 place)
{
    bios.bl = two;
    bios.ah = bios.al & 0x0F;
    if ((two & 0x0F) != bios.ah) status_digit_put(two & 0x0F, place, bios.ah);
    bios.ah = bios.al >> 4;
    if (two >> 4 != bios.ah) status_digit_put(two >> 4, place + 1, bios.ah);
}

u8 status_puts_two_digits(u8 two, u8 place, u8 y)
{
    y = status_digit_put(two & 0x0F, place, y);
    return status_digit_put(two >> 4, place + 1, y);
}

/* ---- what is on the panel ---- */

/* The lives, where they are; if the score is, the panel turns to show that they have changed. */
void status_puts_lives(void)
{
    enum { SHOWN_FOR = 0xC0 };
    bank_in_digits();
    if (panel_shows == GOLD_AND_LIVES) {
        digits_roll = 0;
        lives_shown = game.lives;
        status_puts_two_digits(game.lives, 0, LEFTOVER(y));
    } else if (lives_shown != game.lives && game.phase == THE_PLAY) {
        game.holds |= PANEL_TURNS;
        panel_back_in = SHOWN_FOR;
    }
    bank_out_digits();
}

void status_puts_gold(void)
{
    bank_in_digits();
    if (panel_shows == GOLD_AND_LIVES) {
        digits_roll = 0;
        status_puts_two_digits(game.gold[0], 3, LEFTOVER(y));
        status_puts_two_digits(game.gold[1], 5, DIGIT_LINES);
    }
    bank_out_digits();
}

void status_score_from_zero(void)
{
    for (int n = 0; n < 3; n++) score_shown(n) = 0;
    digits_rolled = 0;
}

static bool score_is_shown(void)
{
    return score_shown(0) == game.score[0] && score_shown(1) == game.score[1] && score_shown(2) == game.score[2];
}

/* The score goes on to what it is now, in six frames; at once while the panel turns or a stage's tally is counted. */
void status_puts_score(void)
{
    enum { AT_ONCE = DIGIT_LINES };
    bank_in_digits();
    if (panel_shows != GOLD_AND_LIVES) {
        digits_roll = panel_shows;
        if (digits_rolled == 0) {
            if (game.phase == THE_TALLY || (game.holds & PANEL_TURNS)) digits_rolled = AT_ONCE;
            if (score_is_shown()) {
                bank_out_digits();
                return;
            }
            /* (Only the two highest digits have changed. After AT_ONCE that is a line too far: when a pause ends at
             * a score of whole hundred thousands, wrong digits stand there for four seconds.) */
            if (score_shown(0) == game.score[0] && score_shown(1) == game.score[1]) {
                digits_rolled++;
                for (int n = 0; n < 3; n++) score_rolled_to(n) = game.score[n];
            }
        }
        for (int n = 0; n < 3; n++) {
            bios.al = score_shown(n);
            status_digits_roll(game.score[n], 1 + 2 * n);
        }
        if (++digits_rolled == DIGIT_LINES + 1) {
            digits_rolled = 0;
            for (int n = 0; n < 3; n++) score_shown(n) = game.score[n];
        }
    }
    bank_out_digits();
}

/* ---- it turns over ---- */

/* RUN: the pause, with the other side; pressed again, back to the score, and the play goes on when it is there.
 * While the lives are shown anyway the panel stays. */
void status_pause_key(void)
{
    if (panel_side != GOLD_AND_LIVES || (game.holds & PAUSED)) {
        game.holds |= PAUSED | PANEL_TURNS;
    } else {
        panel_back_in = 0;
        game.holds = PAUSED;
    }
}

void status_turns_if_due(void)
{
    if (game.holds & PANEL_TURNS) status_turns();
}

/* gives tmp[0] to tmp[4] */
void status_turns(void)
{
    enum { TURNED = 0x1A, SEEN_FROM_THE_EDGE = 0x11 };
    enum { FACE_COLORS = 0x8F64, EDGE_COLORS = 0x8F71, TURN_PICTURES = 0x8F7E, TURN_TILES = 0x8F8B };
    enum { OTHER_SIDE = 0x80, SIDE_TILES = 0x64 };
    u8 step = panel_turn;
    tmp[0] = step;
    if (step == TURNED) {
        game.holds &= ~PANEL_TURNS;
        panel_turn = 0;
        panel_side ^= 1;
        if (panel_side == SCORE) game.holds &= ~PAUSED;
        return;
    }
    panel_turn++;
    if (step == SEEN_FROM_THE_EDGE) {
        if (panel_side == SCORE) {
            panel_shows = GOLD_AND_LIVES;
            call_at(0x9151);                                 /* status_puts_lives */
            call_at(0x9181);                                 /* status_puts_gold */
        } else {
            panel_shows = SCORE;
            status_score_from_zero();
            call_at(0x91AC);                                 /* status_puts_score */
        }
        return;
    }
    if (step & 1) return;
    step >>= 1;
    tmp[0] = step;
    colors_set_one(rd(FACE_COLORS + step), 2);
    colors_set_one(rd(EDGE_COLORS + step), 0x0B);
    obj.picture[PANEL] = rd(TURN_PICTURES + step);
    u8 tiles_wanted = rd(TURN_TILES + step);
    if (tiles_wanted != 0) tiles_put(tiles_wanted & OTHER_SIDE ? SIDE_TILES + panel_side : tiles_wanted, 2);
}

/* ---- making them ---- */

/* The n-th of a list of figures: the slots of all of them, then their pictures, sheets, and places on the screen. */
void status_object_make(u8 n, u16 list)
{
    enum { LIST_SLOTS = 0, LIST_PICTURES = 8, LIST_SHEETS = 0x10, LIST_X = 0x18, LIST_Y = 0x20 };
    u8 x = rd(list + LIST_SLOTS + n);
    object_clear(x);
    obj.picture[x] = rd(list + LIST_PICTURES + n);
    obj.sheet[x] = rd(list + LIST_SHEETS + n);
    obj.x[x] = rd(list + LIST_X + n);
    obj.y[x] = rd(list + LIST_Y + n);
}
