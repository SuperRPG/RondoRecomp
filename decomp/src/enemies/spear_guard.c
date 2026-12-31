/* The spear guard and the fleaman, as far as stages 3, 4' and 5' share them (fleaman_skeleton.c has the fleaman's
 * jumps).
 *
 * The guard walks up and down until the hero is at its height, then keeps them at the length of its spear: it thrusts,
 * runs at them, or blocks what they throw from far away. With the hero straight above or below it follows them and
 * stabs up or down. The spear is an object of its own in the next slot. */
#include "objects.h"

/* the guard's states; 2 and 3: it walks up and down, 5: it backs off, 6: it thrusts, 0xA: it runs at the hero */
enum {
    GUARD_LOOKS_ABOUT = 3, GUARD_COMES_CLOSER,
    GUARD_UNDER_OR_OVER = 7, GUARD_STABS, GUARD_BLOCKS, GUARD_DIES = 0x0B
};
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { HERO_STRIKES = 1 };                                   /* obj.step[HERO] */

#define guard_waits obj.v2                                   /* frames until its next attack */
#define guard_goes_back obj.v4                               /* the way it walks: not where the hero is */
#define guard_stabs_down obj.v5
#define guard_dies_in obj.v8
#define guard_attacks obj.v9                                 /* counts them: it goes through a list of 8 */

static void goes_over_to(u8 x, u8 state)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
}

void spear_guard_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= GUARD_DIES || !(obj.traits[x] & DEAD)) return;
    u8 spear = x + 1;
    object_clear(spear);
    obj.side[x] = 0;
    guard_dies_in[x] = 0x40;
    goes_over_to(x, GUARD_DIES);
}

/* So that the last step ends where the hero is and not past them. */
void spear_guard_stops_short(u8 x)
{
    u8 distance = distance_x(x, NULL);
    if (distance >= 5) return;
    set_speed_x(x, distance << 8);
    guard_goes_back[x] = (way_to_hero(x) & 1) ^ 1;
}

void spear_guard_meets_hero(u8 x)
{
    if (distance_y(x) < 0x20) {
        obj.v7[x] = 1;
        goes_over_to(x, GUARD_COMES_CLOSER);
    } else if (distance_x(x, NULL) < 0x18) {
        obj.v7[x] = 2;
        goes_over_to(x, GUARD_UNDER_OR_OVER);
    }
}

void spear_guard_loses_hero(u8 x)
{
    if (distance_y(x) >= 0x40) goes_over_to(x, GUARD_LOOKS_ABOUT);
}

/* `table`: a list of eight attacks, the states they are, and four waits to choose from. */
void spear_guard_attacks_in_time(u8 x, u16 table)
{
    enum { ATTACKS = 8, WAITS = 11 };

    bool c = obj.step[HERO] != 0;                            /* (what the processor's carry is, for the chance) */
    if (obj.step[HERO] == HERO_STRIKES) {
        c = distance_x(x, NULL) >= 0x50;
        if (c) {
            u8 chance = chance_from_objects(x, c);
            c = LEFTOVER(c);
            if (!(chance & 1)) {
                goes_over_to(x, GUARD_BLOCKS);
                return;
            }
        }
    }
    if (--guard_waits[x] != 0) return;
    /* (first, as chance looks at obj.anim_at) */
    goes_over_to(x, rd(table + ATTACKS + rd(table + (guard_attacks[x] & 7))));
    guard_waits[x] = rd(table + WAITS + (chance_from_objects(x, c) & 3));
    guard_attacks[x]++;
}

void spear_guard_stabs_in_time(u8 x)
{
    if (--guard_waits[x] != 0) return;
    guard_stabs_down[x] = way_to_hero(x) >> 1;
    goes_over_to(x, GUARD_STABS);
}

/* ---- the fleaman ---- */

enum { FLEAMAN_GETS_READY = 3 };
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it was the hero */

void fleaman_gets_ready(u8 x, u16 table)
{
    obj.left[x] = way_to_hero(x) & 1;
    obj.timer[x] = 0;
    fleaman_chooses_jump(x, table);
    obj.state[x]++;
}

/* `table`: which way of choosing for each 16 pixels the hero is away, and then those three. After it has jumped at the
 * hero, always jump 2. */
void fleaman_chooses_jump(u8 x, u16 table)
{
    enum { WAYS = 0x10 };

    if (obj.hit_by[x] != 0 && obj.hit_by[x] < HIT_BY_WEAPON) {
        fleaman_chooses_jump_2(x);
        return;
    }
    u8 way = rd(table + (distance_x(x, NULL) >> 4));
    /* 0 fleaman_jumps_from_afar, 1 fleaman_jumps_close_by, 2 fleaman_chooses_jump_4 */
    call_at_xc(go(nth(table + WAYS, way)), x, way >> 7);
}

void fleaman_jumps_from_afar(u8 x, bool c)
{
    switch (chance_from_objects(x, c) & 7) {
    case 0:
    case 1: fleaman_chooses_jump_3(x); break;
    case 2: fleaman_chooses_jump_2(x); break;
    case 3: fleaman_chooses_jump_1(x); break;
    default: fleaman_chooses_jump_0(x);
    }
}

void fleaman_jumps_close_by(u8 x, bool c)
{
    bool face_to_face = obj.left[x] == obj.left[HERO];       /* (the hero's pictures look right, the enemies' left) */
    switch (chance_from_objects(x, c) & 7) {
    case 0: fleaman_chooses_jump_3(x); break;
    case 1: fleaman_chooses_jump_2(x); break;
    case 2: fleaman_chooses_jump_0(x); break;
    default:
        if (face_to_face) {
            fleaman_chooses_jump_1(x);
        } else {
            fleaman_chooses_jump_0(x);
        }
    }
}

void fleaman_is_in_the_air(u8 x, u16 pictures)
{
    obj.picture[x] = rd(pictures + (obj.speed_y[x] >> 7));   /* one going up, one coming down */
    if (!fall_and_probe(6, x, NULL)) return;
    obj.state[x] = FLEAMAN_GETS_READY;
    obj.step[x] = 0;
}
