/* The boss's health at the right of the screen: a bar that follows it line by line, and falls apart when the boss is
 * dead: its picture loses dots at random while it drops off the screen.
 *
 * The routines with _end are the copies for the areas where a stage ends. */
#include "status_bar.h"

#define bar_breaks obj.timer[BOSS_BAR]
#define bar_frames obj.v2[BOSS_BAR]                          /* of that */

enum { BOSS = 0x10 };                                        /* the slot */
enum { TILE_WORDS = 0x40, SHOWS_BOSS_BAR = 4 };              /* game.flags */

/* ---- it follows the boss's health ---- */

/* The bar's highest line is to be changed. It lies in the right half of the picture; what is above the middle of the
 * bar is in another picture.
 * gives tmp[0], tmp[1], tmp[8], tmp[9] */
static void line_found(void (*change_at)(u8 low, u8 high))
{
    enum { PICTURE = 0x7D40, OTHER_PICTURE = 0x01C0, UPPER_HALF = 0x3F, BOTTOM = 0x5E };
    u8 lines = game.boss_health_shown;
    if (lines == 0) return;
    u8 line = BOTTOM - lines;
    u16 other = lines >= UPPER_HALF ? OTHER_PICTURE : 0;
    u16 at = PICTURE + ((line & 0xF0) << 3) + (line & 0x0F);
    SET16(tmp[8], other);
    SET16(tmp[0], at);
    at += other;
    change_at(at, at >> 8);
}

void boss_bar_finds_line(void)
{
    line_found(vram_change_at);
}

void boss_bar_finds_line_end(void)
{
    line_found(vram_change_at_end);
}

static void bar_follows(u8 health, void (*find_line)(void))
{
    if (health < game.boss_health_shown) {
        find_line();
        vram_keeps_bits(0x0F, 0xFF);
        game.boss_health_shown--;
    } else if (health > game.boss_health_shown) {
        game.boss_health_shown++;
        find_line();
        vram_adds_bits(0xF0, 0);
    }
}

/* ---- it falls apart ---- */

/* Each dot of a tile stays or goes by chance; the longer it takes, the more go. */
void boss_bar_dots_go(void)
{
    enum { DOTS_KEPT = 0x8D1D };
    for (int n = 0; n < TILE_WORDS; n++) {
        random_next(NULL);
        u8 kept = game.random | game.seed[2] | game.seed[1] | rd(DOTS_KEPT + (bar_frames & 7));
        vram_keeps_bits(kept, kept);
    }
}

void boss_bar_part_fades(u8 low, u8 high)
{
    vram_change_at(low, high);
    boss_bar_dots_go();
}

void boss_bar_part_fades_end(u8 low, u8 high)
{
    vram_change_at_end(low, high);
    boss_bar_dots_go();
}

static void bar_falls_apart(void (*part_fades)(u8 low, u8 high))
{
    enum { BAR_PARTS = 0x8D0D, PARTS = 8, GRAVITY = 0x000C };
    for (tmp[1] = game.frame & 1; tmp[1] < PARTS; tmp[1] += 2) {
        u16 part = BAR_PARTS + 2 * tmp[1];
        part_fades(rd(part), rd(part + 1));
    }
    bar_frames++;
    add_speed_y(BOSS_BAR, GRAVITY);
    object_moves(BOSS_BAR);
    if (obj.y_page[BOSS_BAR] == 0) return;
    obj.picture[BOSS_BAR] = 0;
    game.flags &= ~SHOWS_BOSS_BAR;
}

/* ---- both ---- */

static void bar_works(void (*find_line)(void), void (*part_fades)(u8 low, u8 high))
{
    if (bar_breaks) {
        bar_falls_apart(part_fades);
        return;
    }
    u8 health = obj.life[BOSS];
    if ((s8)health >= 0) {
        bar_follows(health, find_line);
        return;
    }
    bar_follows(0, find_line);
    if (game.boss_health_shown == 0) bar_breaks = health;
}

/* gives tmp[0], tmp[1], tmp[8], tmp[9] */
void boss_bar_works(void)
{
    bar_works(boss_bar_finds_line, boss_bar_part_fades);
}

void boss_bar_works_end(void)
{
    bar_works(boss_bar_finds_line_end, boss_bar_part_fades_end);
}
