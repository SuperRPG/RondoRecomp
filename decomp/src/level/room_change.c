/* From one room of a stage to the next: over the edge of the screen, up or down a flight of stairs, or on foot
 * through an opening, out on one side and in on the other. What sends the hero there are invisible objects, the
 * exits; the new room is there at once, without a fade. */
#include "rooms.h"

/* ---- the change (PLAY_CHANGES_ROOM), started by play_leaves_room ---- */

void room_change_works(void)
{
    enum { DRACULA = 0x10, STAGE_3_OTHER_END = 0x87 };       /* game.stage: the last; Stage 3', its second area */
    if (game.stage != DRACULA) play_sound(game.stage == STAGE_3_OTHER_END ? CHIP_MUSIC_FADES : ALL_SOUNDS_OFF);
    room_change_by_entrance();
    if (game.phase != PLAY_RUNS) return;
    bank_in_actors();
    call_at(HERO_WEAPONS_CLEAR);
    call_at(ROOM_OBJECTS_START);
}

void room_change_by_entrance(void)
{
    /* 0 and 1 next_room_at_once, 2 next_room_on_right, 3 next_room_on_left */
    call_at(nth(0x8315, game.entrance));
}

/* If there were stairs, the hero goes on along them for a moment. */
void next_room_at_once(void)
{
    room_draws_on_black();
    game.phase = PLAY_RUNS;
    if (game.exit != 0) {
        game.exit = 0;
        obj.v1[HERO] = 0x18;
    }
    obj.v2[HERO] = rd(0x833E + (~obj.left[HERO] & 1));
}

static void next_room_on_foot(u8 pad)
{
    room_draws_on_black();
    game.phase = PLAY_RUNS;
    game.exit = 0;
    hero_is_led(0x20, pad);
}

static void hero_walks(void)
{
    bank_in_actors();
    hero_act_step(0xBC1B);
    call_at(HERO_PICTURE_LOADS);
}

void walk_step_ends(void)
{
    game.walk_step++;
}

void walk_through_starts(void)
{
    bank_in_actors();
    hero_act_start(0, 0xBC1B);
    call_at(HERO_PICTURE_LOADS);
    walk_step_ends();
}

/* They walk off to the right, 16 pixels past the screen, and come in at the left. */
void next_room_on_right(void)
{
    switch (game.walk_step) {
    case 1:
        hero_walks();
        if (obj.x_page[HERO] == 0 || obj.x[HERO] < 0x10) object_moves_yx(HERO);
        else walk_step_ends();
        return;
    case 2:
        next_room_on_foot(PAD_RIGHT);
        return;
    default:
        set_speed_x(HERO, 0x0140);
        walk_through_starts();
        return;
    }
}

/* To the left the first step is made in the same frame. There is no walk at all when slot $50 has an object of kind
 * $30. */
void next_room_on_left(void)
{
    if (game.walk_step == 2) {
        next_room_on_foot(PAD_LEFT);
        return;
    }
    if (game.walk_step != 1) {
        if (obj.kind[0x50] == 0x30) {
            walk_step_ends();
            walk_step_ends();
            return;
        }
        set_speed_x(HERO, -0x0140);
        walk_through_starts();
    }
    hero_walks();
    if (obj.x_page[HERO] == 0 || obj.x[HERO] >= 0xF0) object_moves_yx(HERO);
    else walk_step_ends();
}

/* ---- the exits: boxes the hero walks into ---- */

#define exit_room obj.v1
#define exit_entrance obj.v2                                 /* game.entrance there */
#define exit_flight obj.timer                                /* which of hero.on_flight */
enum { EXIT_SET_UP = 0, HIT_BY_WEAPON = 5 };                 /* obj.hit_by: the hero is 1 to 4 */

static bool hero_is_in(u8 x)
{
    return obj.hit_by[x] != 0 && obj.hit_by[x] < HIT_BY_WEAPON;
}

static void leave_by(u8 x, u8 exit)
{
    enum { TO_ANOTHER_ROOM = 2 };                            /* game.leaving */
    game.room = exit_room[x];
    game.entrance = exit_entrance[x];
    game.exit = exit;
    game.leaving = TO_ANOTHER_ROOM;
}

/* One that only counts while the hero is on a flight of stairs in one of its four ways.
 * obj.param: the room, 4 bits; the way, 2 bits; the entrance, 2 bits. */
void stairs_exit_works(u8 x)
{
    if (obj.state[x] == EXIT_SET_UP) {
        object_set_up(x, NULL);
        obj.side[x] += 0x80;
        exit_room[x] = obj.param[x] & 0x0F;
        exit_flight[x] = obj.param[x] >> 4 & 3;
        exit_entrance[x] = obj.param[x] >> 6;
        return;
    }
    obj.v11[x] = 0;
    if (hero.on_flight[exit_flight[x]] == 0 || !hero_is_in(x)) {
        exit_forgets_hit(x);
        return;
    }
    leave_by(x, 1);
}

void exit_forgets_hit(u8 x)
{
    obj.hit_by[x] = 0;
}

/* Any other. obj.param: the room, 5 bits; the entrance, 2 bits, the upper of which also means: only for a hero who
 * faces the nearer side of the screen. */
void exit_works(u8 x)
{
    if (obj.state[x] == EXIT_SET_UP) {
        object_set_up(x, NULL);
        obj.side[x] += 0x80;
        exit_room[x] = obj.param[x] & 0x1F;
        exit_entrance[x] = obj.param[x] >> 6;
        return;
    }
    obj.v11[x] = 0;
    if (obj.param[x] & 0x80 && !hero.goes_out) {
        exit_forgets_hit(x);
        return;
    }
    if (hero.on_stairs == 1) return;
    if (!hero_is_in(x)) {
        exit_forgets_hit(x);
        return;
    }
    leave_by(x, 0);
    set_speed_x(HERO, 0);
}
