/* The color effects: twelve at a time, one step each in every frame, done by the screen's interrupt. An effect
 * plays an animation of some palettes (water, torches, lightning), takes palettes to black or brings them back,
 * sets a single color, or flashes the whole screen. colors.effect[x] says what slot x does and colors.number[x]
 * which one of them.
 *
 * Numbers up to $7F are the same everywhere; those from $80 on are the stage's own, whose tables lie right behind
 * this code. The code is on the disc in three versions: for play, for scenes, and for the opening and the menus.
 *
 * A color is nine bits, three each for green, red and blue. All these run in the interrupt, so what they leave in
 * tmp[] has to be as in the original, needed or not. */
#include "objects.h"

enum { ANIMATION = 1, FADE_OUT, FADE_IN, ONE_COLOR, FLASH, TAKE_ALL, PUT_ALL };        /* colors.effect */
enum { SLOTS_OF_COLORS = 12, STEPS_OF_FADES = 8, STEPS_OF_FLASHES = 16 };
/* the slots that go on while the game is paused, and the one whose flash stops all others */
enum { IN_PAUSE = 2, IN_PAUSE_TOO = 11, FLASHES = 3 };
/* where the pointer to each table of lists is, for the numbers all stages have; the single colors themselves */
enum { ANIMATIONS = 0x9400, FADE_OUTS = 0x9402, FADE_INS = 0x9404, SINGLE_COLORS = 0x9406 };
enum { END = 0xFF };

#define list PTR(tmp[0])                      /* what the effect is made of */
#define packed_colors PTR(tmp[2])

/* a word of the list */
static u16 list_word(u8 at)
{
    return rd(list + at) | rd(list + (u8)(at + 1)) << 8;
}

static void find_list(u16 lists, u8 number)
{
    SET16(bios.al, rd16(lists));
    SET16(tmp[0], nth(PTR(bios.al), number));
}
static void find_list_or_own(u16 lists, u16 own_lists, u8 number)
{
    if (number & 0x80) SET16(tmp[0], nth(own_lists, number));
    else find_list(lists, number);
}

static void select_color(u16 color)
{
    io_wr(0x0402, color);
    io_wr(0x0403, color >> 8);
}
static void put_color(u16 color)
{
    io_wr(0x0404, color);
    io_wr(0x0405, color >> 8);
}

/* Eight colors are packed into nine bytes: the ninth bits of all eight, then the rest of each. The byte before the
 * first says how many times eight come after them. `color` gives one of them as it is to be shown. */
static void put_packed_colors(u16 (*color)(u16 at, bool ninth))
{
    u8 more = rd(packed_colors);
    do {
        u8 ninths = rd(packed_colors + 1);
        for (int n = 0; n < 8; n++) put_color(color(packed_colors + 2 + n, ninths << n & 0x80));
        SET16(tmp[2], packed_colors + 9);
    } while ((s8)--more >= 0);
    tmp[4] = 0;
}
static u16 packed_color(u16 at, bool ninth)
{
    return rd(at) | ninth << 8;
}

/* ---- one frame of all slots ---- */

/* The routine for the effect in slot x. (Some of them hand on the original's register Y.) */
static u8 step(u16 routines, u8 effect, u8 x)
{
    u16 routine = nth(routines, effect - 1);
    return call_regs(go(routine), (Regs){.x = x, .y = effect - 1 << 1}).y;
}
static void step_if_on(u16 routines, u8 x)
{
    if (colors.effect[x] != 0) step(routines, colors.effect[x], x);
}

static u8 all_steps(u16 routines, void (*flash)(u8 x), u8 y)
{
    if (game.holds & 1) {
        step_if_on(routines, IN_PAUSE);
        step_if_on(routines, IN_PAUSE_TOO);
        return LEFTOVER(y);
    }
    if (colors.effect[FLASHES] == FLASH) {
        flash(FLASHES);
        return LEFTOVER(y);
    }
    for (int x = SLOTS_OF_COLORS - 1; x >= 0; x--) {
        if (colors.effect[x] == 0) continue;
        game.self = x;
        y = step(routines, colors.effect[x], x);
    }
    return y;
}

/* 0 colors_animation_steps, 1 colors_fade_out_steps, 2 colors_fade_in_steps, 3 color_s2_set_once or another stage's,
 * 4 colors_flash_steps, 5 colors_all_taken, 6 colors_all_put */
enum { PLAY_ROUTINES = 0x82DB, SCENE_ROUTINES = 0x82EA, MENU_ROUTINES = 0x839C };

void colors_work(u8 *y)
{
    u8 left = all_steps(PLAY_ROUTINES, colors_flash_steps, y ? *y : 0);
    if (y) *y = left;
}
void colors_scene_work(void)
{
    all_steps(SCENE_ROUTINES, colors_flash_scene_steps, 0);
}
void colors_menu_work(void)
{
    all_steps(MENU_ROUTINES, colors_flash_menu_steps, 0);
}

