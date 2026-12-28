/* The file menu's small screens: the sound test, the words about trouble with the backup RAM, and how the picture goes
 * dark when a game starts. */
#include "file_menu.h"

/* ---- SOUND TEST: thirteen tunes of the disc by name. Left and right choose one, MUSIC START plays it once ---- */

enum { TUNES = 13, TUNE_TRACKS = 0xB705, TUNE_NAMES = 0xAA7B, MENU_TUNE = 0x0E };

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void sound_test_shows_tune(void)
{
    cells_write_from(0x02C4);
    u8 number = rd(FILE_TUNE + game.file) + 1;
    menu_puts_two_digits(number >= 10 ? number + 6 : number);
    text_put(nth(TUNE_NAMES, rd(FILE_TUNE + game.file)));
}

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
static void other_tune(int by)
{
    u8 tune = rd(FILE_TUNE + game.file) + by;
    if (by < 0 && (s8)tune < 0) tune = TUNES - 1;
    if (by > 0 && tune == TUNES) tune = 0;
    wr(FILE_TUNE + game.file, tune);
    sound_test_shows_tune();
}

/* END and II lead back to the file's page, where the menu's own tune plays again if another was started here.
 * gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void sound_test_works(void)
{
    enum { MUSIC_START = 0x1C, MUSIC_STOP, END };             /* items: where the flames are */
    enum { NONE = 0, STOPPED = 0xFF };
    u8 pressed = pads_pressed[0], item = obj.timer[HERO];
    if (pressed & PAD_I && item != END) {
        if (item == MUSIC_STOP) {
            wr(TUNE_PLAYING, STOPPED);
            card_8();
        } else if (item == MUSIC_START) {
            card_8();                                         /* (stops the disc) */
            u8 tune = rd(FILE_TUNE + game.file);
            wr(TUNE_PLAYING, tune);                           /* (NONE for the first one, which is the menu's own) */
            music_play_once(rd(TUNE_TRACKS + tune));
        }
    } else if (pressed & (PAD_I | PAD_II)) {
        if (rd(TUNE_PLAYING) != NONE) music_play(MENU_TUNE);
        menu_goes_to(FILE_PAGE_BACK);
    } else if (pressed & PAD_LEFT) {
        other_tune(-1);
    } else if (pressed & PAD_RIGHT) {
        other_tune(1);
    } else {
        menu_item_up_or_down(5);
        menu_flames_move();
    }
}

/* ---- the backup RAM can't be used: what is wrong, and that the game can be played without it, from the first stage
 * and without being saved. Button I does that ---- */

enum { TROUBLE_STEPS = 0xBD19 };
enum { TROUBLE_TEXTS = 0xBD6D };                              /* two for what is wrong (game.choice), two for always */

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void save_trouble_works(void)
{
    call_at(nth(TROUBLE_STEPS, game.substep));
}

void save_trouble_set_up(void)
{
    screen_start_over();
    tiles_put_0(0x19);
    colors_animate_0(0x0E);
    menu_flames_set_up();
    menu_candlesticks_set_up();
    menu_next_substep();
}

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void save_trouble_appears(void)
{
    colors_animate_0(0x0F);
    save_trouble_tells(0);
    menu_next_substep();
}

/* game.file has bit 7 then: nothing is written */
void save_trouble_waits(void)
{
    menu_flames_flicker();
    if ((pads_pressed[0] & PAD_I) == 0) return;
    game.continued |= 8;
    game.file = 0xFF;
    game.step++;
}

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void save_trouble_tells(u8 x)
{
    save_trouble_puts_line(x, game.choice << 1, false, NULL);
    save_trouble_puts_line(x, 2 << 1, false, NULL);
    save_trouble_puts_line(x, 3 << 1, false, NULL);
}

/* y: twice the line's number.
 * gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
bool save_trouble_puts_line(u8 x, u8 y, bool c, u8 *r_x)
{
    SET16(tmp[0], rd16(TROUBLE_TEXTS + y));
    call_at_axyc(0x84AC, tmp[1], x, y, c);
    if (r_x) *r_x = LEFTOVER(x);
    return LEFTOVER(c);
}

/* ---- a game starts: music and picture fade ---- */

/* the fade's own, in a slot that nothing on the screen uses */
#define steps_left obj.timer[0x10]
#define frames_left obj.v1[0x10]

void file_menu_next_substep(void)
{
    game.substep++;
}

/* all 512 colors, from the chip into the area's extra memory and back; the screen's interrupt does it */
void menu_colors_take_all(u8 x, u8 y)
{
    enum { TAKE_ALL = 6 };
    colors_stop(x);
    colors_start(TAKE_ALL, x, y);
}

void menu_colors_put_all(u8 x, u8 y)
{
    enum { PUT_ALL = 7 };
    colors_stop(x);
    colors_start(PUT_ALL, x, y);
}

/* Three bits each: blue, red, green. */
static u16 darker(u16 color)
{
    enum { BLUE = 0x007, RED = 0x038, GREEN = 0x1C0 };
    color &= BLUE | RED | GREEN;
    if (color & BLUE) color -= 0x001;
    if (color & RED) color -= 0x008;
    if (color & GREEN) color -= 0x040;
    return color;
}

/* Every eight frames all colors are a step darker. When it is dark, the file becomes the game's progress, and is
 * saved. */
void file_menu_goes_out(u8 y)
{
    enum { COLORS = 0xD000, COLORS_END = 0xD400, WINDOW = 6 };
    menu_flames_move();
    if (game.substep == 0) {
        tai(0x4003, 0x3C80, 0x7F);                            /* no more changes of tiles and colors */
        tai(0x4003, 0x3C00, 0x60);
        menu_colors_take_all(0, y);
        steps_left = 9;
        frames_left = 1;
        card_15(0x0C);
        file_menu_next_substep();
        return;
    }
    if (--frames_left != 0) return;
    set_bank(WINDOW, game.first_bank + (game.other_banks & 1 ? 0x30 : 0x12));
    for (u16 at = COLORS; at < COLORS_END; at += 2) {
        u16 color = darker(rd16(at));
        wr(at, color);
        wr(at + 1, color >> 8);
    }
    menu_colors_put_all(0, 0x20);                             /* (that number means nothing) */
    frames_left = 8;
    if (--steps_left != 0) return;
    cells_write_from(0x1100);                                 /* an empty tile */
    for (int n = 0; n < 0x10; n++) {
        io_wr(0x0002, 0);
        io_wr(0x0003, 0);
    }
    screen_start_over();
    file_sets_progress();
    if ((s8)game.file >= 0) backup_write();
    game.step++;
}
