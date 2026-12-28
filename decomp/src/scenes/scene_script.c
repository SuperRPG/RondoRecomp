/* The scenes told in pictures: a list of commands, the script, says at which frame a picture, a figure, a line of
 * text, a color effect, a tune or speech comes. Three programs have it, each with a copy of this code and more
 * commands than the one before: the prologue (prologue.c), the scenes between the stages (rescues.c) and the ending
 * (ending.c). The opening's is much the same (opening.c).
 *
 * A command: its number, the frame it is for (two bytes), what it takes. The one after it may be for the same frame.
 * The scene's clock starts at -1, so the first frame is 0. */
#include "../system/system.h"

enum { RUN = 8 };
/* how long each command is, and what does it, in the prologue and in the ending. The scenes between the stages each
 * have these tables at a place of their own: `lengths`, and `commands` right after it */
enum { PROLOGUE_LENGTHS = 0x8030, PROLOGUE_COMMANDS = 0x806A, ENDING_LENGTHS = 0x8043, ENDING_COMMANDS = 0x8082 };
enum { FIRST_ARGUMENT = 3 };
/* from a scene's commands to the routines of its kinds of objects */
enum { TO_COMMANDS = 0x3B, TO_OBJECTS = 0x1A9 };
/* the ending's parts (game.phase) */
enum { WAITS_FOR_RUN = 2 };
/* those set free (progress[0]) */
enum { MARIA = 1, ANNETTE = 8, ALL_FOUR = 0x0F };
/* the kinds every scene has (WALKING: the ending only); then come its own */
enum { LINE_OF_TEXT = 1, ANIMATED, MOVING, WALKING };
enum { LINE = 0x2E, LINE_BELOW };                            /* the slots of the two lines of text */
/* a line of text, as in opening_text.c */
#define strip obj.param
#define text obj.timer
#define stays obj.v1
#define stays_pages obj.v2                                   /* stays's times 256 */

/* the byte of the command at `at` */
static u8 argument(u8 at)
{
    return rd(PTR(script[0]) + at);
}

static void start_script(u16 at)
{
    SET16(script[0], at);
    SET16(scene_clock[0], 0xFFFF);
    game.phase++;
}

/* ---- the scenes ---- */

void scene_works(void)
{
    scene_does_phase(game.phase << 1);
}

/* 0 prologue_starts, captive_scene_starts, maria_scene_starts or annette_scene_starts,
 * 1 prologue_plays or interlude_plays */
void scene_does_phase(u8 twice_the_phase)
{
    call_at(rd16(0x8007 + twice_the_phase));
}

void prologue_starts(void)
{
    screen_start_over();
    start_script(0x8AA3);
}

/* Annette with Dracula, after the ship. */
void captive_scene_starts(void)
{
    screen_start_over();
    start_script(0x838D);
}

void maria_scene_starts(void)
{
    screen_start_over();
    progress[0] |= MARIA;
    start_script(0x8383);
}

/* Maria the player comes to free her too, and has a script of her own. */
static void annette_is_free(void)
{
    progress[0] |= ANNETTE;
    start_script(nth(0x802D, game.character));
}
void annette_scene_starts(void)
{
    screen_start_over();
    annette_is_free();
}

/* These three were never meant to run. In play, the entry at $800C is where objects feel the ground; in the programs
 * of the scenes that is the middle of an instruction, of the three routines above. */
void prologue_starts_askew(void)
{
    game.not_read_either <<= 1;
    start_script(0x8AA3);
}
void captive_scene_starts_askew(void)
{
    game.not_read_either <<= 1;
    start_script(0x838D);
}
void annette_scene_starts_askew(void)
{
    game.not_read_either <<= 1;
    annette_is_free();
}

void prologue_plays(void)
{
    scene_clock_ticks();
    prologue_script_runs();
    scene_objects_work(0x81F9);
}

void interlude_plays(u16 commands)
{
    scene_clock_ticks();
    interlude_script_runs(commands);
    scene_objects_work(commands + TO_OBJECTS);
}

void scene_clock_ticks(void)
{
    SET16(scene_clock[0], PTR(scene_clock[0]) + 1);
}

/* ---- the ending ---- */

void ending_entry(void)
{
    ending_works(SPRITES, 0);
}

void ending_works(u8 bank, bool c)
{
    set_window(5, bank + c);
    ending_does_phase(game.phase);
}

void ending_does_phase(u8 phase)
{
    /* 0 ending_starts, 1 ending_plays, 2 ending_waits_for_run */
    call_at(nth(0x800E, phase));
}

void ending_starts(void)
{
    screen_start_over();
    start_script(0x8E8A);
}

void ending_plays(void)
{
    scene_clock_ticks();
    ending_script_runs();
    ending_objects_work();
}

