/* States and steps that objects of many kinds have in common: being set up, waiting, dying, falling; what breaks
 * when it is hit; platforms that turn over; and items that come up at a secret place. The stages' code has these
 * in its tables or calls them; most lie in several stages' banks. */
#include "objects.h"

enum { DEAD = 0x80 };                                        /* obj.traits: its life has run out */
enum { DIES = 6 };                                           /* the state for that, with most */
enum { FLAMES = 0x9B, SMALL_FLAME = 0x9D };                  /* kinds */

/* ---- set up ---- */

void object_set_up_only(u8 x)
{
    object_set_up(x, NULL);
}

/* One that comes only once. */
void set_up_and_gone(u8 x)
{
    object_set_up(x, NULL);
    mark_gone(x);
}

/* ---- on to the next ---- */

void next_step(u8 x)
{
    obj.step[x]++;
}

void next_step_with_v1_40(u8 x)
{
    obj.v1[x] = 0x40;
    obj.step[x]++;
}

void next_state_after_timer(u8 x)
{
    if (--obj.timer[x] == 0) obj.state[x]++;
}

void next_state_after_v1(u8 x)
{
    if (--obj.v1[x] == 0) obj.state[x]++;
}

void next_state_with_v1_30(u8 x)
{
    if (--obj.v1[x] != 0) return;
    obj.v1[x] = 0x30;
    obj.state[x]++;
}

void object_ends_after_v1(u8 x)
{
    if (--obj.v1[x] == 0) object_clear(x);
}

/* ---- facing the hero ---- */

/* In the states where the table has something else than 0. */
void face_hero_in_states(u8 x, u16 states)
{
    if (rd(states + obj.state[x]) != 0) obj.left[x] = way_to_hero(x) & 1;
}

/* And a step of an animation, its address at `at` in a table; as animate_step. */
bool faces_hero_and_animates(u8 x, u8 at, u16 table1, bool *r_z)
{
    obj.left[x] = way_to_hero(x) & 1;
    SET16(arg[0], rd16(table1 + at));
    return animate_step(x, NULL, r_z);
}

/* ---- moving ---- */

/* A little more than the background moves, or less: something nearer or further than that. Two speeds, for the
 * camera's two ways. */
void drifts_with_camera(u8 x, u16 speeds)
{
    u8 moved = layers.moved_x[0];
    if (moved != 0) add_x(x, rd16(speeds + (moved >> 7 << 1)));
}

void falls_freely(u8 x)
{
    gravity(x);
    object_moves(x);
}

void falls_then_next_state(u8 x)
{
    if (fall_and_probe(4, x, NULL)) obj.state[x]++;
}

/* ---- dying ---- */

void dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

void becomes_flames(u8 x)
{
    obj.kind[x] = FLAMES;
    obj.state[x] = 0;
}

/* Down out of the screen, a small flame left behind in every fourth frame. */
void falls_in_flames(u8 x)
{
    u8 flame;

    gravity_to_limit(x);
    object_moves_y(x);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    if ((obj.v1[x] & 3) == 0 && free_slot_from_30(&flame, NULL)) object_make(SMALL_FLAME, x, flame);
}

/* ---- what breaks ---- */

/* How much what has hit it takes away: tmp[0]. A row of 16 for each way of taking it (obj.act). */
void object_harm_by_hit(u8 x, u16 rows)
{
    tmp[0] = rd(rows + (u8)((obj.act[x] << 4) + obj.hit_by[x]));
}

/* The bit in game.switches that remembers what is broken. */
u8 switch_bit(u8 n)
{
    u8 bit = 1;
    while (n-- != 0) bit <<= 1;
    return bit;
}

/* A piece of wall that is hit: chips fly and it moves on to its next picture, until the last hit makes it
 * something else. Its record: how many hits, box, picture, how it takes them, what it becomes, and for each hit
 * how it moves. */
#define record_at obj.v1
#define hits_taken obj.timer
void breakable_breaks(u8 x, u16 records)
{
    play_sound(0x19);
    hero_splash_drops(1, x);
    hits_taken[x]++;
    if (hits_taken[x] < rd(records + record_at[x])) {
        u8 move = record_at[x] + (hits_taken[x] - 1) * 2;
        obj.speed_x[x] = rd(records + 6 + move);
        obj.speed_y[x] = rd(records + 7 + move);
        object_moves(x);
        return;
    }
    game.switches |= switch_bit(obj.param[x]);
    obj.kind[x] = rd(records + 5 + record_at[x]);
    obj.state[x] = 0;
    obj.speed_x[x] = 0;
    obj.speed_y[x] = 0;
}

/* ---- platforms on rollers: they turn over under the hero, one way or the other ---- */

void roller_turns_over(u8 x, u16 animations)
{
    if (animation_ended(x, nth(animations, obj.v1[x]))) obj.state[x] = 1;
}

/* ---- a secret place: when the hero has ducked there for long enough, an item comes up ---- */

#define secret obj.param
#define ducks_for obj.timer                                  /* so many frames; v1 counts them */
void buried_item_set_up(u8 x, u16 boxes, u16 middles, u16 times)
{
    object_set_up(x, NULL);
    obj.picture[x] = 5;
    u8 pair = secret[x] << 1;
    obj.box_w[x] = rd(boxes + pair);
    obj.box_h[x] = rd(boxes + 1 + pair);
    obj.box_x[x] = rd(middles + pair);
    obj.box_y[x] = rd(middles + 1 + pair);
    ducks_for[x] = rd(times + secret[x]);
    obj.v1[x] = ducks_for[x];
}

void buried_item_comes_out(u8 x, u16 pictures, u16 heights)
{
    u8 n = secret[x];
    obj.picture[x] = rd(pictures + n);
    obj.v1[x] = rd(heights + n);
    play_sound(0x3A);
    obj.step[x]++;
}

/* ---- */

/* Window 4 as the stage's objects want it: back from the bank some have their code in. */
void bank_in_tables(void)
{
    set_bank(4, game.first_bank + 3);
}
