/* The spear guards of stage 5': in pink armor, with a spear longer than themselves (enemies/spear_guard.c has what
 * the guards of three stages share). One walks up and down in the ruins until the hero is at its height, then keeps
 * them at the length of its spear: it thrusts, runs at them, or blocks what they throw from far away. With the hero
 * straight above or below it follows them and stabs up or down. In one of the brick halls there are four that stay
 * where they are and do nothing but stab. Beaten, one goes up in flames.
 *
 * The spear is an object of its own in the next slot: nothing to be seen, only the box that hurts and can be hit. */
#include "objects.h"

enum { GUARD = 0x2F, SPEAR, SMALL_FLAMES = 0x9C };           /* kinds */
/* its states; 2 and 3: it walks up and down, 6: it thrusts, 0xA: it runs at the hero */
enum { LOOKS_ABOUT = 3, COMES_CLOSER, BACKS_OFF, UNDER_OR_OVER = 7, STABS, BLOCKS };
/* how it can walk: so many animations with their speeds */
enum { PACING, KEEPING_LENGTH, UNDER_HERO, LOOKING };

#define guard_ticks obj.timer                                /* (nobody reads them) */
#define guard_turns_in obj.v1                                /* frames */
#define guard_waits obj.v2                                   /* frames until its next attack */
#define guard_goes_right obj.v4                              /* the way it walks: not always where the hero is */
#define guard_stabs_down obj.v5
#define guard_dies_in obj.v8

static void goes_over_to(u8 x, u8 state)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
}

/* As animate and animation_ended, but with both answers. */
static bool animate_until(u8 x, u16 pictures, bool *ended)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, ended);
}

void spear_guard_s5x_works(u8 x)
{
    guard_ticks[x]++;
    face_hero_in_states(x, 0xC9C0);
    spear_guard_dies_when_beaten(x);
    /* 0 spear_guard_s5x_set_up, 1 spear_guard_s5x_lands, 2 spear_guard_s5x_paces, 3 spear_guard_s5x_looks_about,
     * 4 spear_guard_s5x_comes_closer, 5 spear_guard_s5x_backs_off, 6 spear_guard_s5x_thrusts,
     * 7 spear_guard_s5x_stays_under, 8 spear_guard_s5x_stabs, 9 spear_guard_s5x_blocks,
     * 0xA spear_guard_s5x_runs_at_hero, 0xB spear_guard_s5x_dies */
    run_nth(0xCA09, obj.state[x], x);
}

void spear_guard_s5x_set_up(u8 x)
{
    object_set_up(x, NULL);
    guard_turns_in[x] = 0xB0;
    guard_waits[x] = 0x40;
    object_clear(x + 1);
    object_make(SPEAR, x, x + 1);
    if (obj.param[x] == 0) return;
    guard_stabs_down[x] = way_to_hero(x) >> 1;               /* one of those that only stab */
    obj.state[x] = STABS;
}

void spear_guard_s5x_lands(u8 x)
{
    if (fall_and_probe(0x10, x, NULL)) goes_over_to(x, obj.state[x] + 1);
}

/* ---- up and down ---- */

static void walks_up_and_down(u8 x, u8 how)
{
    spear_guard_s5x_steps(how, x);
    spear_guard_meets_hero(x);
    obj.left[x] = guard_goes_right[x];
    if (--guard_turns_in[x] != 0) return;
    guard_turns_in[x] = 0xB0;
    guard_goes_right[x] ^= 1;
}

void spear_guard_s5x_paces(u8 x)
{
    walks_up_and_down(x, PACING);
}

void spear_guard_s5x_looks_about(u8 x)
{
    walks_up_and_down(x, LOOKING);
}

/* A step with each new picture. */
void spear_guard_s5x_steps(u8 how, u8 x)
{
    enum { WALKS = 0xCAA9 };                                 /* an animation and a speed each */
    u16 its = WALKS + (u8)(how << 2);

    SET16(arg[0], rd16(its));
    set_speed_x(x, rd16(its + 2));
    if (!animate(x, PTR(arg[0]))) return;
    spear_guard_stops_short(x);
    if (guard_goes_right[x] != 0) turn_speed_x(x);
    spear_guard_s5x_minds_edge(x);
}

void spear_guard_s5x_minds_edge(u8 x)
{
    arg[4] = 0x10;
    walks_until_wall(x);
}

/* ---- against the hero ---- */

static void keeps_length(u8 x, u8 goes_right)
{
    spear_guard_s5x_steps(KEEPING_LENGTH, x);
    guard_goes_right[x] = goes_right;
    spear_guard_attacks_in_time(x, 0xCBD7);
    spear_guard_loses_hero(x);
}

void spear_guard_s5x_comes_closer(u8 x)
{
    if (distance_x(x, NULL) < 0x64) obj.state[x] = BACKS_OFF;
    keeps_length(x, obj.left[x]);
}

