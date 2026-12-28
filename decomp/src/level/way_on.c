/* On to the next part of a stage, or out of it. A part is a row of rooms with pictures and colors of its own. Mostly
 * there is a big door between two of them: the enemies are gone, the view moves until the hero stands beside the
 * door, it opens (door.c), they walk through, and the view goes on until the new part fills the screen, with the hero
 * at its other side. Stage 2 begins with a drawbridge instead. Other doors lead out of the picture: to a room, or to
 * another area.
 *
 * game.exit says which door, from 1: the odd ones are on the right, the even ones on the left; bit 7 means that the
 * door has opened, and later that it has shut. */
#include "rooms.h"
#include "backgrounds.h"

enum { DOOR_IS_DONE = 0x80 };                                /* in game.exit */
/* game.exit: the first of such exits */
enum { TO_BOSS = 7, TO_BOSS_WITH_OBJECTS = 9, TO_PART_RIGHT = 0x0B, TO_PART_LEFT, TO_ROOM = 0x0F };
/* pairs, for a door on the right and one on the left: how fast the view goes, how much the hero moves on the screen
 * against it, where they stop for the door, where when they are through, the pad that takes them there, where they
 * are out of sight */
enum {
    VIEW_SPEED = 0x843C, HERO_BACK = 0x843E, AT_DOOR = 0x8440, BEHIND_DOOR = 0x8442, THROUGH_PAD = 0x8444,
    OUT_OF_SIGHT = 0x8446
};
/* game.way_on */
enum { AT_ONCE = 0 };

static u8 side(void)
{
    return (u8)(game.exit - 1) & 1;
}

static void objects_work_with_background(void)
{
    call_at(PLAY_BACKGROUND_MOVES);
    room_objects_work();
}

void way_on_works(void)
{
    /* 0 part_starts_at_once, 1 way_through_door, 2 way_over_drawbridge, 3 way_out_by_door, 4 way_out_at_once */
    game.frame++;
    call_at(nth(0x8409, game.way_on));
}

/* ---- at once ---- */

void part_starts_at_once(void)
{
    screen_clear();
    call_at(PART_PICTURES_LOAD);
    call_at(LEVEL_GRID_FILL);
    room_draws_on_black();
    call_at(STATUS_SET_UP);
    game.arrival = ARRIVES_IN_PART;
    bank_in_actors();
    call_at(HERO_ARRIVES);
    call_at(ROOM_OBJECTS_START);
    game.cannot_pause = 0;
    game.holds = 0;
    game.phase = PLAY_RUNS;
    game.room_before = game.room;
}

/* The next part starts at once now; until then the hero is out of the picture. */
void way_next_part_follows(void)
{
    game.dark_for = 2;
    hero_is_led(0, 0);
    game.wiped_out = 0;
    call_at(PART_COMES_NEXT);
    game.way_on = AT_ONCE;
    obj.picture[HERO] = 0;
}

void part_comes_next(u16 first_rooms)
{
    game.part++;
    game.room = rd(first_rooms + game.part);
}

/* ---- through a door into the next part ---- */

void hero_stands_still(void)
{
    bank_in_actors();
    obj.picture[HERO] = rd(0x8456 + game.character);
    call_at(HERO_PICTURE_LOADS);
}

void way_through_door(void)
{
    call_at(ROOM_LIST_WORKS);
    call_at(STATUS_WORKS);
    /* 0 way_until_alone, 1 way_camera_to_door, 2 way_until_door_opens, 3 way_hero_through_door,
     * 4 way_scrolls_into_part */
    call_at(nth(0x8465, game.way_step));
}

/* Until nothing is left in the slots 1 to $50 but what has bit 7 in its kind. */
void way_until_alone(void)
{
    hero_stands_still();
    play_weapons_work();
    objects_work_with_background();
    for (int slot = 0x50; slot > 0; slot--) {
        if (obj.kind[slot] != 0 && obj.kind[slot] < 0x80) return;
    }
    game.wiped_out = 0;
    game.way_step++;
}

void way_camera_to_door(void)
{
    layers.speed_x[0] = rd(VIEW_SPEED + side());
    layers.speed_x_part[0] = 0;
    layers.x_part[0] = 0;
    obj.x[HERO] += rd(HERO_BACK + side());
    objects_work_with_background();
    if (obj.x[HERO] != rd(AT_DOOR + side())) return;
    call_at(PLAY_LAYERS_STOP);
    layers.speed_x[0] = 0;
    game.way_step++;
}

