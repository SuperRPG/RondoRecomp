/* The opening: the story of Dracula's return, told in pictures with Japanese subtitles, and then the title, which
 * waits for RUN; without it a demo comes next. A list of commands, the script, says at which frame a picture, a
 * subtitle, a color effect, a track or an object comes; the objects do the rest (opening_pictures.c). RUN goes
 * straight to the title once the title has been seen, or if the backup RAM has the game's files.
 *
 * A command: its number, the frame it is for (two bytes), what it takes. The one after it may be for the same frame. */
#include "../system/system.h"

/* where the script starts, and its part for the title */
enum { STORY = 0x8F98, TITLE_ALONE = 0x9192 };
/* how long each command is, and what does it */
enum { LENGTHS = 0x87F0, COMMANDS = 0x8827, FIRST_ARGUMENT = 3 };
/* the opening's parts (game.phase) */
enum { TITLE_WAITS = 2, OVER = 4, RUN_PRESSED = 5 };
/* the title's two objects, and the "PUSH RUN" sign */
enum { TITLE_1 = 8, TITLE_2 = 9, SIGN = HERO };
enum { MOVES = 2, FLIES = 3 };                               /* kinds, of opening_pictures.c */
enum { SUBTITLE = 0x2E, SUBTITLE_BELOW };                    /* the slots of the two lines */
#define subtitle_strip obj.param                             /* where in video RAM it is drawn */
#define subtitle_text obj.timer
#define subtitle_stays obj.v1
#define subtitle_pages obj.v2                                /* v1's times 256 */
enum { RUN = 8 };

#define run_pressed() (pads_pressed[0] & RUN)

/* the byte of the command at `at` */
static u8 argument(u8 at)
{
    return rd(PTR(script[0]) + at);
}

static void start_script(u16 at)
{
    SET16(script[0], at);
    SET16(scene_clock[0], 0xFFFF);
}

static void clear_title(void)
{
    obj.kind[TITLE_1] = 0;
    obj.picture[TITLE_1] = 0;
    obj.kind[TITLE_2] = 0;
    obj.picture[TITLE_2] = 0;
}

/* ---- its parts ---- */

void opening_starts(void)
{
    screen_start_over();
    start_script(STORY);
    game.phase++;
}

void opening_plays(void)
{
    scene_clock_ticks();
    script_runs();
    if (game.can_skip == 0 || !run_pressed()) return;
    start_script(TITLE_ALONE);
    game.phase++;
    card_15(0x0C);
}

void title_waits_for_run(void)
{
    scene_clock_ticks();
    script_runs();
    if (!run_pressed()) return;
    play_sound(0x7A);
    SET16(scene_clock[0], 0x0080);
    clear_title();
    game.phase = RUN_PRESSED;
}

/* The sign blinks, then it goes and the title fades out in two parts. */
void title_ends(void)
{
    if ((game.ticks & 0x0F) == 0 && scene_clock[1] == 0) obj.picture[SIGN] ^= 0x3F;
    if (--scene_clock[0] != 0) return;
    scene_clock[1]++;
    switch (scene_clock[1]) {
    case 1:
        scene_clock[0] = 0x40;
        obj.picture[SIGN] = 0;
        colors_fade_out_0(8);
        return;
    case 2:
        scene_clock[0] = 0x40;
        colors_fade_out_0(9);
        return;
    default:
        game.step++;
        return;
    }
}

/* Nobody has pressed RUN: a demo is next (mode_title, step below 0). */
void opening_is_over(void)
{
    if (--scene_clock[0] != 0) return;
    screen_start_over();
    game.step--;
}

/* RUN has cut the logos short: the title at once. */
void title_comes_back(void)
{
    screen_start_over();
    start_script(TITLE_ALONE);
    game.phase--;
}

/* ---- the script ---- */

void script_goes_on(void)
{
    SET16(script[0], PTR(script[0]) + rd(LENGTHS + argument(0)));
    script_runs();
}

/* The command does its work once its frame has come, and then the next one is looked at. */
void script_runs(void)
{
    if (argument(1) != scene_clock[0] || argument(2) != scene_clock[1]) return;
    call_at_y(nth(COMMANDS, argument(0)), FIRST_ARGUMENT);
}

