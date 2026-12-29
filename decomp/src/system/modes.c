/* What the game is doing: the logo, the title, a demo, the file menu, play and so on, each a mode. The interrupt runs
 * the one in game.mode once a frame. Most of a mode is a program from the disc in window 4; it counts game.phase up as
 * it goes on, and when it is through it sets game.step. The routines here see that, load what is next and change the
 * mode.
 *
 *   LOGO -> TITLE -> TITLE_LEAVES -> FILE_MENU -> (PROLOGUE) -> PLAY -> NEXT_AREA -> PLAY ...
 *           TITLE -> DEMO -> DEMO_ENDS -> LOGO             PLAY -> SCENE -> PLAY   PLAY -> GAME_OVER -> PLAY or LOGO */
#include "../scenes/file_menu.h"
#include "system.h"

enum { MODES = 0x510E, DEMO_STAGES = 0x51B2, SAVE_FILES = 0x53D4 };
enum { DEMOS = 5 };                                          /* game.next_demo: the prologue, then four stages */
enum { STAGE_2 = 4, STAGE_3_OTHER = 7, STAGE_4_OTHER = 9, LAST_STAGE = 0x10, SHIP = 0x8A };         /* game.stage */
enum { SECOND_AREA = 0x80, THIS_ONE = 0x40 };                /* its bits: where the boss is; this one, not the next */
enum { ENDED = 0x80 };                                       /* game.step: no lives, nobody at the pad, RUN */
enum { TIME_IS_UP = ENDED, NO_LIVES = ENDED, SKIPPED = ENDED };
enum { FILE_SHIP_SEEN = 0x7D25 };                            /* the scene after the ship: once is enough */
enum { REACHED = 3, CLEARED = 0x0D, CONTINUES = 1 };         /* progress, see progress.c */
enum { STOP_TUNE = 0xFE };
enum { FROM_THE_BOSS = 3 };                                  /* game.arrival */

#define has_file() (!(game.file & NO_FILE))
#define pressed_run() (pads_pressed[0] & PAD_RUN)

/* The routine starts with these in its registers. */
void mode_works(u8 y)
{
    /* 0 mode_logo, 1 mode_title_leaves, 2 mode_title, 3 mode_demo, 4 mode_file_menu, 5 mode_play, 6 mode_next_area,
     * 7 mode_game_over, 8 mode_demo_ends, 9 mode_scene, $A mode_prologue */
    game.ticks++;
    u8 twice = game.mode << 1;
    call_at_axyc(nth(MODES, game.mode), twice, twice, y, game.mode >> 7);
}

void mode_next(void)
{
    set_mode(game.mode + 1);
}

void set_mode(u8 mode)
{
    game.mode = mode;
    game.step = 0;
    game.phase = 0;
    game.leaving = 0;
}

/* The pictures and the program of a scene are one after the other. */
static void load_scene(u8 data)
{
    data_load(data);
    data_load(data + 1);
}
static void load_prologue(void)
{
    game.area = 0;
    screen_start_over();
    data_load(DATA_PROLOGUE);
    data_load(DATA_PROLOGUE + 1);
    data_load(DATA_PROLOGUE + 2);
    prologue_samples_load();
}

static void mark_stage(u8 as)
{
    u8 byte;
    u8 bit = progress_bit(&byte);
    progress[as + byte] |= bit;
}

/* ---- before the play ---- */

void mode_logo(void)
{
    call_at(PROGRAM_WORKS);
    if (game.step == 0) return;
    wait_for_blank();
    game.dark_for = 4;
    card_35(5);                              /* the background's map: 64 by 64 squares */
    title_starts();
}

void title_starts(void)
{
    enum { TITLE_AT_ONCE = 3 };
    game.stage = 0;
    game.hero_loaded = NOBODY;
    game.character = 0;
    bool skipped = game.step & SKIPPED;
    set_mode(TITLE);
    if (skipped) game.phase = TITLE_AT_ONCE;
}

