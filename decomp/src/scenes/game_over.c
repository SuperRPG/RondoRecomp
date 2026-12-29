/* GAME OVER, and the menu after it: CONTINUE, SAVE & END, and PLAYER CHANGE once Maria has been freed.
 *
 * Eight objects are the eight letters, in the slots of the hero and the weapons. Richter's slide in from the left, then
 * sink by their own height through a line below which they have their final shape. Maria's grow from nothing where they
 * are, one after another. After a while, or with RUN, all but the letters goes dark, and the menu comes. */
#include "objects.h"

enum { LETTERS = 8, LAST_LETTER = 7, CURSOR = 8 };
enum { BUTTON_I = 1, SELECT = 4, RUN = 8, UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80 };
enum { PLAYER_CHANGE = 2 };                                  /* game.choice */
enum { MUSIC = 0x61, SILENCE = 0xFF, CURSOR_MOVES = 1 };

enum { RICHTER_PHASES = 0x800B, MARIA_PHASES = 0x801A };
/* the letters' final pictures, 128 bytes each: 16 words for the lines of each of the four planes */
enum { RICHTER_LETTERS = 0xB754, MARIA_LETTERS = 0xBB54, LETTER_BYTES = 0x80 };
enum { LETTERS_IN_VRAM = 0x6E00, LETTER_WORDS = 0x40 };

/* obj.timer of a letter of Richter's, once it has slid in: how far it has sunk */
enum { SUNK = 0x10, ALL_DONE = 0x11 };
/* obj.state of one of Maria's */
enum { LETTER_WAITS, LETTER_GROWS, LETTER_IS_THERE };
enum { FULL_SIZE = 0x20 };                                   /* its obj.timer then */

#define frames_left obj.v1
#define rounds_left obj.v2                                   /* of 256 frames, but always 1 here */
#define darker_in obj.v1
#define steps_left obj.timer

void game_over_works(u8 y)
{
    /* 0 game_over_richter_starts, 1 game_over_richter, or 0 game_over_maria_starts, 1 game_over_maria;
     * 2 game_over_darkens, 3 continue_menu_set_up, 4 continue_menu_shows, 5 continue_menu_works */
    call_at_y(nth(game.character == 0 ? RICHTER_PHASES : MARIA_PHASES, game.phase), y);
}

/* Leaves the last letter's slot in arg[0]. */
void game_over_begins(void)
{
    play_sound(MUSIC);
    game.sprite_order = 0;
    vram_clears_tiles(LETTERS, LETTERS_IN_VRAM & 0xFF, LETTERS_IN_VRAM >> 8);
    arg[0] = LAST_LETTER;
}

void game_over_next_phase(void)
{
    game.substep = 0;
    game.phase++;
}

void game_over_waits(void)
{
    if (--frames_left[HERO] != 0) return;
    if (--rounds_left[HERO] != 0) return;
    game_over_next_phase();
}

/* Where a letter's picture is in video RAM, to tmp[0]; how far into the final pictures its own is, to tmp[8]. */
void letter_finds_pictures(u8 x)
{
    SET16(tmp[0], LETTERS_IN_VRAM + x * LETTER_WORDS);
    set_bank(5, game.first_bank + 0x10);
    set_bank(6, game.first_bank + 0x11);
    SET16(tmp[8], x * LETTER_BYTES);
}

static void letter_finds_final_picture(u8 x, u16 pictures)
{
    letter_finds_pictures(x);
    SET16(tmp[8], PTR(tmp[8]) + pictures);
}

/* ---- Richter's ---- */

void game_over_richter_starts(void)
{
    game_over_begins();
    for (int x = arg[0]; x >= 0; x--) {
        object_clear(x);
        obj.timer[x] = 2 * x;
        obj.picture[x] = 0x0D + x;
        obj.sheet[x] = 5;
        obj.x[x] = 0x48;
        obj.y[x] = 0x59;
    }
    colors_animate_0(0x0D);
    rounds_left[HERO] = 1;
    frames_left[HERO] = 0xC0;
    game.phase++;
}