void spear_guard_s5x_backs_off(u8 x)
{
    if (distance_x(x, NULL) >= 0x78) obj.state[x] = COMES_CLOSER;
    keeps_length(x, obj.left[x] ^ 1);
}

void spear_guard_s5x_thrusts(u8 x)
{
    enum { SPEAR_IS_OUT = 7 };                               /* a picture */
    bool ended;

    bool changed = animate_until(x, 0xCC1C, &ended);
    if (ended) {
        goes_over_to(x, COMES_CLOSER);
        return;
    }
    if (!changed || obj.picture[x] != SPEAR_IS_OUT) return;
    play_sound(0x1F);
    obj.speed_x[x] = rd(0xCC1A + obj.left[x]);
    spear_guard_s5x_minds_edge(x);
}

/* Or over the hero. */
void spear_guard_s5x_stays_under(u8 x)
{
    spear_guard_s5x_steps(UNDER_HERO, x);
    guard_goes_right[x] = obj.left[x];
    spear_guard_stabs_in_time(x);
    if (distance_x(x, NULL) >= 0x48) goes_over_to(x, LOOKS_ABOUT);
}

/* One that stands on a ledge does it again and again. */
void spear_guard_s5x_stabs(u8 x)
{
    enum { SPEAR_IS_UP = 0x26, SPEAR_IS_DOWN = 0x2D };       /* pictures */
    bool ended;

    bool changed = animate_until(x, nth(0xCC9F, guard_stabs_down[x]), &ended);
    if (ended) {
        if (obj.param[x] != 0) return;
        obj.state[x] = UNDER_OR_OVER;
        guard_waits[x] = rd(0xCC9B + (chance_from_objects(x, changed) & 3));
        return;
    }
    if (changed && (obj.picture[x] == SPEAR_IS_UP || obj.picture[x] == SPEAR_IS_DOWN)) play_sound(0x1F);
}

/* It holds the spear before itself; no weapon hurts it then. */
void spear_guard_s5x_blocks(u8 x)
{
    enum { STOPS_WEAPONS = 3 };                              /* obj.class */

    obj.class[x] |= STOPS_WEAPONS;
    if (!animation_ended(x, 0xCD02)) return;
    obj.class[x] &= ~STOPS_WEAPONS;
    goes_over_to(x, BACKS_OFF);
}

/* Its strongest attack. */
void spear_guard_s5x_runs_at_hero(u8 x)
{
    enum { STARTS = 0x0C, CRIES = 0x0E };                    /* pictures; it moves with the first two */
    bool ended;
    u8 spear = x + 1;

    obj.harm[spear] = 3;
    bool changed = animate_until(x, 0xCD80, &ended);
    if (ended) {
        obj.harm[spear] = 2;
        goes_over_to(x, COMES_CLOSER);
        return;
    }
    if (!changed) return;
    if (obj.picture[x] == CRIES) play_sound(0x1A);
    u8 stride = obj.picture[x] - STARTS;
    if (stride >= 2) return;
    set_speed_x(x, rd16(0xCD78 + 4 * stride + (u8)(obj.left[x] << 1)));
    spear_guard_s5x_minds_edge(x);
}

/* It burns: a flame at each of eight moments. */
void spear_guard_s5x_dies(u8 x)
{
    enum { FLAMES = 8, WHEN = 0xCDF6, WHERE = 0xCDFE };
    u8 flame, n = 0;

    obj.palette[x] = 0x8F;
    animate(x, 0xCDBC);
    if (--guard_dies_in[x] == 0) {
        object_clear(x);
        return;
    }
    while (guard_dies_in[x] != rd(WHEN + n)) {
        if (++n >= FLAMES) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&flame, NULL)) return;
    object_make(SMALL_FLAMES, x, flame);
    play_sound(0x15);
    obj.speed_x[flame] = rd(WHERE + (n << 1));
    obj.speed_y[flame] = rd(WHERE + 1 + (n << 1));
    object_moves(flame);
}

/* ---- the spear ---- */

void spear_guard_s5x_spear_works(u8 x)
{
    enum { BOXES = 0xCE70, PICTURES_WITH_BOX = 0x2D, HIT_BY_WEAPON = 2 };
    u8 guard = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.hit_by[x] >= HIT_BY_WEAPON) {
        play_sound(0x12);
        obj.v11[x] = 5;                                      /* it can't be hit for so many frames */
    }
    copy_place_from(x, guard);
    u8 picture = obj.picture[guard] - 1;
    if (picture >= PICTURES_WITH_BOX) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u16 box = BOXES + (u8)(picture << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    obj.left[x] = obj.left[guard];
    obj.side[x] = obj.side[guard];
    if (obj.kind[guard] != GUARD) object_clear(x);
}