/* The opening with the title at its end. Whoever waits there sees the prologue, and the next times a demo. */
void mode_title(void)
{
    call_at(TITLE_WORKS);
    if (game.step == 0) {
        call_at_a(TITLE_FIGURES_WORK, 0);
        return;
    }
    if (!(game.step & TIME_IS_UP)) {
        set_mode(TITLE_LEAVES);
        return;
    }
    if (game.next_demo == 0) {
        game.next_demo++;
        load_prologue();
    } else {
        play_begins_anew();
        game.character = 0;
        data_load(DATA_PLAY);
        game.stage = rd(DEMO_STAGES + game.next_demo - 1);
        stage_goes_on();
        if (++game.next_demo == DEMOS) game.next_demo = 0;
        game.demo++;
    }
    mode_next();
}

void mode_title_leaves(u8 a, bool c)
{
    call_at_ac(TITLE_LEAVES_WORKS, a, c);
    if (game.step == 0) return;
    game.substep = 0;
    set_mode(FILE_MENU);
}

/* Until it is over or somebody presses RUN. */
void mode_demo(void)
{
    if (!pressed_run()) {
        call_at(PROGRAM_WORKS);
        if (game.step == 0) return;
    }
    game.demo = 0;
    play_sound(STOP_TUNE);
    card_15(0x0C);                           /* the music fades */
    game.countdown = 64;
    screen_start_over();
    set_mode(DEMO_ENDS);
}

/* In the dark, while the music fades. The tactics from the file menu are demos too: back there. */
void mode_demo_ends(void)
{
    if (--game.countdown != 0) return;
    sounds_stop_now();
    if (!(game.wants & WANTS_TACTIC)) {
        back_to_logo();
        return;
    }
    game.wants &= ~WANTS_TACTIC;
    back_to_logo();
    game.character = 0;
    game.substep = 0;
    set_mode(FILE_MENU);
}

void back_to_logo(void)
{
    game.area = NO_AREA;
    game.hero_loaded = NOBODY;
    game.stage = 0;
    data_load(DATA_MENUS);
    data_load(DATA_MENU_PICTURES);
    samples_load(SAMPLES_MENUS);
    set_mode(LOGO);
}

void mode_file_menu(u8 a, u8 x)
{
    call_at_ax(FILE_MENU_WORKS, a, x);
    if (game.step == 0) return;
    if (game.wants & WANTS_PROLOGUE) {
        game.wants &= ~WANTS_PROLOGUE;
        load_prologue();
        set_mode(PROLOGUE);
    } else if (game.wants & WANTS_TACTIC) {
        play_begins_anew();
        data_load(DATA_PLAY);
        stage_goes_on();
        game.demo++;
        set_mode(DEMO);
    } else {
        data_load(DATA_PLAY);
        play_starts();
    }
}

void play_starts(void)
{
    stage_goes_on();
    play_begins_anew();
    mode_next();
}

void mode_prologue(void)
{
    call_at(PROGRAM_WORKS);
    if (game.step == 0) return;
    game.demo = 0;
    screen_start_over();
    data_load(DATA_PLAY);
    stage_goes_on();
    play_begins_anew();
    set_mode(PLAY);
}

/* ---- the play ---- */

static void stage_from_start(void)
{
    u8 stage = game.stage & SECOND_AREA ? game.stage_asked & 0x7F : game.stage;
    game.stage = THIS_ONE | stage;
    if (game.stage == (THIS_ONE | 3)) game.stage = THIS_ONE | 2;       /* there is no Stage 1' */
}

/* Behind the ship's boss there is a scene before the next stage, unless this file has seen it. */
static void area_is_over(void)
{
    if (game.stage == SHIP) {
        mark_stage(CLEARED);
        screen_start_over();
        sounds_stop_now();
        bool seen = false;
        if (has_file()) {
            save_progress();
            seen = rd(FILE_SHIP_SEEN + rd(SAVE_FILES + game.file)) != 0;
        }
        if (!seen) {
            game.hero_loaded = NOBODY;
            load_scene(DATA_CAPTIVE);
            set_mode(SCENE);
            return;
        }
    }
    mode_next();
}

