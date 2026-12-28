/* The iron baskets that hang from the ceiling in stage 2's castle, each on a chain of seven links. A weapon that hits
 * one sets it swinging, away from the hero, less and less until it hangs still; and the flying eye that sleeps in one
 * of them wakes (eye_s2.c). The chain is in the slots before the basket's: each link hangs on the one before it, and
 * the basket on the last. */
#include "objects.h"

enum { CHAIN_LINK = 0xC8, LINKS = 7 };                       /* a kind, and how many */
enum { DOWN = 0x40 };                                        /* an angle: 0 is right, $80 left */
enum { ANGLES = 0xB1D0, ANGLES_KEPT = 0x20 };                /* of the last frames, the newest first */

#define basket_angle obj.timer
#define basket_angle_part obj.v1
#define basket_speed obj.v2                                  /* of the angle */
#define basket_speed_part obj.v3
#define basket_speed_before obj.v4
#define basket_pull obj.v5                                   /* how fast it is pulled back to the middle */
#define basket_is_right obj.v6
#define link_number obj.v1

/* ---- the basket ---- */

static void basket_set_up(u8 x)
{
    object_set_up(x, NULL);
    basket_angle[x] = DOWN;
    for (int n = 0; n < ANGLES_KEPT; n++) wr(ANGLES + n, DOWN);
    for (int n = 0; n < LINKS; n++) {
        u8 link = x - LINKS + n;
        object_clear(link);
        object_make(CHAIN_LINK, x, link);
        link_number[link] = n;
    }
}

void eye_basket_works(u8 x)
{
    if (obj.state[x] == 0) {
        basket_set_up(x);
        return;
    }
    copy_place_from(x, x - 1);
    obj.speed_y[x] = 8;
    object_moves_y(x);
    SET16(tmp[0], 0x0800);
    set_speed_by_angle(basket_angle[x], x);
    object_moves(x);
    if (obj.hit_by[x] != 0) {
        play_sound(0x12);
        obj.v11[x] = 0x20;
        basket_speed[x] += rd(0xB17E + (way_to_hero(x) & 1));
        basket_pull[x] = 0x0A;
    }
    eye_basket_keeps_angle(x);
    eye_basket_pull_weakens(x);
    eye_basket_brakes_in_middle(x);
    basket_speed_before[x] = basket_speed[x];
    add_pair(&basket_angle[x], &basket_angle_part[x], basket_speed[x] << 8 | basket_speed_part[x]);
    eye_basket_stays_below(x);
    int pull = basket_angle[x] < DOWN ? basket_pull[x] : -basket_pull[x];
    add_pair(&basket_speed[x], &basket_speed_part[x], pull);
}

/* For the chain. */
void eye_basket_keeps_angle(u8 x)
{
    for (int n = ANGLES_KEPT - 1; n > 0; n--) wr(ANGLES + n, rd(ANGLES + n - 1));
    wr(ANGLES, basket_angle[x]);
}

/* Each time it turns back. */
void eye_basket_pull_weakens(u8 x)
{
    bool turned = (basket_speed[x] ^ basket_speed_before[x]) & 0x80;
    if (turned && basket_pull[x] != 1) basket_pull[x]--;
}

/* Each time it comes through the middle it loses a quarter of its speed. */
void eye_basket_brakes_in_middle(u8 x)
{
    bool is_right = basket_angle[x] < DOWN;
    if (is_right == (basket_is_right[x] != 0)) return;
    basket_is_right[x] ^= 1;
    s16 speed = basket_speed[x] << 8 | basket_speed_part[x];
    speed -= speed >> 2;
    set_pair(&basket_speed[x], &basket_speed_part[x], speed);
    if (speed == 0) basket_pull[x] = 0;
}

/* It swings no higher than level with where it hangs. */
void eye_basket_stays_below(u8 x)
{
    enum { LEFT = 0x80, HIGHER_ON_THE_RIGHT = 0xC0 };
    if (basket_angle[x] < LEFT) return;
    basket_angle[x] = basket_angle[x] < HIGHER_ON_THE_RIGHT ? LEFT : 0;
    basket_speed[x] = 0;
    basket_speed_part[x] = 0;
}

/* ---- the chain: its links follow the basket's swinging, the upper ones later than the lower ones ---- */

void basket_chain_works(u8 x)
{
    enum { HEIGHTS = 0xB199, LATER_BY = 0xB1C8 };
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_y[x] = rd(HEIGHTS + link_number[x]);
        object_moves_y(x);
        return;
    }
    obj.timer[x] = rd(ANGLES + rd(LATER_BY + link_number[x]));
    if (link_number[x] == 0) return;                         /* it is fixed to the ceiling */
    copy_place_from(x, x - 1);
    SET16(tmp[0], 0x0800);
    set_speed_by_angle(obj.timer[x], x);
    object_moves(x);
}