void ending_waits_for_run(void)
{
    if (pads_pressed[0] & RUN) ending_is_over();
}

void ending_is_over(void)
{
    game.step++;
}

/* Never meant to run either: the entry at $800F, where objects feel the ground's top, is in the middle of the ending's
 * table of phases. */
void ending_table_run_as_code(void)
{
    ending_is_over();
}

/* ---- the script ---- */

/* The command does its work once its frame has come, and then the next one is looked at. */
static void run_script(u16 commands)
{
    if (argument(1) != scene_clock[0] || argument(2) != scene_clock[1]) return;
    call_at_y(nth(commands, argument(0)), FIRST_ARGUMENT);
}
void prologue_script_runs(void)
{
    run_script(PROLOGUE_COMMANDS);
}
void interlude_script_runs(u16 commands)
{
    run_script(commands);
}
void ending_script_runs(void)
{
    run_script(ENDING_COMMANDS);
}

static void pass_command(u16 lengths)
{
    SET16(script[0], PTR(script[0]) + rd(lengths + argument(0)));
}
void prologue_goes_on(void)
{
    pass_command(PROLOGUE_LENGTHS);
    prologue_script_runs();
}
void interlude_goes_on(u16 lengths)
{
    pass_command(lengths);
    interlude_script_runs(lengths + TO_COMMANDS);
}
void ending_goes_on(void)
{
    pass_command(ENDING_LENGTHS);
    ending_script_runs();
}

/* ---- the commands, by number. `at`: where in the command the first thing it takes is ---- */

/* 0: another picture; the figures and the layers' places go. */
static void show_picture(u8 at)
{
    enum { LAYERS = 0x3E00, LAYERS_BYTES = 0xEE };
    tiles_put_0(argument(at));
    screen_clear();
    scene_objects_clear();
    clear_ram(LAYERS, LAYERS_BYTES);
}
void prologue_shows_picture(u8 at)
{
    show_picture(at);
    prologue_goes_on();
}
void interlude_shows_picture(u8 at, u16 lengths)
{
    show_picture(at);
    interlude_goes_on(lengths);
}
void ending_shows_picture(u8 at)
{
    show_picture(at);
    ending_goes_on();
}

void scene_objects_clear(void)
{
    for (int x = 0; x < SLOTS; x++) object_clear(x);
}

/* 1 */
void prologue_starts_colors(u8 at)
{
    colors_animate_0(argument(at));
    prologue_goes_on();
}
void interlude_starts_colors(u8 at, u16 lengths)
{
    colors_animate_0(argument(at));
    interlude_goes_on(lengths);
}
void ending_starts_colors(u8 at)
{
    colors_animate_0(argument(at));
    ending_goes_on();
}

/* 2: the end. */
void scene_is_over(void)
{
    game.step--;
}
void ending_stops_playing(void)
{
    game.phase = WAITS_FOR_RUN;
}

/* What the next few take first: an object's slot, then its place. Gives the slot, and `at` is behind them. */
static u8 place_object(u8 *at)
{
    u8 x = argument(*at);
    *at = script_places_object(x, *at) + 1;
    return x;
}
/* `at`: where the slot is; gives where the last byte of the place is */
u8 script_places_object(u8 x, u8 at)
{
    object_clear(x);
    obj.x[x] = argument(++at);
    obj.x_page[x] = argument(++at);
    obj.y[x] = argument(++at);
    obj.y_page[x] = argument(++at);
    return at;
}

/* 3: an object of a kind of its own. */
static void make_object(u8 at)
{
    u8 x = place_object(&at);
    obj.kind[x] = argument(at);
}
void prologue_makes_object(u8 at)
{
    make_object(at);
    prologue_goes_on();
}
void interlude_makes_object(u8 at, u16 lengths)
{
    make_object(at);
    interlude_goes_on(lengths);
}
void ending_makes_object(u8 at)
{
    make_object(at);
    ending_goes_on();
}

/* 4: a figure that stays as it is. */
static void put_still(u8 at)
{
    u8 x = place_object(&at);
    obj.picture[x] = argument(at++);
    obj.sheet[x] = argument(at);
}
void prologue_puts_still(u8 at)
{
    put_still(at);
    prologue_goes_on();
}
void interlude_puts_still(u8 at, u16 lengths)
{
    put_still(at);
    interlude_goes_on(lengths);
}
void ending_puts_still(u8 at)
{
    put_still(at);
    ending_goes_on();
}

/* 5: speech from the ADPCM memory. */
void prologue_has_no_speech(void)
{
    prologue_goes_on();
}
void interlude_plays_speech(u8 at, u16 lengths)
{
    speech_play(argument(at));
    interlude_goes_on(lengths);
}
void ending_plays_speech(u8 at)
{
    speech_play(argument(at));
    ending_goes_on();
}

