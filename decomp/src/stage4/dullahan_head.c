/* The Dullahan's head (dullahan.c). It throws the head up; there it turns into a green ghost that flies after the hero
 * for a while and then back to the knight, or it screams until the hall shakes, and drops back. When the knight is
 * beaten in between, the head falls and burns. The last time it bursts up there into seven blue fireballs. */
#include "dullahan.h"

enum { TURNS = 0xB972, GHOST = 0xB9FA };                     /* animations */
enum { HERO_IS_RIGHT = 1 };                                  /* way_to_hero */

#define flight_angle obj.timer
#define frames_left obj.v1
#define turns_around_in obj.v2                               /* frames until it faces the other way */

/* the states of the one that flies */
enum { SCREAMS_THERE = 5, BURNS = 7 };

static void starts_animation(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* From above the knight's shoulders. */
static void head_is_thrown_up(u8 x, u8 frames)
{
    object_set_up(x, NULL);
    obj.speed_y[x] = -40;
    object_moves_y(x);
    frames_left[x] = frames;
    set_speed_y(x, -0x0600);
}

/* True when it has turned in the air for as long as it should. */
static bool head_has_flown(u8 x)
{
    animate(x, TURNS);
    object_moves_y(x);
    gravity_to_limit(x);
    return --frames_left[x] == 0;
}

/* It falls slowly, smoking. */
void dullahan_head_burns(u8 x)
{
    u8 smoke;

    if (--frames_left[x] == 0) {
        object_clear(x);
        return;
    }
    if ((game.frame & 3) != 0) return;
    animate(x, TURNS);
    gravity_to_limit(x);
    object_moves_y(x);
    if ((game.frame & 7) != 0 || !free_slot_from_30(&smoke, NULL)) return;
    object_make(SMOKE, x, smoke);
    obj.speed_y[smoke] = -16;
    object_moves_y(smoke);
}

/* ---- the head that comes back ---- */

void dullahan_head_works(u8 x)
{
    dullahan_head_is_lost(x);
    /* 0 dullahan_head_set_up, 1 dullahan_head_flies_up, 2 dullahan_head_changes, 3 dullahan_head_chases,
       4 dullahan_head_goes_back, 5 dullahan_head_screams, 6 dullahan_head_drops_back, 7 dullahan_head_burns */
    run_nth(0xB8E1, obj.state[x], x);
}

void dullahan_head_is_lost(u8 x)
{
    if (obj.state[x] == 0 || obj.state[x] >= BURNS || !(obj.traits[DULLAHAN_SLOT] & DEAD)) return;
    set_speed_y(x, 0);
    obj.side[x] = 0;
    starts_animation(x);
    obj.palette[x] |= FLICKERS;
    obj.picture[x] = 0x1E;
    frames_left[x] = 0x60;
    obj.state[x] = BURNS;
}

void dullahan_head_set_up(u8 x)
{
    head_is_thrown_up(x, 0x30);
}

void dullahan_head_flies_up(u8 x)
{
    if (!head_has_flown(x)) return;
    starts_animation(x);
    obj.state[x]++;
    if (obj.param[x] == 0) return;
    play_sound(0xCF);
    obj.state[x] = SCREAMS_THERE;
}

/* Into the ghost. */
void dullahan_head_changes(u8 x)
{
    if (!animation_ended(x, 0xB9B7)) return;
    flight_angle[x] = angle_to_hero(x);
    SET16(tmp[0], 0x0180);
    set_speed_by_angle(flight_angle[x], x);
    starts_animation(x);
    frames_left[x] = 0xC0;
    obj.state[x]++;
}

static void flies_on(u8 x)
{
    SET16(tmp[0], 0x01C0);
    set_speed_by_angle(flight_angle[x], x);
    object_moves(x);
}

static u8 turned_towards(u8 x, u8 wanted, u8 step)
{
    tmp[2] = wanted;
    tmp[0] = step;
    tmp[1] = flight_angle[x];
    return turn_angle_towards();
}

void dullahan_head_chases(u8 x)
{
    dullahan_head_faces_hero(x);
    flies_on(x);
    flight_angle[x] = turned_towards(x, angle_to_hero(x), 2) & 0xFE;
    if (--frames_left[x] != 0) return;
    frames_left[x] = 0xF0;
    obj.state[x]++;
}

void dullahan_head_faces_hero(u8 x)
{
    if (turns_around_in[x] != 0) {
        if (--turns_around_in[x] == 0) obj.left[x] ^= 1;
        return;
    }
    if ((way_to_hero(x) & HERO_IS_RIGHT) != obj.left[x]) {
        turns_around_in[x] = 5;
        obj.picture[x] = 0x2C;                               /* from the front */
        return;
    }
    animate(x, GHOST);
}

/* so many pixels it may still be away from where it belongs */
enum { NEAR = 4, SHOULDERS = 0x18 };
static bool is_near(u8 page, u8 at, u8 to_page, u8 to, int above)
{
    return (u16)((page << 8 | at) - (to_page << 8 | to) + above + NEAR) < 2 * NEAR;
}

/* To the knight's shoulders; but it is gone after a time in any case. */
void dullahan_head_goes_back(u8 x)
{
    animate(x, GHOST);
    obj.left[x] = (s8)obj.speed_x[x] < 0 ? 0 : 1;
    flies_on(x);
    tmp[8] = obj.x[DULLAHAN_SLOT];
    tmp[9] = obj.x_page[DULLAHAN_SLOT];
    int shoulders = (obj.y_page[DULLAHAN_SLOT] << 8 | obj.y[DULLAHAN_SLOT]) - SHOULDERS;
    tmp[0xA] = shoulders;
    tmp[0xB] = shoulders >> 8;
    flight_angle[x] = turned_towards(x, angle_to_point(x), 4) & 0xFC;
    if (--frames_left[x] == 0) {
        object_clear(x);
        return;
    }
    if (is_near(obj.x_page[x], obj.x[x], obj.x_page[DULLAHAN_SLOT], obj.x[DULLAHAN_SLOT], 0)
        && is_near(obj.y_page[x], obj.y[x], obj.y_page[DULLAHAN_SLOT], obj.y[DULLAHAN_SLOT], SHOULDERS)) {
        object_clear(x);
    }
}

void dullahan_head_screams(u8 x)
{
    if (!animation_ended(x, 0xBAFC)) return;
    frames_left[x] = 0x17;
    set_speed_y(x, 0);
    obj.state[x]++;
}

void dullahan_head_drops_back(u8 x)
{
    animate(x, TURNS);
    gravity_to_limit(x);
    object_moves_y(x);
    if (--frames_left[x] == 0) object_clear(x);
}

/* ---- the last time ---- */

void last_head_works(u8 x)
{
    obj.timer[x]++;
    /* 0 last_head_set_up, 1 last_head_flies_up, 2 last_head_bursts, 3 dullahan_head_burns */
    run_nth(0xBCBD, obj.state[x], x);
}

void last_head_set_up(u8 x)
{
    head_is_thrown_up(x, 0x28);
}

void last_head_flies_up(u8 x)
{
    if (head_has_flown(x)) obj.state[x]++;
}

void last_head_bursts(u8 x)
{
    if (!animation_ended(x, 0xBD2F)) return;
    last_head_makes_fireballs(x);
    play_sound(0x25);
    obj.side[x] = 0;
    starts_animation(x);
    obj.palette[x] |= FLICKERS;
    frames_left[x] = 0x60;
    set_speed_y(x, 0);
    obj.state[x]++;
}

void last_head_makes_fireballs(u8 x)
{
    enum { FIREBALLS = 7 };
    for (u8 n = 0; n < FIREBALLS; n++) {
        u8 fireball = FIREBALL_SLOT + n;
        object_clear(fireball);
        object_make(HEAD_FIREBALL, x, fireball);
        obj.param[fireball] = n;
    }
}

/* Straight on, each its own way. */
void head_fireball_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xBDB7);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    SET16(tmp[0], 0x0380);
    set_speed_by_angle(rd(0xBDA1 + obj.param[x]), x);
}