/* A captive has been freed: the scene, and then the play goes on. */
static void load_rescue(void)
{
    screen_start_over();
    game.area = NO_AREA;
    game.hero_loaded = NOBODY;
    switch (game.stage) {
    case STAGE_2: load_scene(DATA_MARIA_RESCUED); break;
    case STAGE_3_OTHER: load_scene(DATA_TERA_RESCUED); break;
    case STAGE_4_OTHER: load_scene(DATA_IRIS_RESCUED); break;
    default: load_scene(DATA_ANNETTE_RESCUED); break;
    }
}

/* GAME OVER's PLAYER CHANGE without the GAME OVER: the score and the lives stay. */
static void player_changes(void)
{
    plays_now(player_asked);
    player_asked = NO_PLAYER;
    stage_from_start();
    stage_goes_on();
    driver.paused = 0;
    set_mode(PLAY);
}

void mode_play(void)
{
    if (player_asked != NO_PLAYER) {
        player_changes();
        return;
    }
    call_at(PROGRAM_WORKS);
    if (game.step & NO_LIVES) {
        set_mode(GAME_OVER);
    } else if (game.step != 0) {
        area_is_over();
    } else if (game.wants & WANTS_LAST_ROOMS) {
        game.wants &= ~WANTS_LAST_ROOMS;                 /* Stage 6: more of it comes from the disc on the way */
        samples_load(SAMPLES_LAST_ROOMS + game.character);
        data_load(DATA_LAST_ROOMS);
    } else if (game.wants & WANTS_RESCUE) {
        game.wants &= ~WANTS_RESCUE;
        load_rescue();
        set_mode(SCENE);
    } else if (game.wants & WANTS_ENDING) {
        game.wants &= ~WANTS_ENDING;
        mark_stage(CLEARED);
        if (has_file()) save_progress_and_gold();
        load_scene(DATA_ENDINGS + game.character * 2);
        set_mode(SCENE);
    }
}

/* Back to where the play was: the room behind the captive's. After the ending there is nothing to go back to. */
void mode_scene(void)
{
    call_at(PROGRAM_WORKS);
    if (game.step == 0) return;
    screen_start_over();
    data_load(DATA_PLAY);
    switch (game.stage) {
    case LAST_STAGE:
        back_to_logo();
        return;
    case SHIP:
        if (has_file()) {
            backup_read();
            wr(FILE_SHIP_SEEN + rd(SAVE_FILES + game.file), 1);
            backup_write();
        }
        next_area_starts();
        return;
    }
    stage_load();
    game.health_shown = 0;
    game.hearts_shown = 5;
    game.arrival = FROM_THE_BOSS;
    game.flags = 1;
    game.room = game.room_after;
    set_mode(PLAY);
}

void mode_next_area(void)
{
    mark_stage(CLEARED);
    next_area_starts();
}

/* The next stage is marked, and the file saved, before the hero has taken a step in it. */
void next_area_starts(void)
{
    stage_goes_on();
    if (game.stage == 0) {
        set_mode(LOGO);
        return;
    }
    mark_stage(REACHED);
    if (has_file()) save_progress();
    set_mode(PLAY);
}

/* It counts, whatever the player chooses then: on from the stage's start, the end, or the same with the other hero. */
void mode_game_over(u8 y)
{
    enum { GOES_ON, SAVE_AND_END, PLAYER_CHANGE };           /* game.choice */
    set_window(4, SOUND);                                    /* it is in the same bank */
    game_over_works(y);
    if (game.step == 0) return;
    u8 count = progress[CONTINUES];
    progress[CONTINUES] = bcd_add(count, 1, 0);
    if (bcd_add_carry(count, 1, 0)) progress[CONTINUES + 1]++;
    if (progress[CONTINUES + 1] == 10) {
        progress[CONTINUES] = 0x99;
        progress[CONTINUES + 1] = 9;
    }
    if (has_file()) save_progress_and_gold();
    if (game.choice == SAVE_AND_END) {
        screen_start_over();
        back_to_logo();
        return;
    }
    if (game.choice != GOES_ON) game.character ^= 1;
    stage_from_start();
    play_begins_anew();
    set_mode(FILE_MENU);
    play_starts();
}
