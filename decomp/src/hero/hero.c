/* The hero, frame by frame, as far as Richter and Maria are alike: how they come into a stage or a room, the pad, what
 * hits them, falling out of the room, and what the ground and walls do to them while the screen moves.
 *
 * Only one of them is loaded, each with a copy of this code, and other banks call it through the entries at the start.
 * */
#include "hero.h"

/* tables: the tiles of a picture; the box of a picture, and the boxes; numbers of routines (states) */
enum { RICHTER_TILES = 0xBE8E, RICHTER_BOX_OF = 0xBF08, RICHTER_BOXES = 0xBF84, RICHTER_STATES = 0xA27E };
enum { MARIA_TILES = 0xC1A8, MARIA_BOX_OF = 0xC200, MARIA_BOXES = 0xC258, MARIA_STATES = 0xA2E3 };

bool (*hero_does)(void);                                     /* (the port's: view.h) */
void (*hero_did)(void);

enum { FULL_HEALTH = 0x5C, OWN_WEAPONS_END = 0x10, WATER_DROP = 0x9A, DROPS = 6 };
enum { LEAVES_HIT_DEAD = 4, LEAVES_FALLEN = 5 };             /* game.leaving */
/* layers.background: a room to go down in, where nothing crushes them */
enum { SHAFT = 0x18 };

/* ---- a frame ---- */

/* In a scene the pad is what the scene wants. */
static void scene_holds_pad(void)
{
    game.pad_before = game.pad;
    u8 pad = scripted_pad[HERO];
    game.pad = pad;
    game.pressed = pad;
}

static void box_of_picture(u16 box_of, u16 boxes)
{
    u16 box = boxes + (u8)(rd(box_of + obj.picture[HERO]) << 2);
    obj.box_x[HERO] = rd(box);
    obj.box_y[HERO] = rd(box + 1);
    obj.box_w[HERO] = rd(box + 2);
    obj.box_h[HERO] = rd(box + 3);
}

void richter_works(void)
{
    bool scripted = scripted_for[HERO] != 0;
    if (scripted) {
        scene_holds_pad();
        scripted = --scripted_for[HERO] != 0;
    }
    if (!scripted) {
        hero.in_scene = 0;
        richter_reads_pad();
    }
    game.pressed |= hero.kept_select | hero.kept_buttons;
    u8 picture = obj.picture[HERO];
    hero_on_no_flight();
    richter_crushed();
    richter_does_his_state();
    if (hero_did) hero_did();
    hero_may_go_out(0xB72D);
    hero_can_afford_crash(0xB84D);
    if (picture != obj.picture[HERO]) hero_pictures_load(RICHTER_TILES);
    box_of_picture(RICHTER_BOX_OF, RICHTER_BOXES);
}

void maria_works(void)
{
    if (scripted_for[HERO] == 0) {
        hero.in_scene = 0;
        maria_reads_pad();
    } else {
        scripted_for[HERO]--;
        scene_holds_pad();
    }
    game.pressed |= hero.kept_select | hero.kept_buttons;
    u8 picture = obj.picture[HERO];
    hero_on_no_flight();
    if (strike_wait[HERO] != 0) strike_wait[HERO]--;
    maria_follows_command();
    maria_crushed();
    maria_does_her_state();
    if (hero_did) hero_did();
    hero_may_go_out(0xBA54);
    hero_can_afford_crash(0xBD4A);
    if (picture != obj.picture[HERO]) hero_pictures_load(MARIA_TILES);
    box_of_picture(MARIA_BOX_OF, MARIA_BOXES);
}

/* The tiles of the picture they are in now: only those are in the video RAM. */
void hero_pictures_load(u16 tiles_of)
{
    tiles_put(rd(tiles_of + obj.picture[HERO]), 7);
}

/* Their colors: an animation (hero.h). */
void hero_colors_change(u8 to)
{
    colors_animate(to, 7);
}

/* ---- the entries for other banks, at fixed places ---- */

void hero_feet_entry(u16 feet)
{
    hero_feels_ground(feet);
}
void hero_pictures_entry(u16 tiles_of)
{
    hero_pictures_load(tiles_of);
}

void richter_weapons_entry(void)
{
    richter_weapons_work();
}
void richter_dies_entry(void)
{
    richter_dies();
}
void richter_death_entry(void)
{
    richter_death_goes_on();
}
void richter_weapons_clear_entry(void)
{
    call_regs(0xCE1D, (Regs){0});                            /* weapons_clear_but_whip */
}
void richter_act_start_entry(u8 act)
{
    hero_act_start(act, RICHTER_ACTS);
}
void richter_act_step_entry(void)
{
    hero_act_step(RICHTER_ACTS);
}

