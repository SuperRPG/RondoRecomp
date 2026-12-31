/* The spear guard of stage 3 (enemies/spear_guard.c has what the stages share). It walks up and down until the hero
 * is at its height, then keeps them at the length of its spear: it thrusts, runs at them, or blocks what they throw.
 * With the hero right above or below it follows them and stabs up or down. */
#include "objects.h"
#include "../level/status_bar.h"

enum { SPEAR_GUARD = 0x24, SPEAR, SMALL_FLAMES = 0x9C };     /* kinds */
enum { LOOKS_ABOUT = 3, COMES_CLOSER, BACKS_OFF, UNDER_OR_OVER = 7 };    /* its states */
enum { FEET = 4 };                                           /* its places for probe_level */
enum { SPEAR_SWISHES = 0x1F, LONG_SWISH = 0x1A, SPEAR_CLANGS = 0x12, FLAMES_CRACKLE = 0x15 };          /* sounds */

#define guard_frames obj.timer                               /* counts them */
#define guard_turns_in obj.v1                                /* frames */
#define guard_waits obj.v2                                   /* frames until its next attack */
#define guard_goes_back obj.v4                               /* the way it walks: not where the hero is */
#define guard_stabs_down obj.v5
#define guard_dies_in obj.v8
#define cannot_be_hit obj.v11                                /* for so many frames */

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

void spear_guard_s3_works(u8 x)
{
    guard_frames[x]++;
    face_hero_in_states(x, 0xC00F);
    spear_guard_dies_when_beaten(x);
    spear_guard_s3_acts(x);
}

void spear_guard_s3_acts(u8 x)
{
    /* 0 spear_guard_s3_set_up, 1 spear_guard_s3_lands, 2 spear_guard_s3_paces, 3 spear_guard_s3_looks_about,
       4 spear_guard_s3_comes_closer, 5 spear_guard_s3_backs_off, 6 spear_guard_s3_thrusts,
       7 spear_guard_s3_stays_under, 8 spear_guard_s3_stabs, 9 spear_guard_s3_blocks,
       10 spear_guard_s3_runs_at_hero, 11 spear_guard_s3_dies */
    run_nth(0xC058, obj.state[x], x);
}

void spear_guard_s3_set_up(u8 x)
{
    u8 spear = x + 1;

    object_set_up(x, NULL);
    guard_turns_in[x] = 0xB0;
    guard_waits[x] = 0x40;
    object_clear(spear);
    object_make(SPEAR, x, spear);
}

/* Not while the stage's name is there. */
void spear_guard_s3_lands(u8 x)
{
    enum { NAME_PICTURE = 4 };

    if (obj.picture[STAGE_NAME] == NAME_PICTURE) return;
    if (fall_and_probe(FEET, x, NULL)) goes_over_to(x, obj.state[x] + 1);
}

/* ---- it walks up and down ---- */

enum { STROLL, STALK, FOLLOW, SEARCH };                      /* ways to walk: spear_guard_s3_steps */

static void walks_up_and_down(u8 x, u8 how)
{
    spear_guard_s3_steps(how, x);
    spear_guard_meets_hero(x);
    obj.left[x] = guard_goes_back[x];
    if (--guard_turns_in[x] != 0) return;
    guard_turns_in[x] = 0xB0;
    guard_goes_back[x] ^= 1;
}

void spear_guard_s3_paces(u8 x)
{
    walks_up_and_down(x, STROLL);
}

/* A step with each new picture. */
void spear_guard_s3_steps(u8 how, u8 x)
{
    enum { WAYS = 0xC0ED };                                  /* for each its animation, and how far a step goes */

    u16 way = WAYS + (u8)(how << 2);
    set_speed_x(x, rd16(way + 2));
    if (!animate(x, rd16(way))) return;
    spear_guard_stops_short(x);
    if (guard_goes_back[x] != 0) turn_speed_x(x);
    spear_guard_s3_minds_edge(x);
}

void spear_guard_s3_minds_edge(u8 x)
{
    arg[4] = FEET;
    walks_until_wall(x);
}

/* The same, once it has met the hero. */
void spear_guard_s3_looks_about(u8 x)
{
    walks_up_and_down(x, SEARCH);
}

/* ---- the hero is at its height ---- */

enum { ATTACKS = 0xC21B };                                   /* a table: spear_guard_attacks_in_time */

void spear_guard_s3_comes_closer(u8 x)
{
    if (distance_x(x, NULL) < 0x64) obj.state[x] = BACKS_OFF;
    spear_guard_s3_steps(STALK, x);
    guard_goes_back[x] = obj.left[x];
    spear_guard_attacks_in_time(x, ATTACKS);
    spear_guard_loses_hero(x);
}