void game_over_richter(void)
{
    if (pads_pressed[0] & RUN && obj.timer[LAST_LETTER] == ALL_DONE) {
        game_over_next_phase();
        return;
    }
    for (int x = LAST_LETTER; x >= 0; x--) letter_slides_and_sinks(x);
    if (obj.timer[LAST_LETTER] == ALL_DONE) game_over_waits();
    else if (obj.timer[LAST_LETTER] == SUNK) obj.timer[LAST_LETTER]++;
}

void letter_slides_and_sinks(u8 x)
{
    if (obj.state[x] == 0) {
        if (obj.timer[x] == 0) {
            obj.state[x]++;
            return;
        }
        obj.x[x] += 8;
        obj.timer[x]--;
        return;
    }
    if (obj.timer[x] >= SUNK) return;
    letter_finds_final_picture(x, RICHTER_LETTERS);
    for (int plane = 0; plane < 4; plane++) letter_line_changes(plane * 16 + 15, x);
    obj.y[x]++;
    obj.timer[x]++;
}

/* The lines from the bottom up, one for each pixel it sinks: so they change at the same height of the screen. */
void letter_line_changes(u8 bottom, u8 x)
{
    u8 line = bottom - obj.timer[x];
    vram_write_at(tmp[0] + line, tmp[1]);
    u16 from = PTR(tmp[8]) + (u8)(line << 1);
    io_wr(0x0002, rd(from));
    io_wr(0x0003, rd(from + 1));
}

/* ---- Maria's ---- */

void game_over_maria_starts(void)
{
    game_over_begins();
    for (int x = arg[0]; x >= 0; x--) {
        object_clear(x);
        obj.picture[x] = 0x0D + x;
        obj.x[x] = 0x48 + 16 * x;
        obj.sheet[x] = 5;
        obj.y[x] = 0x68;
    }
    colors_animate_0(0x0D);
    rounds_left[HERO] = 1;
    frames_left[HERO] = 0x10;
    obj.state[0] = LETTER_GROWS;
    game.phase++;
}

static void letter_is_there_at_once(u8 x)
{
    letter_finds_final_picture(x, MARIA_LETTERS);
    vram_write_at(tmp[0], tmp[1]);
    for (int n = 0; n < LETTER_BYTES; n += 2) {
        io_wr(0x0002, rd(PTR(tmp[8]) + n));
        io_wr(0x0003, rd(PTR(tmp[8]) + n + 1));
    }
}

void game_over_maria(void)
{
    bool all_there = obj.state[LAST_LETTER] == LETTER_IS_THERE;
    if (pads_pressed[0] & RUN) {
        if (!all_there) {
            for (int x = LAST_LETTER; x >= 0; x--) letter_is_there_at_once(x);
        }
        game_over_next_phase();
    } else if (all_there) {
        game_over_waits();
    } else {
        for (int x = LAST_LETTER; x >= 0; x--) letter_in_turn(x);
    }
}

void letter_in_turn(u8 x)
{
    if (obj.state[x] != LETTER_GROWS) return;
    letter_finds_final_picture(x, MARIA_LETTERS);
    letter_grows(x);
    if (obj.timer[x] != FULL_SIZE) return;
    obj.state[x]++;
    obj.state[x + 1]++;
}

/* The picture at work: for each plane the 16 lines of its left half, then those of the right one. */
#define lines buffer
enum { PLANE = 0x20, RIGHT_HALF = 0x10 };
/* the original's counter and factor: left as it leaves them, since the tools take them for something others read */
#define halves_left arg[5]
#define size_kept arg[6]

/* The final picture, shrunk to the size it has by now, goes to video RAM. */
void letter_grows(u8 x)
{
    for (int plane = 0; plane < 4; plane++) {
        for (int n = 0; n < 16; n++) {
            u16 from = PTR(tmp[8]) + plane * PLANE + 2 * n;
            lines[plane * PLANE + RIGHT_HALF + n] = rd(from);
            lines[plane * PLANE + n] = rd(from + 1);
        }
    }
    u8 size = ++obj.timer[x] * (0x100 / FULL_SIZE);
    if (size != 0) {
        letter_shrunk_upright(size);
        letter_shrunk_across(size);
    }
    vram_write_at(tmp[0], tmp[1]);
    for (int plane = 0; plane < 4; plane++) {
        for (int n = 0; n < 16; n++) {
            io_wr(0x0002, lines[plane * PLANE + RIGHT_HALF + n]);
            io_wr(0x0003, lines[plane * PLANE + n]);
        }
    }
}

