/* Maria's egg. It drops out of her hand, lies on the ground, cracks, and six doves fly up out of it.
 * In the item crash she holds it over her head till it breaks: eight white doves rise out of it in a ring round a red
 * one, which widens slowly over her, and then all swoop off forward together. */
#include "crashes.h"

enum { EGG_DOVE = 0x14, CRASH_DOVE = 0x17 };                 /* kinds */
enum { DOVE_FLAPS = 0, EGG_CRACKS = 0x0B };                  /* acts */
enum { EGG = 0x2D, BROKEN_EGG = 0x30 };                      /* pictures */
enum { DOVES = SUBWEAPONS + 1, EGG_DOVES = 6, CRASH_DOVES = 9 };

/* ---- the egg ---- */

static void egg_drops(u8 x)
{
    maria_weapon_faces(x);
    put_at_hero(x, 2, -2);
    set_box(x, 5, 8);
    strikes_as(x, AS_ANIMAL);
    speed_x_nth(9, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    speed_y_nth(7, x, MARIA_SPEEDS_Y);
    set_pull(x, 0x0024);
    obj.sheet[x] = 1;
    obj.picture[x] = EGG;
    object_next_state(x);
}

static bool egg_lands(u8 x)
{
    bool in_the_air;

    if (obj.y_page[x] == 0xFF || (s8)obj.speed_y[x] < 0) return false;
    weapon_ground_below(8, x, &in_the_air);
    if (in_the_air || !weapon_in_free_cell(0, x)) return false;
    u8 ground = weapon_ground_below(8, x, NULL);
    obj.y[x] -= tmp[2];
    weapon_stops(x);
    obj.y_part[x] = 0;
    if (ground & SOFT) speed_y_nth(0x0E, x, MARIA_SPEEDS_Y);  /* sinks in */
    maria_weapon_starts(EGG_CRACKS, x);
    return true;
}

static void egg_falls(u8 x)
{
    weapon_falls(x);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    if (!egg_lands(x) && !weapon_no_wall(rd(0xCA6D + obj.left[x]), x, 0)) weapon_stops_x(x);
}

static void egg_cracks(u8 x)
{
    if (!weapon_act_ended(x, MARIA_WEAPON_ACTS)) return;
    u8 dove = x;
    do {
        object_clear(++dove);
        set_x(dove, AT_X(SUBWEAPONS));
        set_y(dove, AT_Y(SUBWEAPONS));
        obj.kind[dove] = EGG_DOVE;
        obj.behind[dove] = obj.behind[SUBWEAPONS];
    } while (dove != DOVES + EGG_DOVES - 1);
    obj.picture[x] = BROKEN_EGG;
    obj.wait[x] = 0x20;
    object_next_state(x);
}

u8 egg_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        egg_drops(x);
        return x;
    }
    maria_weapon_moves(x);
    if (obj.state[x] == 1) egg_falls(x);
    else if (obj.state[x] == 2) egg_cracks(x);
    else if (--obj.wait[x] == 0) object_clear(x);
    return x;
}

/* Each goes another way, all of them curving up. */
u8 egg_dove_works(void)
{
    u8 x = game.self;
    if (obj.state[x] != 0) {
        weapon_act_step(x, MARIA_WEAPON_ACTS);
        maria_weapon_moves(x);
        weapon_falls(x);
        if (obj.y_page[x] == 0xFF) object_clear(x);
        return x;
    }
    u8 n = x - DOVES;
    obj.left[x] = rd(0xD16A + n);
    set_pull(x, -0x0030);
    set_speed_y(x, rd(0xD176 + n) << 8 | rd(0xD170 + n));
    speed_x_nth(rd(0xD17C + n), x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    egg_dove_starts(x);
    return x;
}

void egg_dove_starts(u8 x)
{
    set_box(x, 6, 4);
    obj.box_x[x] = -4;
    strikes_as(x, AS_WHIP);
    maria_weapon_starts(DOVE_FLAPS, x);
}

/* ---- the item crash ---- */

#define doves_out obj.timer

u8 egg_crash_works(void)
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
        obj.picture[x] = EGG;
    }
    if (maria == MARIA_LIFTS_HAND) {
        maria_weapon_faces(x);
        put_at_hero(x, 9, -0x11);
        return x;
    }
    if (maria == MARIA_HAS_CALLED) {
        if (doves_out[x] == 0) {
            for (int dove = DOVES; dove < DOVES + CRASH_DOVES; dove++) {
                obj.kind[dove] = CRASH_DOVE;
                obj.y[dove] = obj.y[x];
                obj.x[dove] = obj.x[x];
            }
            doves_out[x]++;
        }
        obj.picture[x] = BROKEN_EGG;
    } else if (maria != MARIA_HAND_UP) {
        object_clear(x);
        return x;
    }
    put_at_hero(x, 7, -0x17);
    maria_weapon_faces(x);
    return x;
}

u8 egg_crash_dove_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        maria_weapon_faces(x);
        u8 n = x - DOVES;
        set_pull(x, 0x0006);
        set_speed_y(x, rd(0xDCF8 + n) << 8 | rd(0xDCEF + n));
        set_speed_x(x, rd(0xDD0A + n) << 8 | rd(0xDD01 + n));
        if (n == CRASH_DOVES - 1) obj.palette[x] = 0x85;     /* the red one, in the middle */
        egg_dove_starts(x);
        return x;
    }
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    maria_weapon_moves(x);
    weapon_falls(x);
    if (obj.state[x] == 1) {
        if (obj.picture[HERO] == MARIA_HAS_CALLED) return x;
        weapon_stops_y(x);
        speed_x_nth(0, x, MARIA_SPEEDS_X);
        turn_speed_x_if_left(x);
        speed_y_nth(0x10, x, MARIA_SPEEDS_Y);
        set_pull(x, -0x0010);
        object_next_state(x);
        return x;
    }
    if (outside_by(x, 0x10)) object_clear(x);
    return x;
}