void maria_weapons_entry(void)
{
    maria_weapons_work();
}
void maria_dies_entry(void)
{
    maria_dies();
}
void maria_death_entry(void)
{
    maria_death_goes_on();
}
void maria_weapons_clear_entry(void)
{
    weapons_clear_but_turtle();
}
void maria_object_moves_entry(u8 x)
{
    object_moves_yx(x);
}

/* ---- coming in ---- */

/* 0 with nothing but 10 hearts, 1 the next stage, in good health, 2 another room, 3 the next stage as hurt as they are
 * */
void richter_arrives(void)
{
    /* 0 richter_starts_afresh, 1 richter_starts_healthy, 2 richter_starts_room, 3 richter_starts_stage */
    call_at(nth(0xA116, game.arrival));
}
void maria_arrives(void)
{
    call_at(nth(0xA131, game.arrival));                      /* the same */
}

static void start_with_nothing(void)
{
    game.subweapon = 0;
    game.hearts = 0x10;
}

static void start_stage(void)
{
    hero_ram_clear();
    hero_slot_clear();
    obj.side[HERO] = 1;
    obj.weapon[HERO] = 1;
    safe_for[HERO] = 1;
}

void richter_starts_afresh(void)
{
    start_with_nothing();
    richter_starts_healthy();
}
void richter_starts_healthy(void)
{
    game.health = FULL_HEALTH;
    richter_starts_stage();
}
void richter_starts_stage(void)
{
    start_stage();
    richter_starts_room();
}
void richter_starts_room(void)
{
    hero.subweapon_unloaded = 1;
    richter_stands_still();
    hero_pictures_load(RICHTER_TILES);
}

void maria_starts_afresh(void)
{
    start_with_nothing();
    maria_starts_healthy();
}
void maria_starts_healthy(void)
{
    game.health = FULL_HEALTH;
    maria_starts_stage();
}
void maria_starts_stage(void)
{
    start_stage();
    maria_starts_room();
}
void maria_starts_room(void)
{
    hero.subweapon_unloaded = 1;
    maria_stands_still();
    hero_pictures_load(MARIA_TILES);
}

/* Their work RAM and the pad's: a block transfer from two bytes that are 0. */
void hero_ram_clear(void)
{
    tai(0x4003, 0x3BC0, 0x40);
    tai(0x4003, 0x20C0, 0x19);
}

/* All of their slot but the place and the side they face. */
void hero_slot_clear(void)
{
    u8 x = obj.x[HERO], y = obj.y[HERO], left = obj.left[HERO];
    object_clear(HERO);
    obj.left[HERO] = left;
    obj.y[HERO] = y;
    obj.x[HERO] = x;
}

/* ---- hit, turned to stone, fallen out of the room; then what they are at ---- */

/* Down past the room's bottom: that is death, however healthy. */
static bool falls_out(u8 wait)
{
    if ((s8)obj.y_page[HERO] < 0 || (obj.y_page[HERO] != 1 && obj.y[HERO] < 0xFF)) return false;
    game.health = 0;
    hero.fell_out++;
    hero.fell_out_wait = wait;
    hero_stops_x();
    obj.state[HERO] = HURT;
    hero_death_sound();
    return true;
}

/* The game goes on after a while, when what they threw is gone too. */
static void has_fallen_out(bool maria)
{
    hero_stops_x();
    if (maria) set_y(HERO, 0x00FF);
    obj.picture[HERO] = 0;
    if (--hero.fell_out_wait != 0) return;
    for (int x = 1; x < OWN_WEAPONS_END; x++) {
        if (obj.kind[x] != 0) {
            if (maria) hero.fell_out_wait = 1;               /* (Richter's starts over: 256 frames more) */
            return;
        }
        object_clear(x);
    }
    game.leaving = LEAVES_FALLEN;
    hero.goes_out = 0;
    hero.fell_out = 0;
    hero_colors_change(COLORS_AS_USUAL);
}

/* After a hit nothing hurts them for a time; then their colors are the usual ones again, unless something else has
 * them. */
static void count_safe_time(void)
{
    if (safe_for[HERO] == 0) return;
    obj.hit_by[HERO] = 0;
    if (--safe_for[HERO] != 0 || (hero.petrified | hero.slowed | hero.slowed_rounds) != 0) return;
    hero_colors_change(COLORS_AS_USUAL);
}