/* 6 */
void prologue_fades_out(u8 at)
{
    colors_fade_out_0(argument(at));
    prologue_goes_on();
}
void interlude_fades_out(u8 at, u16 lengths)
{
    colors_fade_out_0(argument(at));
    interlude_goes_on(lengths);
}
void ending_fades_out(u8 at)
{
    colors_fade_out_0(argument(at));
    ending_goes_on();
}

/* 7 */
void prologue_fades_in(u8 at)
{
    colors_fade_in_0(argument(at));
    prologue_goes_on();
}
void interlude_fades_in(u8 at, u16 lengths)
{
    colors_fade_in_0(argument(at));
    interlude_goes_on(lengths);
}
void ending_fades_in(u8 at)
{
    colors_fade_in_0(argument(at));
    ending_goes_on();
}

/* 8: a track of the disc. */
void prologue_plays_music(u8 at)
{
    music_play_once(argument(at));
    prologue_goes_on();
}
void interlude_plays_music(u8 at, u16 lengths)
{
    music_play_once(argument(at));
    interlude_goes_on(lengths);
}
void ending_plays_music(u8 at)
{
    music_play_once(argument(at));
    ending_goes_on();
}

/* 9 and $A: a line of Japanese text, and the one below it. */
static void write_line(u8 slot, u8 y, u8 at)
{
    object_clear(slot);
    obj.kind[slot] = LINE_OF_TEXT;
    strip[slot] = argument(at++);
    text[slot] = argument(at++);
    stays[slot] = argument(at++);
    stays_pages[slot] = argument(at);
    obj.y[slot] = y;
}
void prologue_writes_line(u8 at)
{
    write_line(LINE, 0xC8, at);
    prologue_goes_on();
}
void interlude_writes_line(u8 at, u16 lengths)
{
    write_line(LINE, 0xC8, at);
    interlude_goes_on(lengths);
}
void ending_writes_line(u8 at)
{
    write_line(LINE, 0x40, at);
    obj.x_page[LINE]--;
    ending_goes_on();
}
void prologue_writes_line_below(u8 at)
{
    write_line(LINE_BELOW, 0xD8, at);
    prologue_goes_on();
}
void interlude_writes_line_below(u8 at, u16 lengths)
{
    write_line(LINE_BELOW, 0xD8, at);
    interlude_goes_on(lengths);
}
void ending_writes_line_below(u8 at)
{
    write_line(LINE_BELOW, 0xD8, at);
    ending_goes_on();
}

/* $B: the ending waits for RUN from here on, though its script goes on. The other scenes have no such phase. */
void prologue_next_phase(void)
{
    game.phase = WAITS_FOR_RUN;
    prologue_goes_on();
}
void interlude_next_phase(u16 lengths)
{
    game.phase = WAITS_FOR_RUN;
    interlude_goes_on(lengths);
}
void ending_next_phase(void)
{
    game.phase = WAITS_FOR_RUN;
    ending_goes_on();
}

/* $C: tiles, and all else stays. */
void prologue_puts_tiles(u8 at)
{
    tiles_put_0(argument(at));
    prologue_goes_on();
}
void interlude_puts_tiles(u8 at, u16 lengths)
{
    tiles_put_0(argument(at));
    interlude_goes_on(lengths);
}
void ending_puts_tiles(u8 at)
{
    tiles_put_0(argument(at));
    ending_goes_on();
}

/* $D: a figure with one of the scene's animations. */
static void put_animated(u8 at)
{
    u8 x = place_object(&at);
    obj.param[x] = argument(at++);
    obj.sheet[x] = argument(at);
    obj.kind[x] = ANIMATED;
}
void prologue_puts_animated(u8 at)
{
    put_animated(at);
    prologue_goes_on();
}
void interlude_puts_animated(u8 at, u16 lengths)
{
    put_animated(at);
    interlude_goes_on(lengths);
}
void ending_puts_animated(u8 at)
{
    put_animated(at);
    ending_goes_on();
}

/* $E: a figure that moves for some time. */
static void put_moving(u8 at)
{
    u8 x = place_object(&at);
    obj.picture[x] = argument(at++);
    obj.sheet[x] = argument(at++);
    obj.param[x] = argument(at++);
    obj.timer[x] = argument(at);
    obj.kind[x] = MOVING;
}
void prologue_puts_moving(u8 at)
{
    put_moving(at);
    prologue_goes_on();
}
void interlude_puts_moving(u8 at, u16 lengths)
{
    put_moving(at);
    interlude_goes_on(lengths);
}
void ending_puts_moving(u8 at)
{
    put_moving(at);
    ending_goes_on();
}

/* $F: the next pictures' tiles. They were loaded into the ADPCM memory, 4 times 16 KB, while it was not needed for
 * sound. */
