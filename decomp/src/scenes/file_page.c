/* The file menu's texts and figures: the names and numbers of the three files, which items can be chosen (the others
 * are dark), and Richter and Maria side by side on a file's page, the chosen one lit. */
#include "file_menu.h"

/* The menu keeps a bit for each item that can be chosen, where rooms have theirs for what is gone. */
#define items_on room_list.gone

/* the two heroes on the page */
enum { BOTH_HEROES = 0x33, PLATE = 0x34 };
/* what they do: Richter or Maria stands lit; the light goes over to Richter, to Maria */
enum { TO_THE_OTHER = 2 };
#define hero_shown obj.param
#define hero_was obj.timer
#define name_changes obj.timer                                /* the name's plate: 2 starts, 1 turns over, 0 done */

enum { HERO_ANIMATIONS = 0xBC90, NAME_ANIMATIONS = 0xBC98 };
enum { NAME_PLACES = 0xA894, ITEM_PLACES = 0xA901, STAGE_SIGNS = 0xA9BE };

/* ---- digits: two in a byte ---- */

void menu_puts_digit(u8 a)
{
    cell_put(a | DIGITS, TEXT);
}

void menu_puts_low_digit(u8 a)
{
    menu_puts_digit(a & 0x0F);
}

void menu_puts_two_digits(u8 a)
{
    menu_puts_digit(a >> 4);
    menu_puts_low_digit(a);
}

/* ---- which items there are ---- */

void menu_items_all_off(void)
{
    for (int n = 0; n < 0x20; n++) items_on[n] = 0;
}

u8 menu_item_bit(u8 a, u8 *r_y)
{
    bios.dl = 0;
    if (r_y) *r_y = a >> 3;
    return 1 << (a & 7);
}

void menu_item_off(u8 a)
{
    u8 byte, bit = menu_item_bit(a, &byte);
    items_on[byte] &= ~bit;
}

void menu_item_on(u8 a)
{
    u8 byte, bit = menu_item_bit(a, &byte);
    items_on[byte] |= bit;
}

bool menu_item_is_off(u8 a)
{
    u8 byte, bit = menu_item_bit(a, &byte);
    return (items_on[byte] & bit) == 0;
}

/* An item's letters lit or dark, whatever they are: the signs of the frame around them end it, blanks stay as they
 * are. */
void menu_item_lit(u8 a, u8 y)
{
    enum { ITEM_COLORS = 0xA91B, FRAME = 0x30 };              /* (dark, lit) */
    bios.al = rd(ITEM_COLORS + y);
    cells_change_from(nth(ITEM_PLACES, a));
    u8 palette;
    do {
        u8 sign = io_rd(0x0002);
        bios.ah = io_rd(0x0003);
        palette = bios.ah & 0xF0;
        if (palette != FRAME) cell_put(sign, palette ? bios.al : bios.ah);
    } while (palette != FRAME);
}

/* ---- what is known of a file ---- */

/* An empty file: eight skulls in place of its name. */
void file_name_skulls(u8 a)
{
    enum { SKULL = 0x3D };
    cells_change_from(nth(NAME_PLACES, a));
    for (int n = 0; n < 8; n++) {
        io_read(0x0002);
        io_wr(0x0002, SKULL);
        io_wr(0x0003, io_rd(0x0003));
    }
}

void file_gold_put(void)
{
    vdc_select_data();
    u16 gold = FILE_GOLD + file_starts();
    menu_puts_two_digits(rd(gold + 2));
    menu_puts_two_digits(rd(gold + 1));
    menu_puts_two_digits(rd(gold));
}

void tactics_show_gold(void)
{
    vdc_select_write();
    io_wr(0x0002, 0xD4);
    io_wr(0x0003, 1);
    file_gold_put();
}

void file_page_shows_numbers(void)
{
    file_page_shows_continues();
    vdc_select_write();
    io_wr(0x0002, 0x2E);
    io_wr(0x0003, 2);
    file_gold_put();
}

/* ... and the stage it starts at: a digit, and a blank or the other route's dash */
void file_page_shows_continues(void)
{
    cells_write_from(0x06AD);
    u16 continues = FILE_CONTINUES + file_starts();
    menu_puts_low_digit(rd(continues + 1));
    menu_puts_two_digits(rd(continues));
    cells_write_from(0x0229);
    u16 stage = STAGE_SIGNS + (u8)(rd(FILE_STAGE + game.file) << 1);
    cell_put(rd(stage), TEXT);
    cell_put(rd(stage + 1), TEXT);
}

/* How much of the game file y has seen, decimal, in tmp[8] and tmp[9]: 2 for each maiden set free, 4 for each stage
 * finished by either hero.
 * gives tmp[8], tmp[9] */
void file_counts_percent(u8 y)
{
    u8 start = rd(FILES + y);
    u8 maidens = count_set_bits(rd(FILE_MAIDENS + start));
    tmp[8] = bcd_add(maidens, maidens, 0);
    tmp[9] = 0;
    for (int n = 0; n < 5; n++) {
        u8 at = start + n;
        u8 stages = count_set_bits(rd(FILE_CLEARED + at) | rd(FILE_CLEARED_MARIA + at));
        for (int k = 0; k < 4; k++) {
            bool c = bcd_add_carry(stages, tmp[8], 0);
            tmp[8] = bcd_add(stages, tmp[8], 0);
            tmp[9] = bcd_add(0, tmp[9], c);
        }
    }
}

u8 count_set_bits(u8 a)
{
    u8 bits = 0;
    for (; a != 0; a >>= 1) bits += a & 1;
    return bits;
}

/* ---- Richter and Maria on the file's page ---- */

void file_page_heroes_move(void)
{
    if (obj.y[BOTH_HEROES] == 0) return;
    if (third_hero_ready) file_page_third_moves();
    if (third_hero_ready && file_page_third_is_chosen()) return;
    file_page_hero_changes(BOTH_HEROES);
    u8 x = PLATE;
    if (name_changes[x] == 0) return;
    if (name_changes[x] != 1) {
        obj.anim_wait[x] = 0;
        obj.anim_at[x] = 0;
        name_changes[x]--;
    }
    if (animation_ended(x, nth(NAME_ANIMATIONS, hero_shown[BOTH_HEROES] & 1))) name_changes[x] = 0;
}

/* The one who is chosen gets the light, and stands with it when that is done. */
void file_page_hero_changes(u8 x)
{
    enum { RICHTER_SPEAKS = 0x31, MARIA_SPEAKS = 0x37 };      /* pictures with a sound */
    u8 what = hero_shown[x], going_on;
    if (what != hero_was[x]) {
        obj.anim_wait[x] = 0;
        obj.anim_at[x] = 0;
        what += TO_THE_OTHER;
        hero_was[x] = what;
        hero_shown[x] = what;
    }
    SET16(arg[0], nth(HERO_ANIMATIONS, what));
    bool changed = animate_step(x, &going_on, NULL);
    if (going_on == 0) {
        u8 stands = hero_shown[x] - TO_THE_OTHER;
        if ((s8)stands < 0) return;
        hero_shown[x] = stands;
        hero_was[x] = stands;
    } else if (changed) {
        if (obj.picture[x] == RICHTER_SPEAKS) play_sound(0x79);
        else if (obj.picture[x] == MARIA_SPEAKS) play_sound(0x78);
    }
}
