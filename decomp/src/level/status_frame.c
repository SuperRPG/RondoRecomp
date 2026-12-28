/* The status bar's frame of work: the panel turns or shows its digits (status_bar.c), the subweapon has its picture
 * in a frame that flashes while there are hearts enough for the item crash, the health bar follows the hero's health
 * a line a frame, the hearts are counted, and when there is a boss, their bar slides in from the right (boss_bar.c).
 *
 * It is there twice: the stages' second areas, where the bosses are, Stage 6 and the last one have it at other
 * addresses (the routines with _end). */
#include "rooms.h"
#include "status_bar.h"

#define frame_color obj.v1[PANEL]                            /* of the subweapon's frame */
enum { HERO_BARS = 2 };                                      /* a list's first figures: the two that are always there */

/* As a part of a stage starts. `figures`: the list for status_object_make */
void status_set_up(u16 figures)
{
    enum { GOLD_SHOWN_FOR = 0xC0 };
    for (int n = 0; n < HERO_BARS; n++) status_object_make(n, figures);
    lives_shown = 0;
    panel_back_in = GOLD_SHOWN_FOR;
    game.flags &= ~BAR_IS_RIGHT;
    tiles_put(0x65, 2);
}

/* Where in video RAM the health bar's highest filled line is: 16 lines to a sprite's tile, and two of these side by
 * side.
 * gives tmp[0], tmp[1] */
static void health_bar_line_found(void (*change_at)(u8 low, u8 high))
{
    enum { BAR_PICTURE = 0x6500, BAR_BOTTOM = 0x5E };
    if (game.health_shown == 0) return;
    u8 line = BAR_BOTTOM - game.health_shown;
    tmp[0] = line & 0x0F;
    tmp[1] = line >> 5;
    u16 at = BAR_PICTURE + (line >> 4) * 0x80 + (line & 0x0F);
    change_at(at, at >> 8);
}

void health_bar_finds_line(void)
{
    health_bar_line_found(vram_change_at);
}

void health_bar_finds_line_end(void)
{
    health_bar_line_found(vram_change_at_end);
}

/* The frame flashes while the hearts are enough for the item crash. r_y gets what register Y has then; nobody needs
 * it. */
void subweapon_frame_flashes(u8 *r_y)
{
    u8 color = rd(0x8C3B + (game.frame & 7 & hero.crash_affordable));
    if (color == frame_color) return;
    frame_color = color;
    colors_set_one(color, 1);
    if (r_y) *r_y = color;
}

/* Two of Maria's helpers have pictures of their own. */
static void subweapon_shows(void)
{
    enum { ICONS = 0x8C19 };                                 /* by game.subweapon */
    u8 picture = rd(ICONS + game.subweapon);
    obj.y[SUBWEAPON_SHOWN] = 0x24;
    if (game.character != 0) {
        if (picture == 0x0D) {
            picture = 0x72;
        } else if (picture == 0x11) {
            picture = 0x71;
            obj.y[SUBWEAPON_SHOWN] = 0x28;
        }
    }
    obj.picture[SUBWEAPON_SHOWN] = picture;
}

/* A line more or less. Filling up sounds, but not the first time, when a life starts. */
static void health_bar_follows(void (*finds_line)(void))
{
    enum { SOUND_FILLS = 0x0F, SOUND_IS_FULL = 0x54 };
    if (game.health > game.health_shown) {
        if ((game.flags & BAR_IS_RIGHT) && !(game.flags & BAR_FILLS)) {
            play_sound(SOUND_FILLS);
            game.flags |= BAR_FILLS;
        }
        game.health_shown++;
        finds_line();
        vram_adds_bits(0, 0x0F);
        return;
    }
    if (game.health == game.health_shown) {
        game.flags |= BAR_IS_RIGHT;
    } else {
        finds_line();
        vram_keeps_bits(0xFF, 0xF0);
        game.health_shown--;
    }
    if (game.flags & BAR_FILLS) {
        game.flags &= ~BAR_FILLS;
        play_sound(SOUND_IS_FULL);
    }
}

static void hearts_show(void)
{
    enum { HEARTS_PLACE = 8 };                               /* of a digit, after those on the panel */
    bank_digits_there();
    digits_roll = 0;
    if (game.hearts == game.hearts_shown) return;
    game.hearts_shown = game.hearts;
    status_puts_two_digits(game.hearts, HEARTS_PLACE, LEFTOVER(y));
}

static void panel_works(void)
{
    if (!(game.holds & PANEL_TURNS)) {
        if (panel_back_in == 0 || --panel_back_in != 0) {
            status_puts_lives();
            status_puts_gold();
            status_puts_score();
            return;
        }
        game.holds |= PANEL_TURNS;
    }
    status_turns();
}

static void works(void (*finds_line)(void), u16 boss_figures, void (*boss_bar)(void))
{
    enum { BOSS_BAR_X = 0xD8 };
    if (obj.picture[PANEL] == 0) return;
    panel_works();
    subweapon_frame_flashes(NULL);
    subweapon_shows();
    health_bar_follows(finds_line);
    hearts_show();
    if (!(game.flags & BOSS_BAR_SHOWN)) return;
    if (obj.picture[BOSS_BAR] == 0) {
        status_object_make(HERO_BARS, boss_figures);
        game.boss_health_shown = 0;
    }
    if (obj.x[BOSS_BAR] != BOSS_BAR_X) obj.x[BOSS_BAR]--;
    boss_bar();
}

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9] */
void status_works(void)
{
    works(health_bar_finds_line, 0x93D0, boss_bar_works);
}

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9] */
void status_works_end(void)
{
    works(health_bar_finds_line_end, 0x96E2, boss_bar_works_end);
}