enum { PARTS = 4, PART_BYTES = 0x4000, TO_BANK = 0x10 };
static void unload_part(u8 part)
{
    /* The carry and the bits from the right mean nothing for the four parts there are: the original does it so. */
    int bank = (u8)(part * 2) + TO_BANK;
    bank += bank >> 8;
    set_window(5, bank);
    set_window(6, bank + 1);
    bios.cl = 0;                                             /* from: part * PART_BYTES */
    bios.ch = part << 6 | part >> 3;
    SET16(bios.bl, 0xA000);                                  /* to */
    SET16(bios.al, PART_BYTES);
    bios.dh = 0;
    card_18();
}
static void unload_all(void)
{
    for (int part = 0; part < PARTS; part++) unload_part(part);
}
void interlude_unloads_samples(u16 lengths)
{
    unload_all();
    interlude_goes_on(lengths);
}
void ending_unloads_samples(void)
{
    unload_all();
    ending_goes_on();
}
/* gives tmp[0] */
void prologue_unloads_samples(void)
{
    tmp[0] = 0;
    prologue_unloads_part();
}
/* tmp[0]: which one */
void prologue_unloads_part(void)
{
    unload_part(tmp[0]);
    prologue_unloads_next();
}
void prologue_unloads_next(void)
{
    if (++tmp[0] != PARTS) prologue_unloads_part();
    else prologue_goes_on();
}

/* $10: another page of the background. */
static void turn_page(u8 at)
{
    u8 page = argument(at);
    layers.x_high[0] = page >> 4;
    layers.y_high[0] = page & 0x0F;
}
void interlude_turns_page(u8 at, u16 lengths)
{
    turn_page(at);
    interlude_goes_on(lengths);
}
void ending_turns_page(u8 at)
{
    turn_page(at);
    ending_goes_on();
}

/* $11: a figure that moves and has an animation. */
void ending_puts_walking(u8 at)
{
    u8 x = place_object(&at);
    obj.v1[x] = argument(at++);                              /* the animation */
    obj.sheet[x] = argument(at++);
    obj.param[x] = argument(at++);
    obj.timer[x] = argument(at);
    obj.kind[x] = WALKING;
    ending_goes_on();
}

/* $12: with all four set free, the ending goes on in another way. */
void ending_looks_who_is_saved(void)
{
    if ((progress[0] & ALL_FOUR) == ALL_FOUR) {
        SET16(script[0], 0x9225);
        game.sprite_order = 0;
    }
    ending_goes_on();
}

/* ---- the objects ---- */

void scene_objects_work(u16 routines)
{
    for (int x = 0; x < SLOTS; x++)
        if (obj.kind[x] != 0) scene_object_works(obj.kind[x], x, routines);
}

/* gives tmp[0], tmp[1] */
void scene_object_works(u8 kind, u8 x, u16 routines)
{
    u8 n = kind - 1;
    SET16(tmp[0], nth(routines, n));
    call_at_axyc(PTR(tmp[0]), tmp[1], x, n << 1, n >> 7);
}

void ending_objects_work(void)
{
    for (int x = 0; x < SLOTS; x++)
        if (obj.kind[x] != 0) ending_object_works(obj.kind[x], x);
}

void ending_object_works(u8 kind, u8 x)
{
    /* /* 1 roll_line_works, 2 scene_object_animates, 3 scene_object_moves, 4 richter_walks_along_cliff, 5
     * flames_behind_dracula, 6 meadow_passes, 7 rocks_come_down, 8 rock_falls, 9 ride_layers_move, A roll_makes_lines,
     * B dracula_flickers, C horse_drifts, D the_end_letters_load, E roll_makes_lines */
    run_nth(0x826F, kind - 1, x);
}

/* Kind 2. The animation plays once, or over and over from $80 on. */
void scene_object_animates(u8 x, u16 animations)
{
    if (obj.state[x] != 0) return;
    bool ended;
    animate_nth(obj.param[x], x, animations, &ended);
    if (ended && (s8)obj.param[x] >= 0) obj.state[x]++;
}

/* Kind 3: straight on, and then it stays. obj.param: which of the scene's speeds. */
void scene_object_moves(u8 x, u16 speeds_x_part, u16 speeds_x, u16 speeds_y_part, u16 speeds_y)
{
    u8 which = obj.param[x];
    switch (obj.state[x]) {
    case 0:
        obj.speed_x_part[x] = rd(speeds_x_part + which);
        obj.speed_x[x] = rd(speeds_x + which);
        obj.speed_y_part[x] = rd(speeds_y_part + which);
        obj.speed_y[x] = rd(speeds_y + which);
        obj.state[x]++;
        return;
    case 1:
        object_moves(x);
        if (--obj.timer[x] == 0) obj.state[x]++;
        return;
    }
}
