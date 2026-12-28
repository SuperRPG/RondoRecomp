/* Play, frame by frame. Each area of the game (a stage, or its second half, where the boss is) has a program of its
 * own for it, but the code in it is the same everywhere: only the tables are the area's. So the entries below are
 * many, and do one of four things: an area starts, a demo starts, a frame of play, the background moves.
 *
 * A frame: the hero, the camera, the background, the weapons, all other objects, who has hit whom, the status bar.
 * Then, if something has ended play here (game.leaving), what comes next: another room (room_change.c), another part
 * or stage (way_on.c), the hero's death (dying.c) or the count of the hearts (stage_clear.c). */
#include "rooms.h"
#include "status_bar.h"

/* what an area's program has at the same address everywhere, besides what is in rooms.h */
enum { DEMO_STARTS = 0x80CB, STAGE_TITLE_SET_UP = 0x8F98 };
enum { HERO_WORKS = 0xA000, HERO_STANDS_ON_OBJECT = 0xA027 };        /* and the hero's */
/* game.stage: two for each stage, bit 7 for the second area */
enum { STAGE_6 = 0x0C, DRACULA = 0x10, SECOND_AREA = 0x80, STAGE_0_SECOND_AREA = 0x80 };
enum { BOSS_AREA_TUNE = 0x5A, BOSS_TUNE = 0x5B };            /* of the sound chip */

void play_works(void)
{
    /* 0 play_starts_..., 1 play_runs, 2 room_change_works, 3 way_on_works, 4 dying_works, 5 title_over_play,
     * 6 stage_clear_works */
    call_at(nth(0x801F, game.phase));
}

/* ---- banks ---- */

/* The windows from $A000 on: the hero and the weapons, */
void bank_in_actors(void)
{
    enum { ACTORS = 5 };
    set_window(5, ACTORS);
    set_window(6, ACTORS + 1);
}
/* or the level. */
void bank_in_level(void)
{
    enum { LEVEL = 7 };
    set_window(5, LEVEL);
}

void play_hero_works(void)
{
    bank_in_actors();
    call_at(HERO_WORKS);
}

void play_weapons_work(void)
{
    bank_in_actors();
    call_at(HERO_WEAPONS_WORK);
}

/* ---- the background. The code for it is there three times ---- */

void play_background_moves(void)
{
    bank_in_level();
    background_moves();
}
void play_background_moves_s6(void)
{
    bank_in_level();
    background_s6_moves();
}
void play_background_moves_s5_end(void)
{
    bank_in_level();
    background_s5_end_moves();
}

void play_layers_stop(void)
{
    bank_in_level();
    layers_stand_still();
}
void play_layers_stop_s5_end(u8 x)
{
    bank_in_level();
    layers_stand_still();
}

/* ---- an area starts, also after a death ---- */

/* The disc's music plays in most places. The areas with a boss have the sound chip's instead, and so has stage 6, which
 * is bosses only; at Dracula's it is the bosses' tune at once. */
static void start_area(u16 first_rooms)
{
    screen_start_over();
    call_at(PART_PICTURES_LOAD);
    call_at(LEVEL_GRID_FILL);
    room_draws_on_black();
    bank_in_actors();
    call_at(HERO_ARRIVES);
    call_at(STATUS_SET_UP);
    call_at(STAGE_TITLE_SET_UP);
    call_at(ROOM_OBJECTS_START);
    game.holds = 0;
    game.cannot_pause = 0;
    game.phase++;
    game.room_before = rd(first_rooms + game.part);          /* where one starts over after a death */
    call_at(DEMO_STARTS);

    if (!(game.flags & TITLE_WAS_SHOWN)) {
        if (game.stage == DRACULA) chip_tune_of_dracula();
        else if (game.stage == STAGE_6) chip_tune_of_stage_6(game.stage);
        game.phase = PLAY_SHOWS_TITLE;
        obj.v1[HERO]--;                                      /* the hero waits, and nobody can move them */
        hero.in_scene = 1;
        return;
    }
    if (game.stage & SECOND_AREA) chip_tune_of_boss_area(game.stage);
    else if (game.stage == STAGE_6) chip_tune_of_stage_6(game.stage);
    else if (game.stage == DRACULA) chip_tune_of_dracula();
    else music_play_again();
}
void play_starts_s0(void)
{
    start_area(0x9B90);
}
void play_starts_s1(void)
{
    start_area(0x9C20);
}
void play_starts_s1_end(void)
{
    start_area(0x9E77);
}
void play_starts_s2(void)
{
    start_area(0x9CD6);
}
void play_starts_s2_end(void)
{
    start_area(0x9E64);
}
void play_starts_s2x(void)
{
    start_area(0x9CD1);
}
void play_starts_s2x_end(void)
{
    start_area(0x9EAB);
}
void play_starts_s3(void)
{
    start_area(0x9CAC);
}
void play_starts_s3_end(void)
{
    start_area(0x9E76);
}
void play_starts_s3x(void)
{
    start_area(0x9CC4);
}
void play_starts_s3x_end(void)
{
    start_area(0x9E79);
}
void play_starts_s4(void)
{
    start_area(0x9CE7);
}
void play_starts_s4_end(void)
{
    start_area(0x9EA7);
}
void play_starts_s4x(void)
{
    start_area(0x9DF6);
}
void play_starts_s4x_end(void)
{
    start_area(0x9F1C);
}
void play_starts_s5(void)
{
    start_area(0x9C75);
}
void play_starts_s5_end(void)
{
    start_area(0x9F06);
}
void play_starts_s5x(void)
{
    start_area(0x9C77);
}
void play_starts_s6(void)
{
    start_area(0x9F35);
}
void play_starts_s7(void)
{
    start_area(0x9CA5);
}
void play_starts_s7_end(void)
{
    start_area(0x9F42);
}
void play_starts_dracula(void)
{
    start_area(0x9EA3);
}

