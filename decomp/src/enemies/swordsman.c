/* The swordsman in black: quick on its feet, it comes close, backs off, slashes while running, or leaps at the hero and
 * strikes from the air, with shadows of itself behind the blade. And the miniboss that waits near the end of the same
 * two stages (2' and 5') and leaves an extra life. What the two stages share of them. */
#include "objects.h"

/* ---- the swordsman ---- */

enum { COMES_CLOSER = 2, BACKS_OFF };                        /* its states; 4: it jumps back, 5: it attacks */

#define swordsman_goes_right obj.v1
#define swordsman_attacks obj.v2                             /* counts them */
#define swordsman_waits obj.v3

static void walks_again(u8 x, u8 state)
{
    if (--swordsman_waits[x] != 0) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
}

/* A step with each new picture. `table`: the two animations (`at`: 0 or 2), and how far to each side. */
void swordsman_steps(u8 x, u8 at, u16 table)
{
    if (!animate(x, rd16(table + at))) return;
    obj.speed_x[x] = rd(table + 4 + swordsman_goes_right[x]);
    object_moves_x(x);
}

/* On the ground before a leap. */
void swordsman_crouches(u8 x)
{
    if (--swordsman_waits[x] == 0) obj.step[x]++;
}

/* On the ground after a jump. */
void swordsman_comes_on(u8 x)
{
    walks_again(x, COMES_CLOSER);
}

/* On the ground after a strike from the air. */
void swordsman_backs_off(u8 x)
{
    walks_again(x, BACKS_OFF);
}

/* Running or from the air; `times`: how long it will walk after that. */
void swordsman_chooses_attack(u8 x, u16 times)
{
    enum { SLASHES = 1 };                                    /* obj.step; 2: it leaps */

    swordsman_attacks[x]++;
    obj.timer[x] = rd(times + (swordsman_attacks[x] & 3));
    swordsman_goes_right[x] = way_to_hero(x) & 1;
    random_next(NULL);
    obj.step[x] = SLASHES + (game.random & 1);
}

/* `speeds`: so that it comes down on the hero, for every 32 pixels they are away. */
void swordsman_leaps(u8 x, u16 speeds)
{
    obj.step[x]++;
    set_speed_x(x, nth(speeds, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0480);
    if (swordsman_goes_right[x]) turn_speed_x(x);
}

/* Its shadow: the picture it had (obj.timer), seen in every fourth of 16 frames. */
void swordsman_shadow_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.v1[x] = 0x10;
        return;
    }
    if (--obj.v1[x] == 0) {
        object_clear(x);
        return;
    }
    obj.picture[x] = obj.v1[x] & 3 ? 0 : obj.timer[x];
}

/* ---- the miniboss ---- */

enum { MINIBOSS_BACKS_OFF = 3, MINIBOSS_DIES = 5 };          /* its states; 2: it comes closer, 4: it attacks */
enum { DEAD = 0x80 };                                        /* obj.traits */

#define miniboss_waits obj.v1                                /* frames until it attacks */
#define miniboss_rests obj.v3                                /* counts its waits and */
#define miniboss_attacks obj.v4                              /* its attacks */
#define miniboss_again obj.v7                                /* so many more in a row */

void miniboss_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= MINIBOSS_DIES || !(obj.traits[x] & DEAD)) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = MINIBOSS_DIES;
    obj.step[x] = 0;
}

/* The next of eight. */
void miniboss_chooses_attack(u8 x, u16 attacks)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    random_next(NULL);
    miniboss_again[x] = game.random & 3;
    obj.step[x] = rd(attacks + (miniboss_attacks[x] & 7));
    miniboss_attacks[x]++;
}

void miniboss_backs_off(u8 x, u16 waits)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = MINIBOSS_BACKS_OFF;
    miniboss_rests[x]++;
    miniboss_waits[x] = rd(waits + (miniboss_rests[x] & 3));
}
