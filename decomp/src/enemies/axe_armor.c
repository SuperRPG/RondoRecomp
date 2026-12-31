/* The axe armor: it comes close, backs off, and throws its axe high, low or in an arc; thrown straight, the axe comes
 * back like a boomerang. A big shield stops the hero's weapons until the armor has lost some life; then it drops it.
 * Three stages have it (2, 4, 5'); this is what they share. The shield is an object of its own, in the slot before the
 * armor's. */
#include "objects.h"

enum { ARMOR_BACKS_OFF = 3, ARMOR_ATTACKS, ARMOR_DIES };     /* its states; 2: it comes closer */
enum { DEAD = 0x80 };                                        /* obj.traits */

#define armor_attacks obj.v5                                 /* counts them: it goes through a list of 16 */

/* ---- the armor ---- */

void axe_armor_dies_when_beaten(u8 x)
{
    if (obj.state[x] == ARMOR_DIES || !(obj.traits[x] & DEAD)) return;
    obj.side[x] = 0;
    object_clear(x - 1);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, -0x01C0);
    obj.timer[x] = 0x40;
    obj.state[x] = ARMOR_DIES;
}

/* `times`: eight waits for each sort of armor (its parameter), one after another. True: now. */
bool axe_armor_attacks_in_time(u8 x, u16 times)
{
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return false;
    }
    obj.timer[x] = rd(times + (u8)((obj.param[x] << 3) + (armor_attacks[x] & 7)));
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = ARMOR_ATTACKS;
    obj.step[x] = 0;
    return true;
}

/* The next of its list, with the hero at about its height; above or below them, every fourth time the axe in an arc. */
void axe_armor_chooses_attack(u8 x, u16 attacks)
{
    enum { THROWS_IN_AN_ARC = 3 };

    if (SEEN_PAGE(x) == 0) {
        if (distance_y(x) < 0x18) {
            obj.step[x] = rd(attacks + (u8)((obj.param[x] << 4) + (armor_attacks[x] & 0x0F)));
            armor_attacks[x]++;
            return;
        }
        armor_attacks[x]++;
        if ((armor_attacks[x] & 3) == 0) {
            obj.step[x] = THROWS_IN_AN_ARC;
            return;
        }
    }
    obj.state[x] = ARMOR_BACKS_OFF;
}

void axe_armor_backs_off(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = ARMOR_BACKS_OFF;
    obj.step[x] = 0;
}

void axe_armor_s5x_backs_off(u8 x)
{
    obj.state[x] = ARMOR_BACKS_OFF;
    obj.step[x] = 0;
}

/* ---- the axe ---- */

#define axe_way obj.v1
#define axe_flies obj.v2                                     /* frames until it slows down to come back */
enum { IN_AN_ARC = 2 };                                      /* axe_way; 0 and 1: high and low */

/* `speeds`: across, for the two straight ways, and then for the arc by how far away the hero is; and where the hand
 * is. */
void axe_armor_axe_set_up(u8 x, u16 speeds)
{
    enum { ARC_SPEEDS = 4, HANDS = 0x30 };

    object_set_up(x, NULL);
    axe_armor_axe_leaves_hand(x, speeds + HANDS);
    axe_flies[x] = 0x48;
    if (axe_way[x] == IN_AN_ARC) {
        set_speed_x(x, nth(speeds + ARC_SPEEDS, distance_x(x, NULL) >> 5));
        obj.speed_y[x] = -5;
    } else {
        set_speed_x(x, nth(speeds, axe_way[x]));
        set_speed_y(x, 0);
    }
    if (obj.left[x] == 0) return;
    turn_speed_x(x);
    obj.timer[x] = 1;
}

/* From the middle of the armor to its hand. */
void axe_armor_axe_leaves_hand(u8 x, u16 hands)
{
    u8 hand = axe_way[x] << 1;
    obj.speed_x[x] = rd(hands + hand);
    obj.speed_y[x] = rd(hands + 1 + hand);
    if (obj.left[x] != 0) turn_speed_x(x);
    object_moves(x);
}

/* ---- the shield ---- */

void axe_armor_shield_works(u8 x, u16 states)
{
    /* 0 object_set_up, 1 axe_armor_shield_is_held, 2 axe_armor_shield_drops, 3 the stage's: it falls */
    run_nth(states, obj.state[x], x);
}

void axe_armor_shield_is_held(u8 x)
{
    enum { STOPS_WEAPONS = 3, NOT_REMOVED_OUTSIDE = 2, ENOUGH_LIFE = 8 };        /* obj.class, obj.flags */

    u8 armor = x + 1;
    obj.palette[x] = obj.palette[armor];
    if (obj.life[armor] >= ENOUGH_LIFE) return;
    obj.class[armor] &= ~STOPS_WEAPONS;
    obj.flags[x] &= ~NOT_REMOVED_OUTSIDE;
    obj.palette[x] = 0;
    obj.state[x]++;
}

void axe_armor_shield_drops(u8 x, u16 speeds)
{
    obj.speed_y[x] = -2;
    obj.speed_x[x] = rd(speeds + obj.left[x + 1]);
    obj.state[x]++;
}