void color_effect_if_on(u8 x)
{
    step_if_on(PLAY_ROUTINES, x);
}
void color_effect_scene_if_on(u8 x)
{
    step_if_on(SCENE_ROUTINES, x);
}
void color_effect_menu_if_on(u8 x)
{
    step_if_on(MENU_ROUTINES, x);
}

u8 color_effect_steps(u8 effect, u8 x)
{
    return step(PLAY_ROUTINES, effect, x);
}
void color_effect_scene_steps(u8 effect, u8 x)
{
    step(SCENE_ROUTINES, effect, x);
}
void color_effect_menu_steps(u8 effect, u8 x)
{
    step(MENU_ROUTINES, effect, x);
}

/* ---- animations ---- */

/* An animation's list: how long each of its pictures stays; how many times it runs again, bit 7: for good; then
 * for each picture the first color it sets and where the packed colors are; $FF at the end. */
void colors_animation_steps(u8 x, u16 own_lists, u8 *y)
{
    while (colors.wait[x] == 0) {
        find_list_or_own(ANIMATIONS, own_lists, colors.number[x]);
        colors.wait[x] = rd(list);
        u8 picture;
        while (rd(list + (picture = (colors.at[x] << 2) + 2)) == END) {
            colors.rounds[x]++;
            colors.at[x] = 0;
            u8 again = rd(list + 1);
            if (again < 0x80 && again < colors.rounds[x]) {
                colors_stop(x);
                if (y) *y = 1;
                return;
            }
        }
        u8 left = colors_put_packed(picture);
        if (y) *y = left;
        colors.at[x]++;
    }
    colors.wait[x]--;
}

u8 colors_put_packed(u8 at)
{
    select_color(list_word(at));
    SET16(tmp[2], list_word(at + 2));
    put_packed_colors(packed_color);
    return 9;
}

/* ---- to black, and back ---- */

/* Each of the color's three parts, where it isn't 0 yet. */
static u16 a_step_darker(u16 color)
{
    for (int part = 0x001; part < 0x200; part <<= 3) {
        if (color & 7 * part) color -= part;
    }
    return color;
}

/* Each time all the palettes of the list get one step darker, from what they are now. The list: how long to wait
 * before the next step, then each palette's first color; $FF at the end. */
void colors_fade_out_steps(u8 x, u16 own_lists)
{
    enum { PALETTE = 0x20 };
    if (colors.wait[x] != 0) {
        colors.wait[x]--;
        return;
    }
    if (++colors.rounds[x] >= STEPS_OF_FADES) {
        colors_stop(x);
        return;
    }
    find_list_or_own(FADE_OUTS, own_lists, colors.number[x]);
    colors.wait[x] = rd(list);
    u8 at = 1, first;
    while ((first = rd(list + at++)) != END) {
        SET16(tmp[8], first | rd(list + at++) << 8);
        select_color(PTR(tmp[8]));
        tai(0x0404, 0x3C60, PALETTE);
        for (int n = 0; n < PALETTE; n += 2) {
            u16 color = a_step_darker(PTR(color_line[n]));
            SET16(color_line[n], color);
            tmp[2] = color & 0x3F;
        }
        select_color(PTR(tmp[8]));
        tia(0x3C60, 0x0404, PALETTE);
    }
}

/* so much less of blue, red and green */
#define less_blue tmp[8]
#define less_red tmp[9]
#define less_green tmp[0xA]

static u8 less(u8 part, u8 by)
{
    return part > by ? part - by : 0;
}
static u16 packed_color_darker(u16 at, bool ninth)
{
    u8 blue = less(rd(at) & 7, less_blue), red = less(rd(at) & 0x38, less_red);
    u8 green = less((rd(at) >> 1 | ninth << 7) & 0xE0, less_green);
    tmp[0xB] = red | blue;
    return green << 1 | tmp[0xB];
}

/* From black, a step brighter each time. The list: how long to wait, then for each lot of colors the first one and
 * where they are, packed; $FF at the end. */
void colors_fade_in_steps(u8 x)
{
    if (colors.wait[x] != 0) {
        colors.wait[x]--;
        return;
    }
    if (++colors.rounds[x] >= STEPS_OF_FADES) {
        colors_stop(x);
        return;
    }
    u8 dark = colors.rounds[x] ^ 7;
    less_blue = dark;
    less_red = dark << 3;
    less_green = dark << 5;
    find_list(FADE_INS, colors.number[x]);
    colors.wait[x] = rd(list);
    u8 at = 1, first;
    while ((first = rd(list + at++)) != END) {
        select_color(first | rd(list + at) << 8);
        SET16(tmp[2], list_word(at + 1));
        at = game.other = at + 3;
        put_packed_colors(packed_color_darker);
    }
}

/* ---- a single color ---- */

/* The table has which color and what it becomes. (From number $40 on, and $C0 on, it would be a byte off: the
 * original adds a bit too many.) */
