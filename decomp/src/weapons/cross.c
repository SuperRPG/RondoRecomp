/* Richter's cross, a boomerang. It leaves his hand over his head, flies out ever slower and spinning ever faster,
 * turns, and comes back at the height it was thrown at: he catches it by being there, or it flies past him and out of
 * the screen. It hits all the way, and leaves an afterimage every eight frames. What it can't hurt sends it back, and
 * a while later down. */
#include "crashes.h"

enum { SPINS_SLOWLY = 9, SPINS, SPINS_FAST, AFTERIMAGE };    /* acts */
enum { SWISH = 7, FAST_SWISH = 8, CLANK = 0x11 };            /* sounds */
enum { TRAIL = 9 };                                          /* a kind */
enum { HAND_HEIGHT = 17 };

#define spin_time obj.v1                                     /* frames since it was thrown; at 255 it is gone */
#define trail_time obj.v2
#define wards_wait obj.anim_wait                             /* until it can be sent down; then how long it falls */

void cross_works(void)
{
    /* 0 cross_starts, 1 cross_in_hand, 2 cross_flies_out, 3 cross_comes_back, 4 cross_falls */
    run_state(0xC653);
}

void cross_starts(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return;
    }
    if (!hero_throws_now()) return;
    weapon_faces(x);
    put_at_hero(x, 10, -HAND_HEIGHT);
    speed_x_nth(1, x, RICHTER_SPEEDS_X);
    weapon_speed_by_side(x);
    obj.weapon[x] = AS_CROSS;
    weapon_starts(SPINS_SLOWLY, x);
}

/* Two frames at the height of his hand, wherever he goes. */
void cross_in_hand(void)
{
    u8 x = game.self;
    spin_time[x]++;
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return;
    }
    weapon_act_step(x, RICHTER_WEAPON_ACTS);
    weapon_moves(x);
    set_y(x, AT_Y(HERO) - HAND_HEIGHT);
    if (spin_time[x] == 2) object_next_state(x);
}

void cross_flies_out(void)
{
    u8 x = game.self;
    if (weapon_hit[x] == BOUNCED_OFF) {                      /* all but stopped: it turns now */
        spin_time[x] = 0x30;
        wards_wait[x] = 0x40;
        obj.speed_x_part[x] = obj.speed_x[x] = rd(0xC7C7 + obj.left[x]);
        weapon_hit[x] = 0;
        play_sound(CLANK);
    }
    cross_spins(x);
    cross_flies(x);
}

/* It is pulled back, up to a certain speed. As it turns, so does its state: out, back. */
void cross_flies(u8 x)
{
    cross_leaves_trail(x);
    weapon_act_step(x, RICHTER_WEAPON_ACTS);
    weapon_strikes(x);
    weapon_moves(x);
    if (obj.speed_x[x] == rd(0xC813 + obj.left[x])) return;
    u8 before = obj.speed_x[x];
    tmp[0] = before;
    add_speed_x(x, nth(0xC80F, obj.left[x]));
    if ((obj.speed_x[x] ^ before) & 0x80) obj.state[x]++;
}

void cross_comes_back(void)
{
    enum { FALLS_FOR = 0x60 };
    u8 x = game.self;
    if (wards_wait[x] != 0) wards_wait[x]--;
    if (wards_wait[x] == 0 && weapon_hit[x] == BOUNCED_OFF) {
        set_speed_x(x, nth(0xC98D, !(obj.left[x] & 1)));
        speed_y_nth(2, x, RICHTER_SPEEDS_Y);
        wards_wait[x] = FALLS_FOR;
        obj.act[x] = SPINS;
        obj.side[x] = 0;
        play_sound(CLANK);
        object_next_state(x);
        return;
    }
    weapon_hit[x] = 0;
    cross_spins(x);
    bool out_behind_him = SEEN_PAGE(x) == rd(0xC7FD + obj.left[x]);
    if (cross_is_caught(x) || out_behind_him) object_clear(x);
    else cross_flies(x);
}

void cross_falls(void)
{
    weapon_drops();
    u8 x = game.self;
    if (wards_wait[x] == 0 || --wards_wait[x] == 0) object_clear(x);
}

/* Fastest around where it turns. */
void cross_spins(u8 x)
{
    if (spin_time[x] == 0xFF) {
        object_clear(x);
        return;
    }
    obj.act[x] = rd(0xC7FF + (spin_time[x] >> 4));
    spin_time[x]++;
    if (obj.act[x] == SPINS_FAST) {
        if ((spin_time[x] & 3) == 0) play_sound(FAST_SWISH);
    } else {
        if ((spin_time[x] & 0x0F) == 0) play_sound(SWISH);
    }
}

bool cross_is_caught(u8 x)
{
    return within_reach_of_hero(x, 8, 20);
}

/* In one of the two slots after its own. */
void cross_leaves_trail(u8 x)
{
    if (++trail_time[x] != 8) return;
    trail_time[x] = 0;
    u8 y = x + 1;
    if (obj.kind[y] != 0) y++;
    if (obj.kind[y] != 0) return;
    weapon_new_at(x, y);
    obj.kind[y] = TRAIL;
}

void cross_trail_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        weapon_faces(x);
        speed_y_nth(3, x, RICHTER_SPEEDS_Y);
        weapon_starts(AFTERIMAGE, x);
        return;
    }
    weapon_moves(x);
    if (!weapon_act_goes_on(x, RICHTER_WEAPON_ACTS)) object_clear(x);
}