void spear_guard_s3_backs_off(u8 x)
{
    if (distance_x(x, NULL) >= 0x78) obj.state[x] = COMES_CLOSER;
    spear_guard_s3_steps(STALK, x);
    guard_goes_back[x] = obj.left[x] ^ 1;
    spear_guard_attacks_in_time(x, ATTACKS);
    spear_guard_loses_hero(x);
}

void spear_guard_s3_thrusts(u8 x)
{
    enum { ARMS_OUT = 7 };                                   /* a picture */
    bool ended;

    bool changes = animate_until(x, 0xC260, &ended);
    if (ended) {
        goes_over_to(x, COMES_CLOSER);
        return;
    }
    if (!changes || obj.picture[x] != ARMS_OUT) return;
    play_sound_if_seen(SPEAR_SWISHES, x);
    obj.speed_x[x] = rd(0xC25E + obj.left[x]);
    spear_guard_s3_minds_edge(x);
}

/* ---- the hero is right above or below ---- */

void spear_guard_s3_stays_under(u8 x)
{
    spear_guard_s3_steps(FOLLOW, x);
    guard_goes_back[x] = obj.left[x];
    spear_guard_stabs_in_time(x);
    if (distance_x(x, NULL) >= 0x48) goes_over_to(x, LOOKS_ABOUT);
}

void spear_guard_s3_stabs(u8 x)
{
    enum { UP = 0x26, DOWN = 0x2D };                         /* pictures: the arms are out */
    bool ended;

    bool changes = animate_until(x, nth(0xC2E4, guard_stabs_down[x]), &ended);
    if (ended) {
        goes_over_to(x, UNDER_OR_OVER);
        guard_waits[x] = rd(0xC2E0 + (chance_from_objects(x, changes) & 3));
        return;
    }
    if (changes && (obj.picture[x] == UP || obj.picture[x] == DOWN)) play_sound_if_seen(SPEAR_SWISHES, x);
}

/* ---- */

/* Weapons bounce off it. */
void spear_guard_s3_blocks(u8 x)
{
    obj.class[x] |= 3;
    if (!animation_ended(x, 0xC347)) return;
    obj.class[x] &= 0xFC;
    goes_over_to(x, BACKS_OFF);
}

/* With the spear ahead, which hurts more then. */
void spear_guard_s3_runs_at_hero(u8 x)
{
    enum { HARM = 2, MORE_HARM };
    enum { RUNS = 0x0C, RUNS_END = 0x0E, ARMS_OUT = 0x0E };     /* pictures */
    u8 spear = x + 1;
    bool ended;

    obj.harm[spear] = MORE_HARM;
    bool changes = animate_until(x, 0xC3C5, &ended);
    if (ended) {
        obj.harm[spear] = HARM;
        goes_over_to(x, COMES_CLOSER);
        return;
    }
    if (!changes) return;
    if (obj.picture[x] == ARMS_OUT) play_sound_if_seen(LONG_SWISH, x);
    if (obj.picture[x] < RUNS || obj.picture[x] >= RUNS_END) return;
    set_speed_x(x, rd16(0xC3BD + ((obj.picture[x] - RUNS) << 2) + (u8)(obj.left[x] << 1)));
    spear_guard_s3_minds_edge(x);
}

/* It goes up in flames, eight of them all over it. */
void spear_guard_s3_dies(u8 x)
{
    enum { FLAMES = 8, TIMES = 0xC43B, PLACES = 0xC443 };    /* when, and where: across and down */
    u8 flames, n = 0;

    obj.palette[x] = 0x8A;
    animate(x, 0xC401);
    if (--guard_dies_in[x] == 0) {
        object_clear(x);
        return;
    }
    while (n < FLAMES && guard_dies_in[x] != rd(TIMES + n)) n++;
    if (n == FLAMES) return;
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    play_sound_if_seen(FLAMES_CRACKLE, x);
    u16 place = PLACES + (u8)(game.other << 1);
    obj.speed_x[flames] = rd(place);
    obj.speed_y[flames] = rd(place + 1);
    object_moves(flames);
}

/* ---- the spear: where the guard holds it, by the guard's picture. Weapons bounce off ---- */

void spear_guard_s3_spear_works(u8 x)
{
    enum { TOUCHED = 1 };                                    /* obj.hit_by: by the hero; above that by a weapon */
    u8 guard = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.hit_by[x] > TOUCHED) {
        play_sound_if_seen(SPEAR_CLANGS, x);
        cannot_be_hit[x] = 5;
    }
    copy_place_from(x, guard);
    u16 box = 0xC4AA + (u8)(obj.picture[guard] - 1 << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    obj.left[x] = obj.left[guard];
    obj.side[x] = obj.side[guard];
    if (obj.kind[guard] != SPEAR_GUARD) object_clear(x);
}