void chip_tune_of_dracula(void)
{
    game.flags |= CHIP_PLAYS;
    sounds_stop();
    chip_tune_starts(BOSS_TUNE);
}

void chip_tune_of_stage_6(u8 stage)
{
    game.flags |= CHIP_PLAYS;
    chip_tune_of_boss_area(stage);
}

void chip_tune_of_boss_area(u8 stage)
{
    if (stage == STAGE_0_SECOND_AREA) return;
    sounds_stop();
    chip_tune_starts(BOSS_AREA_TUNE);
}

void chip_tune_starts(u8 tune)
{
    game.chip_tune = tune;
    play_sound(tune);
}

/* ---- a demo: play with a recorded pad. All that is random has to come out as it did then ---- */

/* `recording`: pairs of how many frames and which buttons, 0 at the end. Every area has an address for one, but only
 * four of the stages are ever shown (mode_demo). */
static void start_demo(u16 recording)
{
    if (game.demo == 0) return;
    game.seed[0] = 0;
    game.seed[1] = 0;
    game.seed[2] = 0;
    game.random = 0;
    game.frame = 0;
    game.ticks = 0;
    game.demo_buttons = 0;
    game.demo_frames = 0;
    SET16(script[0], recording);
}
void demo_starts_s0(void)
{
    start_demo(0xC20D);
}
void demo_starts_s1(void)
{
    start_demo(0xCE66);
}
void demo_starts_s1_end(void)
{
    start_demo(0xBE15);
}
void demo_starts_s2(void)
{
    start_demo(0xDC50);
}
void demo_starts_s2_end(void)
{
    start_demo(0xC3AA);
}
void demo_starts_s2x(void)
{
    start_demo(0xDB8F);
}
void demo_starts_s2x_end(void)
{
    start_demo(0xC274);
}
void demo_starts_s3(void)
{
    start_demo(0xDDD7);
}
void demo_starts_s3_end(void)
{
    start_demo(0xD46F);
}
void demo_starts_s3x(void)
{
    start_demo(0xDA06);
}
void demo_starts_s3x_end(void)
{
    start_demo(0xC31A);
}
void demo_starts_s4(void)
{
    start_demo(0xD937);
}
void demo_starts_s4_end(void)
{
    start_demo(0xC15C);
}
void demo_starts_s4x(void)
{
    start_demo(0xB389);
}
void demo_starts_s4x_end(void)
{
    start_demo(0xB1F3);
}
void demo_starts_s5(void)
{
    start_demo(0xD556);
}
void demo_starts_s5_end(void)
{
    start_demo(0xC58C);
}
void demo_starts_s5x(void)
{
    start_demo(0xDB63);
}
void demo_starts_s6(void)
{
    start_demo(0xD25A);
}
void demo_starts_s6_end(void)
{
    start_demo(0xC64B);
}
void demo_starts_s7(void)
{
    start_demo(0xD916);
}
void demo_starts_s7_end(void)
{
    start_demo(0xBF26);
}
void demo_starts_dracula(void)
{
    start_demo(0xC373);
}

/* In place of the player's hands. */
void demo_holds_pad(void)
{
    enum { RECORDINGS = 8 };
    if (game.demo == 0) return;
    set_window(5, RECORDINGS);
    set_window(6, RECORDINGS + 1);
    u16 now = PTR(script[0]);
    if (game.demo_frames == 0) {
        u8 frames = rd(now);
        if (frames == 0) {
            game.step++;                                     /* over */
            return;
        }
        game.demo_frames = frames;
    }
    pads_held[0] = rd(now + 1);
    pads_pressed[0] = pads_held[0] & ~game.demo_buttons;
    game.demo_buttons = pads_held[0];
    if (--game.demo_frames == 0) SET16(script[0], now + 2);
}

/* ---- a frame ---- */

/* A hit can slow the hero down for a while (HIT_SLOWS in hero.h): then they, the camera and the weapons work every
 * other frame only. */
