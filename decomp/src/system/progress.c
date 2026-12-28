/* What the player has achieved: the score, and the save file in the backup RAM: stages reached and cleared, gold, how
 * often it went on after GAME OVER.
 *
 * `progress` is what is known of the file at play. 0: the maidens freed. 1 and 2: how often it went on, decimal. From 3
 * on the stages: five bytes of those Richter has reached, five for Maria, and as many for those cleared. */
#include "../scenes/file_menu.h"

enum { MAIDENS = 0, CONTINUES = 1, REACHED = 3, CLEARED = 0x0D, STAGE_BYTES = 20, MARIAS = 5 };
enum { SAVE_FILES = 0x53D4 };                                /* where each of the three starts, like the menu's FILES */
enum { SECOND_AREA = 0x80 };                                 /* game.stage: where the boss is */

/* Decimal, two digits a byte. Gives back whether something is left over. */
static bool add_decimal(u8 *sum, u8 more, bool carry)
{
    u8 had = *sum;
    *sum = bcd_add(more, had, carry);
    return bcd_add_carry(more, had, carry);
}

/* ---- the score: game.score, the lowest digits first. True: it is worth an extra life ---- */

bool score_add(u8 points)
{
    return score_add_carry(add_decimal(&game.score[0], points, 0));
}

/* four digits: tmp[0] and tmp[1] */
bool score_add_two_bytes(void)
{
    bool carry = add_decimal(&game.score[0], tmp[0], 0);
    tmp[0] = game.score[1];
    return score_add_high(tmp[1], carry);
}

bool score_add_carry(bool carry)
{
    tmp[0] = game.score[1];
    return score_add_high(0, carry);
}

/* The middle digits, which were as in tmp[0], and the highest ones. A life for every 20,000 points as the panel shows
 * them: their digit gets to another even one, and that turns its bit 1 or its bit 3 (here bits 5 and 7) round. */
bool score_add_high(u8 points, bool carry)
{
    carry = add_decimal(&game.score[1], points, carry);
    if (add_decimal(&game.score[2], 0, carry)) game.score[0] = game.score[1] = game.score[2] = 0x99;
    return (tmp[0] ^ game.score[1]) & 0xA0;
}

/* ---- stages ---- */

/* The stage's bit, and in which of the hero's five bytes it is: four stages a byte, their second areas above them. */
u8 progress_bit(u8 *r_byte)
{
    if (r_byte) *r_byte = (game.stage >> 2 & 7) + (game.character != 0 ? MARIAS : 0);
    u8 bit = 1 << (game.stage & 3);
    return game.stage & SECOND_AREA ? bit << 4 : bit;
}

/* ---- the save file ---- */

void save_progress(void)
{
    backup_read();
    save_progress_at(rd(SAVE_FILES + game.file));
}

void save_progress_and_gold(void)
{
    backup_read();
    u8 file = rd(SAVE_FILES + game.file);
    u8 found[3] = { game.gold[0], game.gold[1], 0 };
    bool carry = false;
    for (int n = 0; n < 3; n++) {
        u8 gold = rd(FILE_GOLD + n + file);
        carry = add_decimal(&gold, found[n], carry);
        wr(FILE_GOLD + n + file, gold);
    }
    if (carry) {
        for (int n = 0; n < 3; n++) wr(FILE_GOLD + n + file, 0x99);
    }
    save_progress_at(file);
}

void save_progress_at(u8 file)
{
    wr(FILE_MAIDENS + file, progress[MAIDENS]);
    wr(FILE_CONTINUES + file, progress[CONTINUES]);
    wr(FILE_CONTINUES + 1 + file, progress[CONTINUES + 1]);
    for (int n = 0; n < STAGE_BYTES; n++) wr(FILE_REACHED + (u8)(file + n), progress[REACHED + n]);
    backup_write();
}

/* ---- a play from its start ---- */

void play_begins_anew(void)
{
    game.gold[0] = 0;
    game.gold[1] = 0;
    game.score[0] = 0;
    game.score[1] = 0;
    game.score[2] = 0;
    game.lives = 3;
    game.subweapon = 0;
}