/* True: that was the last of their health. */
static bool hit_is_deadly(void)
{
    u8 before = game.health;
    game.health = before - harm_taken[HERO];
    if (before >= harm_taken[HERO] && game.health != 0) return false;
    game.health = 0;
    if (hero.cannot_die != 1) return true;
    game.health++;
    return false;
}

/* A hit turns stone to stone: the colors, no more. */
static void stone_is_hit(void)
{
    hero_colors_change(COLORS_OF_STONE);
    obj.hit_by[HERO] = 0;
}

/* Eight presses of anything free them. True: not yet. */
static bool is_stone(void)
{
    if (hero.petrified == 0 || obj.state[HERO] == HURT) return false;
    if (hero.shaken == 0) {
        hero_colors_change(0);
        hero.shaken++;
    }
    if (game.pressed == 0 || ++hero.shaken != 8) return true;
    hero.petrified = 0;
    hero_colors_change(COLORS_AS_USUAL);
    return false;
}

/* Above the screen only the ways count, no buttons. */
static void no_buttons_above_screen(void)
{
    if (obj.y_page[HERO] != 0xFF) return;
    game.pad &= WAYS;
    game.pressed &= WAYS;
}

void richter_does_his_state(void)
{
    if (hero.fell_out != 0) {
        has_fallen_out(false);
        return;
    }
    if (falls_out(0x60)) return;
    hero_is_invisible(0xB792);
    count_safe_time();
    if ((obj.hit_by[HERO] & HIT_KIND) == HIT_ON_STAIRS && hero.on_stairs == 0) obj.hit_by[HERO] = 0;
    if (obj.hit_by[HERO] != 0) {
        if (hit_is_deadly()) {
            game.leaving = LEAVES_HIT_DEAD;
            hero.goes_out = 0;
            richter_says(SAYS_DEAD);
            return;
        }
        safe_for[HERO] = 0x30;
        if (hero.petrified == 0) {
            richter_hit_starts();
        } else {
            stone_is_hit();
        }
    }
    if (is_stone()) return;
    no_buttons_above_screen();
    if (hero_does && hero_does()) return;
    /* 0 richter_stands, 1 richter_walks, 2 richter_crouch_steps, 3, 11 and 12 richter_jump_steps, 4 richter_falling,
       5 and 6 richter_goes_up_stairs, 7 and 8 richter_goes_down_stairs, 9 richter_is_hurt, 10 richter_landing */
    call_at(nth(RICHTER_STATES, obj.state[HERO]));
}

/* While she calls for the bird or the cat, and in the turtle's shell, only what throws her far counts. */
static bool calls_animal(void) { return obj.act[HERO] == MARIA_CALLS || obj.act[HERO] == MARIA_CALLS_ON_STAIRS; }
static bool is_in_shell(void) { return !calls_animal() && obj.state[HERO] == IN_SHELL; }
static bool maria_ignores_hit(void)
{
    u8 kind = obj.hit_by[HERO] & HIT_KIND;
    return (kind == HIT_ON_STAIRS && hero.on_stairs == 0) || (kind < 3 && (calls_animal() || is_in_shell()));
}

/* True: she is dead. */
static bool maria_is_harmed(void)
{
    harm_taken[HERO] += harm_taken[HERO] >> 1;               /* half as much again as Richter */
    if (hit_is_deadly()) {
        if (obj.hit_by[HERO] & HIT_PETRIFIES) hero.petrified = 1;
        game.leaving = LEAVES_HIT_DEAD;
        hero.goes_out = 0;
        hero.on_stairs = 0;
        obj.side[HERO] = 0;
        play_sound(0x68);
        return true;
    }
    safe_for[HERO] = 0x30;
    if (hero.petrified == 0) {
        maria_hit_starts();
    } else {
        stone_is_hit();
    }
    return false;
}

