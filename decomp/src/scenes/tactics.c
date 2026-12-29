/* The file menu's TACTICS: for gold the game shows how a boss is beaten: a recording is played in that stage, and then
 * the menu is back. There are fourteen, in two columns of seven, with END below: thirteen with Richter and one with
 * Maria. Each costs more than the one before it; once bought it is free. Where the file hasn't reached the boss there
 * are question marks for its name. The two flames fly to the list or to END, whichever the choice is in. */
#include "file_menu.h"

/* the flames are slots 0 and 1; the choice is in the first one's */
#define row obj.v4                                            /* 0 to 6; 7 is END */
#define column obj.timer
#define flying obj.v1
#define target_x obj.v2
#define target_y obj.v3

enum { BOSSES = 14, ROWS = 7, END_ROW = 7, MARIAS = 13 };     /* (MARIAS: the last one) */
enum {
    STEPS = 0xB717,
    PRICES = 0xAD01,                                          /* two bytes, decimal; the 15th, for END, is 0 */
    BOUGHT_BITS = 0xB993,
    BOSS_STAGES = 0xB881,
    REACHED_BYTES = 0xB90A, REACHED_BITS = 0xB917,            /* where the file has the stages with those bosses */
    NAME_CELLS = 0xBA2F, NAMES = 0xBA4B, QUESTION_MARKS = 0xBA67
};

void tactics_work(void)
{
    call_at(nth(STEPS, game.substep));
}

static u8 choice(u8 x)
{
    if (row[x] == END_ROW) return BOSSES;
    return column[x] != 0 ? row[x] + ROWS : row[x];
}

/* ---- gold ---- */

static u16 bought_byte(u8 n)
{
    return FILE_TACTICS + (u8)(file_starts() + (n >= 8));
}

static bool bought(u8 n)
{
    return (rd(bought_byte(n)) & rd(BOUGHT_BITS + n)) != 0;
}

/* Is there enough of it? y: where the price is among them. */
bool tactics_affordable(u8 y)
{
    u16 gold = FILE_GOLD + file_starts();
    if (rd(gold + 2) != 0) return true;
    return rd16(gold) >= rd16(PRICES + y);
}

/* The price of the one chosen, dark when it is too dear, 0 when it has been bought. */
void tactics_show_price(u8 x)
{
    cells_write_from(0x0556);
    u8 n = choice(x);
    bios.bl = n;
    bool mine = bought(n);
    u8 price = mine ? BOSSES << 1 : n << 1;
    if (mine || tactics_affordable(price)) {
        menu_puts_two_digits(0);
        menu_puts_two_digits(rd(PRICES + 1 + price));
        menu_puts_two_digits(rd(PRICES + price));
    } else {
        tactics_put_two_dark_digits(0);
        tactics_put_two_dark_digits(rd(PRICES + 1 + price));
        tactics_put_two_dark_digits(rd(PRICES + price));
    }
}

void tactics_put_two_dark_digits(u8 a)
{
    tactics_put_dark_digit(a >> 4);
    tactics_put_dark_digit(a & 0x0F);
}

void tactics_put_dark_digit(u8 a)
{
    cell_put(a | DIGITS, TEXT_TOO_DEAR);
}

static void buy(u8 n)
{
    wr(bought_byte(n), rd(bought_byte(n)) | rd(BOUGHT_BITS + n));
    u16 gold = FILE_GOLD + file_starts();
    bool enough = true;                                       /* (nothing borrowed) */
    for (int k = 0; k < 3; k++) {
        u8 had = rd(gold + k), costs = k < 2 ? rd(PRICES + (u8)(n << 1) + k) : 0;
        wr(gold + k, bcd_sub(had, costs, enough));
        enough = bcd_sub_carry(had, costs, enough);
    }
    tactics_show_gold();
}

/* ---- the list ---- */

/* Hasn't the file reached this boss? The last one shows Maria, who has to be free. */
bool tactics_boss_unknown(u8 x)
{
    if (x == MARIAS) return !file_has_maria(file_starts());
    u8 at = file_starts() + rd(REACHED_BYTES + x);
    return ((rd(FILE_REACHED + at) | rd(FILE_REACHED_MARIA + at)) & rd(REACHED_BITS + x)) == 0;
}

/* gives tmp[0], tmp[1] */
static void name_place(u8 n, u16 letters)
{
    cells_write_from(nth(NAME_CELLS, n));
    SET16(tmp[0], letters);
}

void tactics_put_question_marks(u8 a, u8 x)
{
    name_place(a, rd16(QUESTION_MARKS));
    tactics_put_letters(x);
}

void tactics_put_name(u8 a, u8 x)
{
    name_place(a, nth(NAMES, a));
    tactics_put_letters(x);
}

