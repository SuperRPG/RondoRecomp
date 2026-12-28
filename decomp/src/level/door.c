/* The doors between the rooms (kind 19 in every area). The hero, standing in one and facing it, goes out: the next
 * room is loaded, the door swings open there, the hero comes through, and it falls shut behind them.
 *
 * obj.param is which exit of the room it is (its low half) and what has to be loaded for the next room (its high
 * half). */
#include "objects.h"

#define door_wait obj.timer
#define door_open obj.v1                                     /* how far: 0 shut, 3 open */

/* the exits: 2 to 5 lead out of the stage; those and two more aren't seen falling shut */
enum { DOOR = 0x0F, LEFT_OR_RIGHT = 1, LOADS = 0xF0, LOADS_LATER = 0xF0, EXIT_DONE = 0x80 };
enum { STAGE_WAYS = 2, STAGE_WAYS_END = 6, STAYS_OPEN_A = 0x0A, STAYS_OPEN_B = 0x0B };
enum { THROUGH_A_DOOR = 3 };                                 /* game.leaving */
enum { ROOM_IS_THERE = 2 };                                  /* game.way_step */
enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 3 };             /* obj.hit_by: with the body, no weapon */
enum { SKY_DOWN = 1, SKY_DOWN_TOO = 0x18 };                  /* layers.background: those that follow the level down */
enum { OPEN = 4, EACH_PICTURE = 4, SOUND_DOOR = 0x71, FADE_MUSIC = 0x0C };

static bool is_way_out_of_stage(u8 door)
{
    return door >= STAGE_WAYS && door < STAGE_WAYS_END;
}

/* `looks`: the first pictures of the door to the left and the right, then what to add for their tiles */
static void door_picture(u8 x, u16 looks)
{
    u8 side = obj.param[x] & LEFT_OR_RIGHT;
    u8 picture = rd(looks + side) + door_open[x];
    obj.picture[x] = picture;
    tiles_put(picture + rd(looks + 2 + side), 5);
}

void door_works(u8 x, u16 states)
{
    /* door_set_up, door_stands_shut, door_waits_for_hero, door_opens, door_stands_open, door_shuts; and nothing more */
    run_nth(states, obj.state[x], x);
}

void door_set_up(u8 x, u16 looks)
{
    object_set_up(x, NULL);
    obj.picture[x] = rd(looks + (obj.param[x] & LEFT_OR_RIGHT));
}

void door_stands_shut(u8 x)
{
    if (!((game.doors_locked ^ 1) & hero.goes_out)) return;
    if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    game.exit = (obj.param[x] & DOOR) + 1;
    if (layers.background == SKY_DOWN || layers.background == SKY_DOWN_TOO) layers.background = 0;
    game.leaving = THROUGH_A_DOOR;
    obj.state[x]++;
    door_open[x] = 0;
    door_wait[x] = EACH_PICTURE;
    u8 loads = obj.param[x] & LOADS;
    if (loads == 0) {
        if (is_way_out_of_stage(obj.param[x])) card_15(FADE_MUSIC);
        return;
    }
    game.raster = 0;
    layers.background = 0;
    if (loads != LOADS_LATER) tiles_put(loads >> 4 | 0x80, 6);
}

/* The screen goes over to the next room. */
void door_waits_for_hero(u8 x)
{
    if (game.way_step == ROOM_IS_THERE) obj.state[x]++;
}

void door_opens(u8 x, u16 looks)
{
    if (--door_wait[x] != 0) return;
    if (++door_open[x] == OPEN) {
        obj.state[x]++;
        game.exit |= EXIT_DONE;
        play_sound(SOUND_DOOR);
        return;
    }
    door_wait[x] = EACH_PICTURE;
    door_picture(x, looks);
}

/* Until the hero is through. */
void door_stands_open(u8 x)
{
    if (game.exit & EXIT_DONE) return;
    obj.state[x]++;
    door_wait[x] = EACH_PICTURE;
    u8 door = obj.param[x] & DOOR;
    if (is_way_out_of_stage(door) || door == STAYS_OPEN_A || door == STAYS_OPEN_B) obj.state[x]++;
}

void door_shuts(u8 x, u16 looks)
{
    if (--door_wait[x] != 0) return;
    door_open[x]--;
    if ((s8)door_open[x] < 0) {
        obj.state[x]++;
        play_sound(SOUND_DOOR);
        return;
    }
    door_wait[x] = EACH_PICTURE;
    door_picture(x, looks);
}