void maria_does_her_state(void)
{
    if (hero.fell_out != 0) {
        has_fallen_out(true);
        return;
    }
    if (falls_out(0x40)) return;
    hero_is_invisible(0xBABB);
    count_safe_time();
    if (obj.hit_by[HERO] != 0 && maria_ignores_hit()) {
        obj.hit_by[HERO] = 0;                                /* (and stone she is not, this frame) */
    } else {
        if (obj.hit_by[HERO] != 0) {
            if (is_in_shell()) {
                maria_hit_starts();                          /* the shell takes the harm, but she is thrown */
            } else if (maria_is_harmed()) {
                return;
            }
        }
        if (is_stone()) return;
    }
    no_buttons_above_screen();
    /* 0 maria_stands, 1 maria_walks, 2 maria_crouch_steps, 3, 11 and 12 maria_jumping, 4 maria_falling, 5 and 6
       maria_up_stairs_steps, 7 and 8 maria_goes_down_stairs, 9 maria_is_hurt, 10 maria_landing, 13 maria_rolls,
       14 maria_falls_from_slide, 15 maria_slides, 16 maria_in_shell, 17 maria_sends_double */
    call_at(nth(MARIA_STATES, obj.state[HERO]));
}

/* What they were at when it hit is kept: how they take it depends on that (richter_is_hit, maria_is_hit). */
static void hit_starts(u16 safe_times)
{
    safe_for[HERO] = rd(safe_times + (obj.hit_by[HERO] & HIT_KIND));
    state_before[HERO] = obj.state[HERO];
    step_before[HERO] = obj.step[HERO];
    obj.state[HERO] = HURT;
    obj.step[HERO] = 0;
    hero_colors_change(COLORS_FLASH);
}
void richter_hit_starts(void)
{
    richter_forgets_buttons();
    hit_starts(0xA2DC);
}
void maria_hit_starts(void)
{
    maria_forgets_buttons();
    hit_starts(0xA35E);
}

void hero_death_sound(void)
{
    music_and_sounds_stop();
    play_sound(0x60);
}

/* ---- squeezed between what carries them and what is above ---- */

/* Is there no wall over the head, above the middle, the front and the back? How high the head is, the state tells. */
static bool room_above(u16 feet, u16 heads)
{
    for (int n = 0; n < 3; n++) {
        s8 side = hero_foot(n, feet, NULL, NULL);
        if (side != 0) side += side < 0 ? 1 : -1;            /* a pixel narrower */
        tmp[0] = side + obj.x[HERO];
        int head = obj.y[HERO] + (rd(heads + obj.state[HERO]) - 0x100);
        tmp[2] = head;
        tmp[3] = head >> 8;
        if (tmp[3] == 0 && (hero_probe() & WALL)) return false;
    }
    return true;
}
bool richter_room_above(void)
{
    return room_above(RICHTER_FEET, 0xA0FF);
}
bool maria_room_above(void)
{
    return room_above(MARIA_FEET, 0xA118);
}

static bool may_be_crushed(void)
{
    return layers.background != SHAFT && (game.hero_flags & ON_OBJECT) && (safe_for[HERO] | hero.on_stairs) == 0;
}
static void crush(void)
{
    obj.hit_by[HERO] = HIT_CRUSHED;
    harm_taken[HERO] = 0x10;
}
void richter_crushed(void)
{
    if (!may_be_crushed() || richter_room_above()) return;
    crush();
    obj.state[HERO] = STANDS;
}
void maria_crushed(void)
{
    if (!may_be_crushed() || maria_room_above()) return;
    crush();
    if (obj.state[HERO] == IN_SHELL) maria_shell_bursts();
    obj.state[HERO] = STANDS;
}

/* ---- asked while they and the camera move (walk.c) ---- */

/* Is a wall at their side, `left` 0 or 1? Not 0: yes, and tmp[0] tells how deep they are in it. An object counts as
 * one. (On stairs the answer is 1, with r_z for "no".) */
static u8 at_wall(u8 left, u16 places, u8 highest, bool *r_z)
{
    u16 heights = places + 2, height_pages = places + 8, flags = places + 14;
    u8 wall = 0;
    if (hero.on_stairs == 1) {
        if (r_z) *r_z = true;
        return 1;
    }
    if (game.hero_flags & rd(flags + left)) {
        tmp[0] = hero.pushed;
        if (r_z) *r_z = false;
        return WALL;
    }
    u8 side = rd(places + left);
    for (int n = highest; n < 6 && wall == 0; n++) {
        tmp[0] = obj.x[HERO] + side;
        tmp[1] = 0;
        int at = AT_Y(HERO) + (rd(heights + n) | rd(height_pages + n) << 8);
        tmp[2] = at;
        tmp[3] = at >> 8;
        if (tmp[3] == 0) wall = hero_probe() & WALL;
    }
    if (r_z) *r_z = wall == 0;
    return wall;
}