static u8 set_once(u8 x, u16 own_colors)
{
    u8 number = colors.number[x];
    u16 colors_at = number & 0x80 ? own_colors : rd16(SINGLE_COLORS);
    SET16(tmp[0], colors_at + (u8)(number << 2) + (number >> 6 & 1));
    select_color(list_word(0));
    put_color(list_word(2));
    colors_stop(x);
    return 3;
}

/* each stage's, with its own colors */
u8 color_s0_set_once(u8 x)
{
    return set_once(x, 0x8A0D);
}
u8 color_s1_set_once(u8 x)
{
    return set_once(x, 0x89DD);
}
u8 color_s2_set_once(u8 x)
{
    return set_once(x, 0x89E3);
}
u8 color_s2_end_set_once(u8 x)
{
    return set_once(x, 0x89E9);
}
u8 color_s2x_set_once(u8 x)
{
    return set_once(x, 0x89D7);
}
u8 color_s3_s5_set_once(u8 x)
{
    return set_once(x, 0x89D9);
}
u8 color_s3_end_set_once(u8 x)
{
    return set_once(x, 0x8A01);
}
u8 color_s3x_set_once(u8 x)
{
    return set_once(x, 0x89C7);
}
u8 color_s4_s5x_set_once(u8 x)
{
    return set_once(x, 0x89D1);
}
u8 color_s4x_set_once(u8 x)
{
    return set_once(x, 0x89DF);
}
u8 color_s5_end_set_once(u8 x)
{
    return set_once(x, 0x8A25);
}
u8 color_s6_set_once(u8 x)
{
    return set_once(x, 0x8A0B);
}
u8 color_s7_set_once(u8 x)
{
    return set_once(x, 0x89E1);
}
/* the ends of the stages 1, 2', 3', 4 and 4' */
u8 color_ends_set_once(u8 x)
{
    return set_once(x, 0x89E5);
}
/* the last stage, and the end of stage 7 */
u8 color_final_set_once(u8 x)
{
    return set_once(x, 0x89F3);
}
u8 color_ending_set_once(u8 x)
{
    return set_once(x, 0x89C3);
}
void color_scene_set_once(u8 x)
{
    set_once(x, 0x89D2);
}
void color_menu_set_once(u8 x)
{
    set_once(x, 0x8A84);
}

/* ---- the whole table: to the area's data and back ---- */

/* Every frame, until another effect takes the slot. */
void colors_all_taken(void)
{
    colors_all_ready();
    tai(0x0404, 0xB000, 0x0400);
}
void colors_all_put(void)
{
    colors_all_ready();
    tia(0xB000, 0x0404, 0x0400);
}
void colors_all_ready(void)
{
    set_bank(5, game.first_bank + (game.other_banks & 1 ? 0x30 : 0x12));
    select_color(0);
}

/* ---- the flash ---- */

enum { BACKGROUND = 0x0000, BACKGROUND_BYTES = 0x0200, SPRITES = 0x0180, SPRITES_BYTES = 0x0100 };

/* All palettes of a list get one and the same color, another one in each of 15 frames; there are four such
 * flashes. Then everything is put back as it was. The colors the frames have come first in the tables, then the
 * palettes' list, then the place where the colors are kept meanwhile: the background's, and the last eight
 * palettes of the sprites. */
static void flash(u8 x, u16 frames)
{
    u16 palettes = frames + 0x80, kept = frames + 0xB1;
    game.cannot_pause = 1;
    if (colors.rounds[x] == 0) {
        select_color(BACKGROUND);
        tai(0x0404, kept, BACKGROUND_BYTES);
        select_color(SPRITES);
        tai(0x0404, kept + BACKGROUND_BYTES, SPRITES_BYTES);
    }
    if (++colors.rounds[x] >= STEPS_OF_FLASHES) {
        game.cannot_pause = 0;
        select_color(BACKGROUND);
        tia(kept, 0x0404, BACKGROUND_BYTES);
        select_color(SPRITES);
        tia(kept + BACKGROUND_BYTES, 0x0404, SPRITES_BYTES);
        colors_stop(x);
        return;
    }
    tmp[4] = colors.number[x] << 5;
    u16 color = rd16(frames + (u8)(tmp[4] + (colors.rounds[x] << 1)));
    SET16(tmp[2], color);
    for (u8 at = 0; rd(palettes + at) != END; at += 2) {
        SET16(tmp[8], rd16(palettes + at));
        for (int n = 0; n < 0x20; n += 2) SET16(color_line[n], color);
        select_color(PTR(tmp[8]));
        tia(0x3C60, 0x0404, 0x20);
    }
}

void colors_flash_steps(u8 x)
{
    flash(x, 0x8612);
}
void colors_flash_scene_steps(u8 x)
{
    flash(x, 0x8621);
}
void colors_flash_menu_steps(u8 x)
{
    flash(x, 0x86D3);
}
