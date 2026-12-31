/* The dragon of bones that is fixed to a wall by its tail: a skull and nine bones in a row, all swinging as one
 * long whip. Now and then it draws in and shoots out at the hero, or its skull spits fire. When it is hit the
 * bones get out of step for a moment; beaten, it falls to pieces.
 *
 * It lives in stage 4 and in the other stage 3, whose code has its states and tables; here is what both share. The
 * skull is in slot x, the bones behind it, the one at the wall last. Each hangs on the one after it, a length away
 * at an angle. (Which of the series' names it has isn't certain.) */
#include "objects.h"

enum { BONES = 9 };
enum { SWINGS = 1 };                                         /* the skull's states */
enum { BONE_FOLLOWS = 1, BONE_LUNGES, BONE_FALLS };          /* the bones' */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { SMALL_FLAMES = 0x9C };
enum { STEEPEST_UP = 0x50, STEEPEST_DOWN = 0xB0 };           /* angles; 80 is straight away from the wall */
enum { AS_USUAL, SHOT_OUT, FLINCHING };                      /* how long the bones are: bone_reach */
enum { LENGTHS = 0x1D8 };                                    /* that table comes so far after the angles */

/* skull and bones */
#define bone_angle obj.timer
#define bone_length obj.v2
#define bone_length_part obj.v3
#define lunge_angle obj.v4
#define lunge_wait obj.v5
#define bone_reach obj.v6
/* a bone */
#define bone_place obj.v7                                    /* 0: next to the skull */
#define bone_param obj.v8
/* the skull */
#define swing_angle_part obj.v1
#define swing_time obj.v7                                    /* where in a swing it is, */
#define swing_time_part obj.v8
#define swing_kind obj.v9                                    /* and which of four */
#define acts_in obj.hit                                      /* frames until its next act; burning: frames left */
#define acts_done obj.weapon

/* ---- the skull ---- */

/* The bones change their length for as long as it can't be hit again; and its next act comes sooner. */
void bone_dragon_flinches(u8 x)
{
    if (obj.state[x] != SWINGS) return;
    for (u8 n = 0; n <= BONES; n++) bone_reach[x + n] = obj.v11[x] != 0 ? FLINCHING : AS_USUAL;
    if (obj.hit_by[x] >= HIT_BY_WEAPON) acts_in[x] >>= 1;
}

/* One of four waits, by chance; what it does goes by a list of 16. */
void bone_dragon_chooses_act(u8 x, u16 table1)
{
    enum { ACTS = 4, STATES = 0x14 };
    if (acts_in[x] != 0) {
        acts_in[x]--;
        return;
    }
    random_next(NULL);
    acts_in[x] = rd(table1 + (game.random & 3));
    obj.state[x] = rd(table1 + STATES + rd(table1 + ACTS + (acts_done[x] & 15)));
    obj.step[x] = 0;
    acts_done[x]++;
}

/* How far it turns in this frame (arg[4], arg[5]), and how fast the swing goes on (arg[6], arg[7]). */
void bone_dragon_swings(u8 x, u16 swings)
{
    game.other = swing_kind[x] << 2;
    SET16(tmp[0], rd16(swings + 2 + game.other));
    cosine_times(swing_time[x]);
    SET16(arg[6], rd16(swings + game.other));
}

/* A little nearer to the length it is to have. */
void bone_dragon_stretches_to(u8 x, u16 lengths)
{
    u8 entry = bone_reach[x] << 1;
    u8 wanted = rd(lengths + entry);
    int step = rd16(lengths + 5 + entry);
    if (bone_length[x] < wanted) {
        add_pair(&bone_length[x], &bone_length_part[x], step);
        if (bone_length[x] == wanted) bone_length_part[x] = 0;
    } else if (bone_length[x] != wanted || bone_length_part[x] != 0) {
        add_pair(&bone_length[x], &bone_length_part[x], -step);
        if (bone_length[x] < wanted) set_pair(&bone_length[x], &bone_length_part[x], wanted << 8);
    }
}

/* ---- the skull shoots out at the hero ---- */

/* The angle from the wall. */
u8 bone_dragon_aims(u8 x)
{
    game.self = x;
    return angle_to_hero(x + BONES);
}

/* A hero nearly above or below it, or behind it, is left alone. */
void bone_dragon_takes_aim(u8 x)
{
    u8 angle = bone_dragon_aims(x);
    if (angle < STEEPEST_UP || angle >= STEEPEST_DOWN) {
        obj.state[x] = SWINGS;
        return;
    }
    bone_dragon_body_lunges(x);
    lunge_wait[x] = 0x60;
    obj.step[x]++;
}