/* To so many 256ths of its height: from the middle outwards the lines that are left move together, and those beyond are
 * cleared. */
void letter_shrunk_upright(u8 size)
{
    int part = size, to = 7;
    size_kept = size;
    for (int from = 7; from >= 0; from--) {
        part += size;
        if (part < 0x100) continue;
        part -= 0x100;
        letter_line_copied(from, to);
        letter_line_copied(from ^ 0x0F, to ^ 0x0F);
        to--;
    }
    for (; to >= 0; to--) {
        u8 above = to, below = to ^ 0x0F;
        for (halves_left = 8; halves_left != 0; halves_left--) {
            above = letter_line_cleared(above);
            below = letter_line_cleared(below);
        }
    }
}

/* Gives back where the line goes on: in the other half, or the next plane. */
u8 letter_line_cleared(u8 at)
{
    lines[at] = 0;
    return at + RIGHT_HALF;
}

void letter_line_copied(u8 from, u8 to)
{
    for (halves_left = 8; halves_left != 0; halves_left--) {
        lines[to] = lines[from];
        from += RIGHT_HALF;
        to += RIGHT_HALF;
    }
}

/* Its width: the same, with the picture on its side. */
void letter_shrunk_across(u8 size)
{
    letter_turned();
    letter_shrunk_upright(size);
    letter_turned();
}

void letter_turned(void)
{
    u8 at = 0;
    for (int plane = 0; plane < 4; plane++) at = letter_plane_turned(at);
}

/* Lines become columns, in each quarter for itself: what is near the middle of the picture stays near it, which is all
 * that matters. */
u8 letter_plane_turned(u8 at)
{
    at = letter_quarter_turned(at);
    at = letter_quarter_turned_other_way(at);
    at = letter_quarter_turned_other_way(at);
    return letter_quarter_turned(at);
}

u8 letter_quarter_turned(u8 at)
{
    u8 from = at;
    for (int line = 0; line < 8; line++) {
        u8 dots = lines[from++];
        for (int n = 0; n < 8; n++, dots <<= 1) tmp[8 + n] = tmp[8 + n] << 1 | dots >> 7;
    }
    return letter_quarter_stored(at);
}

u8 letter_quarter_turned_other_way(u8 at)
{
    u8 from = at;
    for (int line = 0; line < 8; line++) {
        u8 dots = lines[from++];
        for (int n = 7; n >= 0; n--, dots <<= 1) tmp[8 + n] = tmp[8 + n] >> 1 | (dots & 0x80);
    }
    return letter_quarter_stored(at);
}

u8 letter_quarter_stored(u8 at)
{
    for (int n = 0; n < 8; n++) lines[at++] = tmp[8 + n];
    return at;
}

/* ---- the picture goes dark ---- */

enum { COLORS = 0xB000, COLORS_END = 0xB400, LETTERS_COLORS = 0xB2A0, PALETTE = 0x20 };

/* 16 colors: green, red and blue, three bits each, a step darker. */
static void palette_darker(u16 at)
{
    for (int n = 0; n < PALETTE; n += 2) {
        u16 color = rd16(at + n);
        if (color & 0x0007) color -= 0x0001;
        if (color & 0x0038) color -= 0x0008;
        if (color & 0x01C0) color -= 0x0040;
        wr(at + n, color);
        wr(at + n + 1, color >> 8 & 1);
    }
}

/* Every fourth frame, but for the letters. */
void game_over_darkens(u8 y)
{
    if (game.substep == 0) {
        tai(0x4003, 0x3C80, 0x7F);                           /* no effect goes on */
        tai(0x4003, 0x3C00, 0x60);
        colors_take_all(0, y);
        steps_left[HERO] = 9;
        darker_in[HERO] = 1;
        game.substep++;
        return;
    }
    if (--darker_in[HERO] != 0) return;
    set_bank(5, game.first_bank + (game.other_banks & 1 ? 0x30 : 0x12));
    for (u16 at = COLORS; at != COLORS_END; at += PALETTE) {
        if (at != LETTERS_COLORS) palette_darker(at);
    }
    colors_put_all(0, PALETTE);
    darker_in[HERO] = 4;
    if (--steps_left[HERO] == 0) game.phase++;
}