/* takes tmp[0], tmp[1] */
void tactics_put_letters(u8 x)
{
    for (int n = 0; n < 12; n++) cell_put(rd(PTR(tmp[0]) + n), x);
}

void tactics_name_lit(u8 x)
{
    tactics_show_price(x);
    if (row[x] == END_ROW) return;
    bios.al = choice(x);
    if (tactics_boss_unknown(bios.al)) tactics_put_question_marks(bios.al, TEXT);
    else tactics_put_name(bios.al, TEXT);
}

void tactics_name_dimmed(u8 x)
{
    if (row[x] == END_ROW) return;
    bios.al = choice(x);
    if (tactics_boss_unknown(bios.al)) tactics_put_question_marks(bios.al, TEXT_DARK);
    else tactics_put_name(bios.al, bought(bios.al) ? TEXT_BOUGHT : TEXT_DARK);
}

/* The whole list, the first one chosen. */
void tactics_list_put(void)
{
    u8 palette;
    for (bios.al = 0; bios.al != BOSSES; bios.al++) {
        u8 n = bios.al;
        if (tactics_boss_unknown(n)) {
            palette = TEXT_DARK;
            tactics_put_question_marks(n, palette);
        } else {
            palette = n == 0 ? TEXT : bought(n) ? TEXT_BOUGHT : TEXT_DARK;
            tactics_put_name(n, palette);
        }
    }
    /* A mistake: this wants the slot of the choice, not the last color. That slot is empty, so what is shown is the
     * first one's price, which is right. */
    tactics_show_price(palette);
}

/* ---- the choice ---- */

void tactics_set_up(void)
{
    for (int x = 0; x < 2; x++) {
        obj.x[x] = 0x80;
        obj.y[x] = 0x80;
    }
    column[HERO] = 0;
    row[HERO] = 0;
    tactics_flames_sent(HERO);
    tactics_name_lit(HERO);
    menu_next_substep();
}

static void goes_on(u8 x)
{
    tactics_name_dimmed(x);
    if (pads_pressed[0] & (PAD_LEFT | PAD_RIGHT) && row[x] != END_ROW) column[x] ^= 1;
    if (pads_pressed[0] & PAD_DOWN) row[x] = row[x] + 1 == END_ROW + 1 ? 0 : row[x] + 1;
    if (pads_pressed[0] & PAD_UP) row[x] = (s8)(row[x] - 1) < 0 ? END_ROW : row[x] - 1;
    tactics_flames_sent(x);
    tactics_name_lit(x);
}

/* I shows the one chosen, if it is bought or can be; II goes back, and I at END. */
void tactics_choose(void)
{
    if (pads_pressed[0] & 0xF0) goes_on(HERO);
    tactics_flames_move();
    if (pads_pressed[0] & PAD_I) {
        if (row[HERO] != END_ROW) {
            bios.al = choice(HERO) << 1;
            u8 n = bios.al >> 1;
            if (!bought(n)) {
                if (!tactics_affordable(bios.al) || tactics_boss_unknown(n)) {
                    play_sound(SOUND_REFUSED);
                    return;
                }
                buy(n);
            }
            plays_now(n == MARIAS ? PLAYS_MARIA : PLAYS_RICHTER);
            game.stage = rd(BOSS_STAGES + n);
            game.wants |= 0x10;                           /* a recording plays, and then the menu is back */
            play_sound(SOUND_CHOSEN);
            menu_goes_to(MENU_ENDS);
            return;
        }
    } else if ((pads_pressed[0] & PAD_II) == 0) {
        return;
    }
    menu_goes_to(FILE_PAGE_BACK);
}

/* ---- the flames ---- */

/* To both sides of the list or of END. */
void tactics_flames_sent(u8 x)
{
    bool end = row[x] == END_ROW;
    target_y[x] = target_y[x + 1] = end ? 0xC8 : 0x88;
    target_x[x] = end ? 0x60 : 0x08;
    target_x[x + 1] = end ? 0xA0 : 0xF8;
    flying[x] = 1;
    flying[x + 1] = 1;
}

void tactics_flames_move(void)
{
    tactics_flame_moves(0);
    tactics_flame_moves(1);
}

/* Each frame a quarter of the way that is left. */
void tactics_flame_moves(u8 x)
{
    if (flying[x] != 0) {
        set_speed_x(x, (target_x[x] - obj.x[x]) * 0x80);
        set_speed_y(x, (target_y[x] - obj.y[x]) * 0x80);
        object_half_as_fast(x);
        object_moves(x);
        if (obj.x[x] == target_x[x] && obj.y[x] == target_y[x]) flying[x] = 0;
    }
    menu_flame_flickers(x);
}
