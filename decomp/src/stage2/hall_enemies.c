/* What comes into the halls of stage 2 from outside the picture, without end: red figures that walk through, with green
 * feelers where the head should be (what they are called isn't known here), and bats. Both are sent by objects nobody
 * sees. */
#include "objects.h"

enum { WALKER = 0x29, BAT = 0x31, EYE_ORB = 0x35, SMALL_FLAMES = 0x9C };   /* kinds */

/* ---- the walkers ---- */

enum { WALKER_SLOTS = 0x30, WALKER_SLOTS_END = 0x35 };       /* no more than five at a time */
enum { WALKER_FALLS = 1, WALKER_SINKS = 3 };                 /* its states */
#define comes_from_both_sides obj.param                      /* or only from the right; they look different */

void hall_sends_walkers(u8 x)
{
    u8 walker;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return;
    }
    if (!free_slot_for_walker(&walker)) return;
    object_clear(walker);
    object_make(WALKER, x, walker);
    comes_from_both_sides[walker] = comes_from_both_sides[x];
    random_next(NULL);
    obj.timer[x] = rd(0xC445 + (u8)((game.random & 3) + (comes_from_both_sides[x] << 2)));
}

/* gives the slot after the last one, too, when none is free */
bool free_slot_for_walker(u8 *r_y)
{
    u8 slot = WALKER_SLOTS;
    while (slot < WALKER_SLOTS_END && obj.kind[slot] != 0) slot++;
    if (r_y) *r_y = slot;
    return slot < WALKER_SLOTS_END;
}

void hall_walker_works(u8 x)
{
    /* 0 hall_walker_set_up, 1 hall_walker_falls, 2 hall_walker_walks, 3 hall_walker_sinks */
    run_nth(0xC46F, obj.state[x], x);
}

/* The orbs of an eye's tail are out (each of the room's three eyes has its own slots). */
static bool an_eye_is_awake(void)
{
    return obj.kind[0x14] == EYE_ORB || obj.kind[0x1C] == EYE_ORB || obj.kind[0x24] == EYE_ORB;
}

/* Every other one doesn't come while the hero has to do with an eye. */
void hall_walker_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 goes_right = comes_from_both_sides[x];
    if (comes_from_both_sides[x]) {
        random_next(NULL);
        if (game.random & 1 && an_eye_is_awake()) {
            object_clear(x);
            return;
        }
        random_next(NULL);
        goes_right = game.random & 1;
    }
    obj.left[x] = goes_right;
    set_x(x, rd16(0xC4C6 + (u8)((comes_from_both_sides[x] << 2) + (goes_right << 1))));
    from_the_edge(x);
}

void hall_walker_falls(u8 x)
{
    if (!fall_and_probe(0x0C, x, NULL)) return;
    set_speed_x(x, nth(0xC4EA, obj.left[x]));
    obj.state[x]++;
}

/* Straight on, over the edges, until a wall stops it, or the behemoth gets it. */
void hall_walker_walks(u8 x)
{
    enum { ON_FLOOR = 1 };
    u8 meets;

    if (behemoth_is_near(0x60, x)) {
        play_sound(0x8E);
        obj.kind[x] = SMALL_FLAMES;
        obj.state[x] = 0;
        return;
    }
    animate(x, nth(0xC544, obj.param[x]));
    if (fall_to_floor(0x0C, x, &meets)) {
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.side[x] = 0;
        obj.step[x] = 0;
        obj.state[x] = WALKER_SINKS;
        return;
    }
    if (meets & ON_FLOOR) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    set_speed_x(x, 0);
    obj.state[x] = WALKER_FALLS;
}

/* Into the ground, where it can be seen. */
void hall_walker_sinks(u8 x)
{
    if (SEEN_PAGE(x) != 0 || obj.param[x] == 0 || animation_ended(x, 0xC573)) object_clear(x);
}

/* ---- the bats ---- */

enum { BEHIND_WINDOWS = 1 };                                 /* obj.param; 0: those that go for the hero */

/* The wait for the next is a number of two bytes. */
#define next_bat obj.timer
#define next_bat_low obj.v1

void stage_2_sends_bats(u8 x)
{
    enum { WINDOW_BATS = 0x43, WINDOW_BATS_END = 0x4E };     /* slots */
    u8 bat;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        next_bat_low[x] = 0x40;
        return;
    }
    if ((next_bat[x] | next_bat_low[x]) != 0) {
        add_pair(&next_bat[x], &next_bat_low[x], -1);
        return;
    }
    if (obj.param[x] == 0) {
        if (!free_slot_from_30(&bat, NULL)) return;
    } else {
        bat = WINDOW_BATS;
        while (obj.kind[bat] != 0) {
            if (++bat >= WINDOW_BATS_END) return;
        }
    }
    object_clear(bat);
    object_make(BAT, x, bat);
    obj.param[bat] = obj.param[x];
    set_pair(&next_bat[x], &next_bat_low[x], nth(0xC5E7, obj.param[x] & 3));
}

void bat_s2_works(u8 x)
{
    bat_s2_flaps(x);
    /* 0 bat_s2_set_up, 1 bat_flutters */
    run_nth(0xC600, obj.state[x], x);
}

void bat_s2_flaps(u8 x)
{
    animate(x, 0xC610);
}

/* The way the hero looks, from outside the picture; in the middle of the screen, that is, and if the room goes on
 * there. */
static bool is_to_come_from_right(void)
{
    if (obj.x[HERO] < 0x40) return true;
    return obj.x[HERO] < 0xC0 && room_goes_on_right() && obj.left[HERO] == 0;
}

void bat_s2_set_up(u8 x)
{
    object_set_up(x, NULL);
    if (obj.param[x] != 0) {                                 /* outside, where it does nothing to anybody */
        bat_s2_comes_from_right(x);
        obj.side[x] = 0;
        obj.behind[x] = 0x80;
        obj.y_page[x] = 0;
        random_next(NULL);
        obj.y[x] = (game.random & 0x3F) + 0x48;
        random_next(NULL);
        obj.y[x] += game.random & 0x0F;
        obj.flags[x] = 0x20;
        obj.traits2[x] = 0;
        return;
    }
    if (is_to_come_from_right()) {
        bat_s2_comes_from_right(x);
        return;
    }
    obj.left[x] = 1;
    set_x(x, -0x0010);
    from_the_edge(x);
    set_speed_x(x, 0x0140);
    bat_s2_at_heros_height(x);
}

void bat_s2_comes_from_right(u8 x)
{
    set_x(x, 0x0110);
    from_the_edge(x);
    set_speed_x(x, -0x0140);
    bat_s2_at_heros_height(x);
}

void bat_s2_at_heros_height(u8 x)
{
    set_y(x, AT_Y(HERO) - 16);
}