/* ---- the menu ---- */

/* for each line, which one comes above it; from the third number on, which one below */
enum { MOVES_OF_TWO = 0x8492, MOVES_OF_THREE = 0x8496 };
enum { CURSOR_Y = 0x849B, CHOSEN_SOUNDS = 0x849E, CURSOR_COLORS = 0x84BE, GLOW_STEPS = 10 };
enum { LINE_COLORS = 0x0E };                                 /* the first line lit; the next number, the second */

static bool can_be_maria(void)
{
    return game.stage != 0 && progress[0] & 1;
}
static bool can_change_hero(void)
{
    return can_be_maria() || third_hero_ready;
}

/* With a third hero (view.h) PLAYER CHANGE has a choice too: LEFT and RIGHT go through the others. */
static void another_player(int way)
{
    do player_wanted = next_player(player_wanted, can_be_maria(), way);
    while (player_wanted == who_plays());
}
/* (mode_game_over turns Richter into Maria then, and her into him.) */
static void player_is_the_wanted(void)
{
    plays_now(player_wanted);
    game.character ^= 1;
}

void continue_menu_set_up(void)
{
    objects_clear();
    game.life_taken = 0;
    game.not_read_too = 0;
    game.raster = 0;
    layers.x[0] = 0;
    layers.x_high[0] = 0;
    layers.y[0] = 0;
    layers.y_high[0] = 0;
    object_clear(CURSOR);                                    /* (up to slot 15 was meant: the loop ends at once) */
    for (int x = 0x54; x < SLOTS; x++) object_clear(x);
    game.phase++;
    tiles_put_0(0x6C);
    obj.picture[CURSOR] = 4;
    obj.sheet[CURSOR] = 3;
    obj.x[CURSOR] = 0x4F;
    game.choice = 0;
    if (third_hero_ready) player_wanted = who_plays();
    continue_cursor_placed();
}

void continue_menu_shows(void)
{
    colors_animate_0(LINE_COLORS);
    if (!can_change_hero()) {
        /* the third line is wiped out again */
        vram_write_at(0x40, 0x05);
        for (int n = 0; n < 0x20; n++) {
            io_wr(0x0002, 0x10);
            io_wr(0x0003, 0x01);
        }
    }
    game.phase++;
}

/* game.step: chosen (mode_game_over goes on from there). */
void continue_menu_works(void)
{
    continue_cursor_glows();
    if (pads_pressed[0] & (RUN | BUTTON_I)) {
        play_sound(rd(CHOSEN_SOUNDS + game.character));
        play_sound(SILENCE);                                 /* (at once: nobody hears the one before) */
        if (third_hero_ready && game.choice == PLAYER_CHANGE) player_is_the_wanted();
        game.step++;
        return;
    }
    if (third_hero_ready && (player_wanted >= PLAYERS || player_wanted == who_plays())) another_player(1);
    if (third_hero_ready && game.choice == PLAYER_CHANGE && pads_pressed[0] & (LEFT | RIGHT)) {
        another_player(pads_pressed[0] & RIGHT ? 1 : -1);
        play_sound(CURSOR_MOVES);
    }
    u8 way = pads_pressed[0] & (UP | DOWN | SELECT);
    if (way == 0) return;
    u8 move = game.choice + (way & UP ? 0 : 2);
    game.choice = rd((can_change_hero() ? MOVES_OF_THREE : MOVES_OF_TWO) + move);
    colors_animate_0(LINE_COLORS + game.choice);
    play_sound(CURSOR_MOVES);
    continue_cursor_placed();
}

void continue_cursor_placed(void)
{
    obj.y[CURSOR] = rd(CURSOR_Y + game.choice);
}

void continue_cursor_glows(void)
{
    if ((game.ticks & 3) != 0) return;
    colors_set_one(rd(CURSOR_COLORS + obj.timer[CURSOR]), 0);
    if (++obj.timer[CURSOR] >= GLOW_STEPS) obj.timer[CURSOR] = 0;
}