static u8 turned(u8 x, u8 to, u8 by)
{
    tmp[0] = by;
    tmp[1] = bone_angle[x];
    tmp[2] = to;
    return turn_angle_towards();
}

void bone_dragon_draws_back(u8 x)
{
    lunge_wait[x]--;
    bone_angle[x] = turned(x, 0, 2) & 0xFE;
    if (bone_angle[x] == tmp[2]) obj.step[x]++;
}

/* All bones get the hero's angle, as far as it can go. */
void bone_dragon_picks_angle(u8 x)
{
    u8 angle = bone_dragon_angle_within(bone_dragon_aims(x)) & 0xF8;
    tmp[0] = angle;
    for (u8 n = 0; n <= BONES; n++) lunge_angle[x + n] = angle;
}

u8 bone_dragon_angle_within(u8 angle)
{
    if (angle < STEEPEST_UP) return STEEPEST_UP;
    if (angle >= STEEPEST_DOWN) return STEEPEST_DOWN;
    return angle;
}

void bone_dragon_swings_back(u8 x)
{
    bone_angle[x] = turned(x, 0, 8);
    if (bone_angle[x] != tmp[2]) return;
    obj.state[x] = SWINGS;
    obj.step[x] = 0;
    swing_angle_part[x] = 0;
    swing_time[x] = 0;
    swing_time_part[x] = 0;
}

void bone_dragon_body_lunges(u8 x)
{
    for (u8 bone = x + 1; bone != (u8)(x + 1 + BONES); bone++) {
        obj.state[bone] = BONE_LUNGES;
        obj.step[bone] = 0;
    }
}

/* ---- it is beaten ---- */

void bone_dragon_body_dies(u8 x)
{
    for (u8 bone = x + 1; bone != (u8)(x + 1 + BONES); bone++) {
        obj.state[bone] = BONE_FALLS;
        bone_param[bone] = obj.param[x];
        obj.step[bone] = 0;
    }
}

/* Flames at eight moments of 32 frames. */
void bone_dragon_burns(u8 x, u16 moments)
{
    u8 flames, n = 0;
    while ((acts_in[x] & 31) != rd(moments + n)) {
        if (++n >= 8) return;
    }
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    play_sound(0x15);
}

/* ---- a bone ---- */

static void hangs_at_angle(u8 x)
{
    SET16(tmp[0], bone_length[x] << 8 | bone_length_part[x]);
    set_speed_by_angle(bone_angle[x], x);
}

/* It has the angle the skull had some frames ago: `angles` are those, `delays` how many frames for each bone. The
 * one at the wall stays as it is. */
void bone_dragon_body_follows(u8 x, u16 delays, u16 angles)
{
    if (bone_place[x] == BONES - 1) return;
    bone_angle[x] = rd(angles + rd(delays + bone_place[x]));
    bone_dragon_stretches_to(x, angles + LENGTHS);
    hangs_at_angle(x);
}

void bone_dragon_body_lunge(u8 x, u16 steps, u16 lengths)
{
    bone_dragon_stretches_to(x, lengths);
    hangs_at_angle(x);
    /* 0 bone_dragon_body_gets_ready, 1 bone_dragon_body_draws_back, 2 bone_dragon_body_springs,
       3 bone_dragon_body_shoots_out */
    run_nth(steps, obj.step[x], x);
}

void bone_dragon_body_gets_ready(u8 x, u16 waits)
{
    lunge_wait[x] = rd(waits + bone_place[x]);
    obj.step[x]++;
}

/* Folded up, each at its own angle. */
void bone_dragon_body_draws_back(u8 x, u16 angles)
{
    lunge_wait[x]--;
    bone_angle[x] = turned(x, rd(angles + bone_place[x]), 2) & 0xFE;
    if (bone_angle[x] == tmp[2]) obj.step[x]++;
}

void bone_dragon_body_springs(u8 x)
{
    if (--lunge_wait[x] != 0) return;
    lunge_wait[x] = 0x30;
    bone_reach[x] = SHOT_OUT;
    obj.step[x]++;
}

void bone_dragon_body_shoots_out(u8 x)
{
    bone_angle[x] = turned(x, lunge_angle[x], 8);
    if (--lunge_wait[x] != 0) return;
    bone_reach[x] = AS_USUAL;
    bone_length_part[x] = 0;
    obj.state[x] = BONE_FOLLOWS;
    obj.step[x] = 0;
}