void way_until_door_opens(void)
{
    room_objects_work();
    if (game.exit & DOOR_IS_DONE) game.way_step++;
}

void way_hero_through_door(void)
{
    room_objects_work();
    hero_is_led(0xE0, rd(THROUGH_PAD + side()));
    play_hero_works();
    obj.x[HERO] -= rd(HERO_BACK + side());
    if (obj.x[HERO] != rd(BEHIND_DOOR + side())) return;
    game.exit &= ~DOOR_IS_DONE;
    hero_is_led(0, 0);
    game.arrival = ARRIVES_IN_PART;
    call_at(HERO_ARRIVES);
    hero_stands_still();
    game.way_step++;
}

/* To a boss: another tune, and in Stage 6 the boss's own code. */
static void boss_room_comes(void)
{
    enum { STAGE_1_OTHER_END = 0x83, STAGE_4_OTHER_END = 0x89, STAGE_6 = 0x0C, STAGE_6_END = 0x8C, STAGE_7_END = 0x8E };
    enum { LAST_BOSS_OF_SIX = 4, BOSS_TUNE = 0x5B, BOSS_CODE = 0x1C };
    game.room++;
    switch (game.stage) {
    case STAGE_7_END:
        return;
    case STAGE_6:
        if (game.stage_flag != LAST_BOSS_OF_SIX) samples_load(BOSS_CODE + game.character);
        break;
    case STAGE_1_OTHER_END:
    case STAGE_4_OTHER_END:
    case STAGE_6_END:
        break;
    default:
        game.flags |= MUSIC_IS_OVER;
        play_sound(CHIP_MUSIC_FADES);
        return;
    }
    game.chip_tune = BOSS_TUNE;
    play_sound(BOSS_TUNE);
}

/* Reads the room's record, for the background's first place; the hero and game.flags stay. */
static void read_record_only(void)
{
    u8 flags = game.flags;
    call_at(ROOM_RECORD_READ);
    game.flags = flags;
}

/* Behind the door the view goes on to the next whole screen. What is there has been drawn on the way, from the
 * level's grid; now the part's own pictures and colors come, and its first room starts. The harbor and the burning
 * street are drawn anew, with all their bands; where the screen is a room as a whole, `draws_level` draws what lies
 * to its right. */
static void scrolls_into_part(void (*draws_level)(void))
{
    enum { HARBOR_BANDS = 0x0E, BURNING_STREET = 0x0F };     /* game.raster */
    layers.speed_x[0] = rd(VIEW_SPEED + side());
    layers.speed_x_part[0] = 0;
    obj.x[HERO] += rd(HERO_BACK + side());
    objects_work_with_background();
    if (layers.x[0] != 0) return;

    if (game.exit >= TO_BOSS) {
        boss_room_comes();
    } else {
        call_at(PART_COMES_NEXT);
        game.room_before = game.room;
    }
    game.flags |= PLACES_STAY;
    if (game.exit < TO_BOSS) call_at(PART_PICTURES_LOAD);
    call_at(LEVEL_GRID_FILL);
    layers_clear();
    read_record_only();
    if (game.raster == HARBOR_BANDS || game.raster == BURNING_STREET) {
        room_draws();
    } else if (layers.background == BOSS_ROOM || layers.background == SKY_ALONE) {
        bank_in_level();
        draws_level();
        call_at(ROOM_RECORD_READ);
    }
    game.flags &= ~PLACES_STAY;
    if (game.exit < TO_BOSS || game.exit >= TO_BOSS_WITH_OBJECTS) call_at(ROOM_OBJECTS_START);
    game.exit = 0;
    game.holds = 0;
    game.phase = PLAY_RUNS;
}

void way_scrolls_into_part(void)
{
    scrolls_into_part(room_draws_level);
}

void way_scrolls_into_part_s6(void)
{
    scrolls_into_part(room_draws_level_s6);
}

void way_scrolls_into_part_s5_end(void)
{
    scrolls_into_part(room_draws_level_s5_end);
}

/* ---- the drawbridge, at the end of Stage 2's first part ---- */

void way_over_drawbridge(void)
{
    call_at(STATUS_WORKS);
    play_music_stops_or_returns();
    /* 0 way_camera_to_drawbridge, 1 way_until_bridge_is_down, 2 way_hero_over_bridge */
    call_at(nth(0x85E8, game.way_step));
}