u8 richter_at_wall(u8 left, bool *r_z)
{
    u8 state = obj.state[HERO];
    return at_wall(left, 0xBB57, state == JUMPS || state == FALLS ? 5 : state == CROUCHES ? 3 : 0, r_z);
}
u8 maria_at_wall(u8 left, bool *r_z)
{
    u8 state = obj.state[HERO];
    bool only_feet = state == JUMPS || state == FALLS || state == ROLLS_OFF || state == SLIDES;
    return at_wall(left, 0xBE73, only_feet ? 5 : state == ROLLS ? 2 : 0, r_z);
}

/* Coming down: true, nothing is there to stand on; else they are put on top of it. */
static bool finds_no_ground(u16 feet, u8 highest)
{
    u8 foot;
    if (hero.on_stairs != 0) return true;
    hero_feels_ground(feet);
    if (!hero_finds_ground(&foot) || !hero_lands_there(foot, feet)) return true;
    add_y(HERO, -(s8)hero.sunk[foot]);
    if ((s8)obj.y_page[HERO] < 0) {
        set_y(HERO, highest);
        return false;
    }
    return (game.hero_flags & CARRIED_DOWN) != 0;
}
bool richter_finds_no_ground(void)
{
    return finds_no_ground(RICHTER_FEET, 2);
}
bool maria_finds_no_ground(void)
{
    return finds_no_ground(MARIA_FEET, 0);
}

/* Once all have moved: on an object, and on nothing else, they are put on top of it again. */
static bool only_object_below(u16 feet)
{
    hero_feels_ground(feet);
    for (int n = 0; n < 3; n++) {
        if (hero.ground[n] & (SLOPE | SOLID)) return false;
    }
    return game.hero_flags & ON_OBJECT;
}
void richter_stands_on_object(void)
{
    if (!only_object_below(RICHTER_FEET)) return;
    hero.sunk[0] = hero.sunk_in_object;
    richter_comes_up_by(0);
    hero.sunk_in_object = 0;
}
void maria_stands_on_object(void)
{
    if (hero.on_stairs != 0 || !only_object_below(MARIA_FEET)) return;
    hero.sunk[0] = hero.sunk_in_object;
    maria_comes_up_by(0);
    hero.sunk_in_object = 0;
}

/* ---- small things both use ---- */

void hero_stops(void)
{
    set_speed_y(HERO, 0);
    hero_stops_x();
}

/* A little up, so that the ground they leave isn't found again; the top of the level holds them. */
void hero_off_the_ground(void)
{
    add_y(HERO, -3);
    if (obj.y_page[HERO] == 0xFF) set_y(HERO, 0);
}

u8 hero_step_offset(void)
{
    return obj.step[HERO] << 1;
}

/* The ground at this foot is one to land on: 8 pixels above the soles nothing solid is (a slope may be). */
bool hero_lands_there(u8 foot, u16 feet)
{
    tmp[0] = hero_foot(foot, feet, NULL, NULL) + obj.x[HERO];
    int at = obj.y[HERO] + 0x0E;
    return (hero_probe_below(at, at >> 8) & (SLOPE | SOLID)) != SOLID;
}

/* What is 8 pixels below the soles? */
u8 hero_stairs_below(void)
{
    tmp[0] = obj.x[HERO];
    int at = obj.y[HERO] + 0x1E;
    return hero_probe_below(at, at >> 8);
}

/* In a jump or a fall: onto stairs that are at the feet now? With UP held, or if they are the firm kind. */
bool hero_catches_stairs(void)
{
    if (obj.y[HERO] < 0x10) return false;
    if (hero.ground[0] & FIRM_STAIRS) return true;
    return (hero.ground[0] & STAIRS) && (game.pad & UP);
}

/* On stairs at once, resting, up or down, right or left: state, picture and act from a table with four of each. */
void hero_stairs_state(u8 which, u16 table)
{
    obj.picture[HERO] = rd(table + 4 + which);
    obj.state[HERO] = rd(table + which);
    obj.act[HERO] = rd(table + 8 + which);
}

/* Drops of water that fly up around x; `later` is their timer. */
void hero_splash_drops(u8 later, u8 x)
{
    tmp[0] = later;
    for (int n = 0; n < DROPS; n++) {
        u8 drop;
        game.other = n;
        if (!free_slot_from_30(&drop, NULL)) return;
        obj.timer[drop] = tmp[0];
        object_make(WATER_DROP, x, drop);
        obj.v1[drop] = n;
    }
}

/* the original's way to answer a question: with the carry flag */
bool answers_yes(void)
{
    return true;
}
bool answers_no(void)
{
    return false;
}
