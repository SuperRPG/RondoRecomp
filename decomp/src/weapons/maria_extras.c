/* What else Maria has: a double of hers that leaps out and punches, for a secret order on the pad; stars at her feet
 * when she jumps in the air; and the key, which a dove carries for her. The key's item crash does nothing, as
 * Richter's. */
#include "crashes.h"

/* ---- the double ---- */

enum { DOUBLE_LEAPS = 0x11, DOUBLE_HOPS_BACK = 0x12 };       /* its pictures */
enum { MARIA_PUNCHED = 0x46, MARIA_PUNCHES = 0x47 };         /* and hers; */
enum { DOUBLE_FROM_HER = -0x34 };                            /* so far before each of those is the double's */

u8 maria_double_works(void)
{
    /* 0 maria_double_leaps_out, 1 maria_double_comes, 2 maria_double_punches, 3 maria_double_leaves */
    return run_state(0xCE77);
}

void maria_double_leaps_out(void)
{
    u8 x = game.self;
    maria_weapon_faces(x);
    maria_weapon_at_hero(x);
    speed_x_nth(3, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    set_box(x, 0x0F, 6);
    set_box_middle(x, 0x0F, 3);
    strikes_as(x, AS_CRASH);
    maria_weapon_starts(0, x);
    obj.picture[x] = DOUBLE_LEAPS;
}

/* Until Maria herself begins to punch. */
void maria_double_comes(void)
{
    u8 x = game.self;
    if (obj.state[HERO] != FIST) {
        object_clear(x);
        return;
    }
    maria_weapon_moves(x);
    if (obj.picture[HERO] == MARIA_PUNCHES) {
        weapon_stops_x(x);
        object_next_state(x);
    }
    maria_double_picture(x);
}

void maria_double_punches(void)
{
    u8 x = game.self;
    if (obj.state[HERO] != FIST) {
        object_clear(x);
        return;
    }
    maria_weapon_moves(x);
    maria_double_picture(x);
    if (obj.picture[HERO] != MARIA_PUNCHED) return;
    obj.wait[x] = 0x20;
    speed_x_nth(5, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    speed_y_nth(3, x, MARIA_SPEEDS_Y);
    set_pull(x, 0x0024);
    obj.side[x] = 0;
    object_next_state(x);
}

void maria_double_leaves(void)
{
    u8 x = game.self;
    if (--obj.wait[x] == 0) {
        object_clear(x);
        return;
    }
    maria_weapon_moves(x);
    weapon_falls(x);
    obj.picture[x] = DOUBLE_HOPS_BACK;
    maria_weapon_flickers(x);
}

/* It does what she does, and is seen every other frame. */
void maria_double_picture(u8 x)
{
    obj.picture[x] = game.frame & 1 ? obj.picture[HERO] + DOUBLE_FROM_HER : 0;
}

/* ---- the stars of her jump in the air: four of them ---- */

enum { STARS = 0x0B, STAR_TWINKLES = 0x14, STAR_SPEEDS = 0xDD74 };

u8 jump_star_works(void)
{
    u8 x = game.self;
    if (obj.state[x] != 0) {
        weapon_falls(x);
        maria_weapon_moves(x);
        if (weapon_act_ended(x, MARIA_WEAPON_ACTS)) object_clear(x);
        return x;
    }
    maria_weapon_faces(x);
    put_at_hero(x, -4, 0x17);
    u16 speeds = STAR_SPEEDS + (u8)((x - STARS) << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    turn_speed_x_if_left(x);
    set_pull(x, 0x0022);
    maria_weapon_starts(STAR_TWINKLES, x);
    obj.wait[x] += x - STARS;
    return x;
}

/* ---- the key ---- */

enum { KEY_IN_CLAWS = 0x13, KEY_IN_HAND = 0x2A };            /* pictures */

#define carried_by obj.timer                                 /* the dove's slot */

/* A door that it opens sets hero.key_used (each door does it itself), and it is gone. If the dove is back without that,
 * a question mark comes over Maria's head. */
u8 dove_key_works(void)
{
    u8 x = game.self;
    u8 dove = carried_by[x];
    if (obj.kind[dove] != 0) {
        obj.sheet[x] = 3;
        obj.picture[x] = KEY_IN_CLAWS;
        set_x(x, AT_X(dove));
        set_y(x, AT_Y(dove) + 7);
        obj.behind[x] = obj.behind[dove];
        obj.left[x] = obj.left[dove];
        obj.box_y[x] = 6;
        set_box(x, 8, 8);
        strikes_as(x, AS_ANIMAL);
        if (hero.key_used == 0) return x;
    }
    if (hero.key_used != 0) game.subweapon = 0;
    else hero_wonders();
    hero.key_used = 0;
    object_clear(x);
    return x;
}

u8 maria_key_crash_works(void)
{
    u8 x = game.self;
    u8 maria = obj.picture[HERO];
    if (obj.state[x] == 0) {
        if (obj.state[HERO] == HURT) {
            object_clear(x);
            return x;
        }
        if (maria != MARIA_LIFTS_HAND) return x;
        object_next_state(x);
        obj.sheet[x] = 1;
        obj.picture[x] = KEY_IN_HAND;
    }
    if (maria == MARIA_LIFTS_HAND) {
        maria_weapon_faces(x);
        put_at_hero(x, 9, -0x0F);
    } else if (maria == MARIA_HAND_UP || maria == MARIA_HAS_CALLED) {
        put_at_hero(x, 7, -0x14);
        maria_weapon_faces(x);
    } else {
        hero_wonders();
        object_clear(x);
    }
    return x;
}