void way_camera_to_drawbridge(void)
{
    enum { CASTLE = 7, SOUND_BRIDGE = 0x8C };                /* the screen of the level with the castle's gate */
    hero_stands_still();
    play_weapons_work();
    layers.speed_x[0] = 1;
    layers.speed_x_part[0] = 0;
    obj.x[HERO]--;
    objects_work_with_background();
    if (layers.x_high[0] != CASTLE) return;
    call_at(PLAY_LAYERS_STOP);
    layers.speed_x[0] = 0;
    layers.speed_x_part[2] = 0;
    play_sound(SOUND_BRIDGE);
    game.way_step++;
}

void way_until_bridge_is_down(void)
{
    enum { BRIDGE = 0x22, IS_DOWN = 4 };                     /* its slot, and a state */
    play_weapons_work();
    room_objects_work();
    if (obj.state[BRIDGE] != IS_DOWN || obj.v4[BRIDGE] != 0) return;
    obj.v2[HERO] = PAD_RIGHT;
    game.way_step++;
}

void way_hero_over_bridge(void)
{
    obj.v1[HERO] = 0xB8;
    play_hero_works();
    hero_and_camera_move();
    call_at(HERO_WEAPONS_WORK);
    objects_work_with_background();
    if (obj.x[HERO] == 0xF0) way_next_part_follows();
}

/* ---- out of the picture ---- */

void way_out_by_door(void)
{
    call_at(ROOM_LIST_WORKS);
    call_at(STATUS_WORKS);
    /* 0 way_until_alone, 1 way_out_view_stops, 2 way_until_door_opens, 3 way_out_leaves_door, 4 way_hero_walks_out */
    call_at_x(nth(0x8682, game.way_step), game.way_step << 1);
}

void way_out_view_stops(u8 x)
{
    call_at_x(PLAY_LAYERS_STOP, x);
    room_objects_work();
    game.way_step++;
}

void way_out_leaves_door(void)
{
    room_objects_work();
    game.exit &= ~DOOR_IS_DONE;
    game.way_step++;
}

/* Then comes another room of the part, another part, or another area. */
void way_hero_walks_out(void)
{
    room_objects_work();
    u8 pad = rd(THROUGH_PAD + side());
    hero_is_led(pad, pad);
    play_hero_works();
    u8 step = rd(VIEW_SPEED + side());                       /* 1 or -1 */
    obj.x[HERO] += step;
    if (obj.x[HERO] == 0) obj.x_page[HERO] += step;
    if (obj.x[HERO] != rd(OUT_OF_SIGHT + side())) return;
    if (game.exit >= TO_ROOM) {
        game.room = (u8)(game.exit - 1) >> 4;
        game.entrance = 2 | side();                          /* on foot (room_change.c) */
        play_leaves_room(LEFTOVER(x));
    } else if (game.exit == TO_PART_RIGHT || game.exit == TO_PART_LEFT) {
        tiles_put(0x66, 5);
        way_next_part_follows();
    } else {
        game.step++;
    }
}

/* What the hero has reached leads on by itself; exit 0 means the next part, the others another area. */
void way_out_at_once(void)
{
    play_sound(ALL_SOUNDS_OFF);
    bank_in_actors();
    call_at(HERO_WEAPONS_CLEAR);
    game.exit &= ~DOOR_IS_DONE;
    if (game.exit == 0) {
        way_next_part_follows();
        return;
    }
    game.step++;
    game.dark_for = 2;
    obj.picture[HERO] = 0;
}

/* ---- the view and the hero ---- */

/* While game.flags has VIEW_CENTERS, play does this in place of the hero's own moves: they stand still, and
 * the view goes to where they are in its middle, 4 pixels a frame. If they are doing something else, that comes to
 * its end first. */
void view_centers_on_hero(void)
{
    enum { WALKS = 1 };                                      /* obj.state; 0: stands */
    enum { MIDDLE = 0x80 };
    hero_is_led(0x80, 0);
    if (obj.step[HERO] != 0 || obj.state[HERO] > WALKS) {
        play_weapons_work();
        return;
    }
    hero.in_scene = 1;
    play_weapons_work();
    if ((obj.x[HERO] + 2 & 0xFC) != MIDDLE) {
        u8 by = obj.x[HERO] >= MIDDLE ? 4 : -4;
        layers.speed_x[0] = by;
        layers.speed_x_part[0] = 0;
        obj.x[HERO] -= by;
        call_at(PLAY_BACKGROUND_MOVES);
        if ((obj.x[HERO] + 2 & 0xF8) != MIDDLE) return;
    }
    game.flags &= ~VIEW_CENTERS;
    obj.v1[HERO] = 0;
    hero.in_scene = 0;
}