void script_shows_picture(u8 at)
{
    tiles_put_0(argument(at));
    screen_clear();
    scene_objects_clear();
    script_goes_on();
}

void script_tiles(u8 at)
{
    tiles_put_0(argument(at));
    script_goes_on();
}

void script_colors(u8 at)
{
    colors_animate_0(argument(at));
    script_goes_on();
}

void script_fades_out(u8 at)
{
    colors_fade_out_0(argument(at));
    script_goes_on();
}

void script_fades_in(u8 at)
{
    colors_fade_in_0(argument(at));
    script_goes_on();
}

void script_speech(u8 at)
{
    speech_play(argument(at));
    script_goes_on();
}

void script_music(u8 at)
{
    music_play_once(argument(at));
    script_goes_on();
}

void script_sound(u8 at)
{
    play_sound(argument(at));
    script_goes_on();
}

/* The title is on the way: RUN works there, and from now on in the story too. */
void script_title(void)
{
    game.can_skip = 1;
    game.phase = TITLE_WAITS;
    script_goes_on();
}

void script_ends(void)
{
    game.phase = OVER;
    scene_clock[0] = 0x40;
    obj.kind[TITLE_1] = 0;
    obj.kind[TITLE_2] = 0;
    colors_fade_out_0(7);
}

/* ---- commands that make objects: slot and place (script_places_object), then: ---- */

void script_makes_object(u8 at)
{
    u8 slot = argument(at);
    at = script_places_object(slot, at);
    obj.kind[slot] = argument(at + 1);
    script_goes_on();
}

void script_still_picture(u8 at)
{
    u8 slot = argument(at);
    at = script_places_object(slot, at);
    obj.picture[slot] = argument(at + 1);
    obj.sheet[slot] = argument(at + 2);
    script_goes_on();
}

void script_moving_picture(u8 at)
{
    u8 slot = argument(at);
    at = script_places_object(slot, at);
    obj.param[slot] = argument(at + 1);
    obj.sheet[slot] = argument(at + 2);
    obj.kind[slot] = MOVES;
    script_goes_on();
}

void script_flying_picture(u8 at)
{
    u8 slot = argument(at);
    at = script_places_object(slot, at);
    obj.picture[slot] = argument(at + 1);
    obj.sheet[slot] = argument(at + 2);
    obj.param[slot] = argument(at + 3);
    obj.timer[slot] = argument(at + 4);
    obj.kind[slot] = FLIES;
    script_goes_on();
}

static void make_subtitle(u8 slot, u8 y, u8 at)
{
    object_clear(slot);
    obj.kind[slot]++;
    subtitle_strip[slot] = argument(at);
    subtitle_text[slot] = argument(at + 1);
    subtitle_stays[slot] = argument(at + 2);
    subtitle_pages[slot] = argument(at + 3);
    obj.y[slot] = y;
    script_goes_on();
}

void script_subtitle(u8 at)
{
    make_subtitle(SUBTITLE, 0xC8, at);
}

void script_subtitle_below(u8 at)
{
    make_subtitle(SUBTITLE_BELOW, 0xD8, at);
}

/* ---- left over ---- */

/* The six tiles of two letters (text_draws_two, stage_select.c) go onto the map at tmp[8], which goes on by three. It
 * is loaded with the title and the file menu, but nothing calls it.
 * takes tmp[8], tmp[9], arg[0], arg[1]: the tiles' end; gives tmp[8], tmp[9] */
void text_puts_two_on_map(void)
{
    enum { PALETTE_15 = 0xF000, MAP_WIDTH = 64 };
    u16 cell = PTR(tmp[8]);
    vdc_select_write();
    chip_put(cell);
    SET16(tmp[8], cell + 3);
    vdc_select_data();
    u16 end = PALETTE_15 | PTR(arg[0]) >> 4;
    SET16(bios.al, end);
    for (int n = 6; n > 3; n--) chip_put(end - n);
    vdc_select_write();
    chip_put(cell + MAP_WIDTH);
    vdc_select_data();
    for (int n = 3; n > 0; n--) chip_put(end - n);
}