static void play_frame(u16 weapon_hits)
{
    demo_holds_pad();
    play_music_stops_or_returns();
    play_can_pause();
    if (game.holds & PAUSED) {
        status_turns_if_due();
        return;
    }
    game.frame++;

    bool rests = false, leaves = false;
    if (hero.slowed != 0 || hero.slowed_rounds != 0) {
        if (--hero.slowed == 0 && --hero.slowed_rounds == 0) colors_animate(9, 7);
        layers.speed_x[0] = 0;
        layers.speed_x_part[0] = 0;
        layers.speed_y[0] = 0;
        layers.speed_y_part[0] = 0;
        rests = hero.slowed & 1;
    }
    if (!rests) {
        play_hero_works();
        leaves = game.leaving != 0;
        if (!leaves) hero_and_camera_move();
    }
    if (!leaves) {
        if (game.flags & VIEW_CENTERS) {
            view_centers_on_hero();
        } else {
            call_at(PLAY_BACKGROUND_MOVES);
            if (!(hero.slowed & 1)) play_weapons_work();
        }
        room_objects_work();
        weapons_hit_objects(weapon_hits);
        call_at(STATUS_WORKS);
        bank_in_actors();
        call_at(HERO_STANDS_ON_OBJECT);
    }

    /* 0 and 1 does_nothing, 2 play_leaves_room, 3 play_leaves_part, 4 play_hero_has_died, 5 play_hero_has_fallen,
     * 6 play_stage_is_clear */
    u8 why = game.leaving;
    game.leaving = 0;
    call_at_x(nth(0x822D, why), why << 1);
}
void play_runs(void)
{
    play_frame(0x9525);
}
void play_runs_end(void)
{
    play_frame(0x9837);
}

/* The disc's music goes while the stopwatch or an item crash holds everything, and then it comes back; the drive goes
 * on all the while, only the sound is faded out. */
void play_music_stops_or_returns(void)
{
    enum { STOP = 1, RETURN = 2, FADE_OUT = 0x0C, FADE_IN = 0 };
    if (game.music_pauses == 0) return;
    if (game.music_pauses == STOP) {
        game.music_pauses = 0;
        game.cannot_pause = 1;
        if (!(game.flags & (CHIP_PLAYS | MUSIC_IS_OVER))) card_15(FADE_OUT);
        return;
    }
    game.music_pauses -= RETURN;
    game.cannot_pause = 0;
    if (game.flags & MUSIC_IS_OVER) return;
    if (game.flags & CHIP_PLAYS) play_sound(game.chip_tune);
    else card_15(FADE_IN);
}

void play_can_pause(void)
{
    if (game.cannot_pause == 1 || !(pads_pressed[0] & PAD_RUN)) return;
    if (game.dark_for != 0 || game.holds & PANEL_TURNS) return;
    status_pause_key();
}

/* ---- what ends play here ---- */

static void leave(u8 phase, u8 substep, u8 x)
{
    game.phase = phase;
    game.substep = substep;
    game.hero_is_down = 0;
    call_at_x(PLAY_LAYERS_STOP, x);
}

static void forget_kept_pad(void)
{
    hero.kept_select = 0;
    hero.kept_buttons = 0;
}

static void end_stopwatch(void)
{
    if (game.slowed == 0) return;
    game.slowed = 0;
    game.music_pauses = 2;
    play_music_stops_or_returns();
}

void play_leaves_room(u8 x)
{
    leave(PLAY_CHANGES_ROOM, 0, x);
    forget_kept_pad();
    game.walk_step = 0;
    end_stopwatch();
}

/* By a door, by the drawbridge (no exit), or at once. All enemies die, if it is a door. */
void play_leaves_part(u8 x)
{
    enum { DOOR = 1, DRAWBRIDGE, DOOR_OUT, AT_ONCE };        /* game.way_on: see way_on_works */
    enum { FIRST_OUT = 3, LAST_OUT = 6, PART_A = 0x0B, PART_B = 0x0C, ROOMS = 0x0F, ENEMIES_DIE = 1 };
    u8 exit = game.exit;
    if (exit == 0) {
        game.way_on = DRAWBRIDGE;
    } else if (exit & 0x80) {
        game.way_on = AT_ONCE;
    } else {
        bool out = exit >= FIRST_OUT && exit <= LAST_OUT || exit == PART_A || exit == PART_B || exit >= ROOMS;
        game.way_on = out ? DOOR_OUT : DOOR;
        game.wiped_out = ENEMIES_DIE;
        x = 1;
    }
    game.phase = PLAY_GOES_ON;
    game.way_step = 0;
    call_at_x(PLAY_LAYERS_STOP, x);
    forget_kept_pad();
    game.slowed = 0;
}

void play_hero_has_died(u8 x)
{
    leave(PLAY_HERO_DIES, 0, x);
}

/* Out of the picture, into a pit: there is nothing to see of the death itself. */
void play_hero_has_fallen(u8 x)
{
    enum { DYING_OUT_OF_ROOM = 5 };
    leave(PLAY_HERO_DIES, DYING_OUT_OF_ROOM, x);
}

/* The orb was taken. */
void play_stage_is_clear(u8 x)
{
    leave(PLAY_STAGE_CLEAR, 0, x);
    forget_kept_pad();
    game.walk_step = 0;
    hero_is_led(0x40, 0);
    end_stopwatch();
}
