/* The hall before the boss of stage 2' (bone_boss.h): two centaurs of stone hold torches there, and fish swim in
 * the water at their feet. None of it does anything to the hero. */
#include "objects.h"

/* ---- the torches ---- */

void statue_torch_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
    }
    animate(x, 0xC112);
}

/* ---- the fish: to one side of the screen, slower, about, faster, and to the other side ---- */

enum { SWIMS = 1 };                                          /* its state */
#define swims_right obj.timer                                /* 1: it does */
#define fish_pace obj.v1                                     /* 0 at full speed; its animation goes by it, too */
#define fish_waits obj.v2                                    /* frames until its next state */
#define fish_depth obj.v3
#define fish_wave obj.v4

void fish_s2x_works(u8 x)
{
    /* 0 fish_s2x_set_up, 1 fish_s2x_swims, 2 fish_s2x_slows, 3 fish_s2x_turns, 4 fish_s2x_swims_off */
    call_at_x(nth(0xBFCE, obj.state[x]), x);
}

void fish_s2x_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    obj.picture[x] = 2;
    fish_depth[x] = obj.y[x];
    fish_wave[x] = obj.param[x];
}

void fish_s2x_swims(u8 x)
{
    fish_s2x_goes_on(x);
    fish_s2x_reaches_side(x);
}

void fish_s2x_slows(u8 x)
{
    if (--fish_waits[x] == 0) fish_s2x_next_state(x);
    else fish_s2x_goes_on(x);
}

void fish_s2x_turns(u8 x)
{
    if (--fish_waits[x] != 0) {
        fish_s2x_goes_on(x);
        return;
    }
    fish_s2x_turns_round(x);
    fish_s2x_next_state(x);
    fish_pace[x] = 1;
}

void fish_s2x_swims_off(u8 x)
{
    if (--fish_waits[x] != 0) {
        fish_s2x_goes_on(x);
        return;
    }
    fish_s2x_next_state(x);
    obj.state[x] = SWIMS;
    fish_pace[x] = 0;
}

void fish_s2x_next_state(u8 x)
{
    obj.state[x]++;
    fish_pace[x]++;
    fish_s2x_animates_anew(x);
    fish_waits[x] = 0x20;
}

void fish_s2x_turns_round(u8 x)
{
    swims_right[x] ^= 1;
}

void fish_s2x_reaches_side(u8 x)
{
    u8 at = obj.x[x] + layers.x[0];
    bool there = swims_right[x] ? at < 0x20 : at >= 0xE0;
    if (there && obj.state[x] == SWIMS) fish_s2x_next_state(x);
}

void fish_s2x_goes_on(u8 x)
{
    fish_s2x_animates(x);
    fish_s2x_takes_speed(x);
    fish_s2x_moves(x);
}

void fish_s2x_animates(u8 x)
{
    obj.left[x] = swims_right[x];
    animate(x, nth(0xC103, fish_pace[x]));
}

void fish_s2x_animates_anew(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

void fish_s2x_takes_speed(u8 x)
{
    enum { SPEEDS = 0xC0DE };                                /* for each pace two, one for each way */
    u8 way = swims_right[x];
    set_speed_x(x, rd16(SPEEDS + (u8)((fish_pace[x] << 2) + (way << 1) + (way >> 7))));
}

/* Up and down as it goes; where the water falls it is tossed about, if it isn't deep down. */
void fish_s2x_moves(u8 x)
{
    SET16(tmp[0], 0x03FF);
    sine_times(++fish_wave[x]);
    obj.y[x] = arg[5] + fish_depth[x];
    u8 at = obj.x[x] + layers.x[0];
    if (obj.y[x] < 0xB0 && at >= 0x80 && at < 0xA0) {
        random_next(NULL);
        obj.y[x] += (game.random & 3) - 1;
    }
    object_moves(x);
}

/* ---- and small flames all over the floor, at random; nothing seems to make this one ---- */

void floor_burns_s2x(u8 x)
{
    enum { FLAMES = 0x9D };                                  /* a kind */
    u8 flames;

    obj.timer[x]++;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.x_page[x] = 0;
        set_y(x, 0x00C0);
        return;
    }
    random_next(NULL);
    obj.x[x] = game.random;
    if (obj.timer[x] & 1) return;
    random_next(NULL);
    bool found = game.random & 3 ? free_slot_from_30(&flames, NULL) : free_slot_from_50(&flames);
    if (found) object_make(FLAMES, x, flames);
}
