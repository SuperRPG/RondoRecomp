/* The skeletons of stage 3's chapel. They come in hanging from chains of bones that swing down from the vault: a
 * chain of five links with a skeleton at the end, which lets go near the hero, drops to the floor and goes on as one
 * that throws bones. If it is beaten on the chain it falls the same way, and the chain burns up.
 *
 * The one on the ground keeps its distance, throws a bone from time to time, and leaps over walls and gaps. The hall
 * with the lanterns has some that were never on a chain. */
#include "objects.h"

enum { SWING = 0x2A, SWING_LINK, SKELETON, SKELETON_BONE, SKELETON_PART };         /* kinds */
enum { LINKS = 6, SWINGER = 5 };                             /* the last link is the skeleton */

/* a link */
#define link_waits obj.timer
#define link_angle obj.v2                                    /* 0 to the right, $40 straight down */
#define link_angle_part obj.v1
#define link_turn obj.v4                                     /* how much that changes in a frame */
#define link_turn_part obj.v3
#define link_place obj.v5
#define swinger_waits obj.v6                                 /* frames until it may let go */
enum { DOWN = 0x40 };
enum { LINK_SWINGS = 2, LINK_BURNS };                        /* states */

/* ---- who sends them ---- */

/* As often as there are slots for a whole swing: three at once at most. */
void skeleton_swings_come(u8 x)
{
    enum { FIRST = 0x10, SLOTS_FOR_ONE = 1 + LINKS, END = 0x25 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return;
    }
    for (u8 swing = FIRST; swing != END; swing += SLOTS_FOR_ONE) {
        u8 used = 0;
        for (int n = 0; n < SLOTS_FOR_ONE; n++) used |= obj.kind[swing + n];
        if (used != 0) continue;
        object_clear(swing);
        object_make(SWING, x, swing);
        obj.timer[x] = 0xA0;
        return;
    }
    obj.timer[x] = 0x40;
}

/* ---- the swing: this is what it hangs from, and isn't seen ---- */

/* At one of eight places at the top of the screen, further on when the hero is walking. Each link begins to swing a
 * little later than the one before it. */
void skeleton_swing_works(u8 x, bool c)
{
    enum { PLACES = 0xAF74 };

    if (obj.state[x] != 0) {
        if (obj.kind[x + 1] != SWING_LINK) object_clear(x);
        return;
    }
    obj.x_page[x] = 0;
    u16 place = PLACES + ((chance_from_objects(x, c) & 7) << 2);
    obj.x[x] = rd(place);
    set_y(x, rd16_high_first(place + 1));
    u8 angle = rd(place + 3);
    drifts_with_camera(x, 0xAFB3);
    for (int n = 0; n < LINKS; n++) {
        u8 link = x + 1 + n;
        object_clear(link);
        object_make(SWING_LINK, x, link);
        link_angle[link] = angle;
        link_waits[link] = 4 * n;
        link_place[link] = n;
    }
    object_set_up(x, NULL);
}

/* ---- its links ---- */

void swing_link_works(u8 x)
{
    /* 0 swing_link_set_up, 1 swing_link_waits, 2 swing_link_swings, 3 becomes_flames */
    run_nth(0xAFC9, obj.state[x], x);
}

void swing_link_set_up(u8 x)
{
    object_set_up(x, NULL);
    if (link_place[x] != SWINGER) return;
    swinger_waits[x] = rd(0xAFF5 + (chance_from_objects(x, true) & 3));
    obj.side[x] = 2;
    obj.traits2[x] = 0x44;
    obj.traits[x] = 0;
}

void swing_link_waits(u8 x)
{
    if (link_waits[x] == 0) {
        obj.state[x]++;
        return;
    }
    link_waits[x]--;
}

/* A pendulum: faster and faster until it hangs straight down, then slower. */
void swing_link_swings(u8 x)
{
    swing_link_hangs(x);
    swing_link_breaks(x);
    swinger_jumps_off(x);
    add_pair(&link_angle[x], &link_angle_part[x], link_turn[x] << 8 | link_turn_part[x]);
    add_pair(&link_turn[x], &link_turn_part[x], link_angle[x] < DOWN ? 0x000A : -0x000A);
}

/* From the end of the one before it, at its angle. */
void swing_link_hangs(u8 x)
{
    enum { ENDS = 0xB0D8, ENDS_PART = 0xB1D8 };              /* by angle, for half a turn: across and down */

    copy_place_from(x, x - 1);
    if (link_place[x] == SWINGER) {
        obj.picture[x] = 0x6B;
        obj.left[x] = way_to_hero(x) & 1;
        obj.speed_x[x] = rd(0xB0D6 + obj.left[x]);
        obj.speed_y[x] = 0x17;
        object_moves(x);
        return;
    }
    u8 end = link_angle[x] << 1;
    obj.speed_x[x] = rd(ENDS + end);
    obj.speed_x_part[x] = rd(ENDS_PART + end);
    obj.speed_y[x] = rd(ENDS + 1 + end);
    obj.speed_y_part[x] = rd(ENDS_PART + 1 + end);
    if (link_angle[x] >= 0x80) {
        turn_speed_x(x);
        turn_speed_y(x);
    }
    object_moves(x);
    u8 half = link_angle[x] >> 6 & 1;
    obj.picture[x] = ((u8)(link_angle[x] + rd(0xB0B5 + half)) >> 4) + 0x70;
}

/* When there are fewer than two on the ground and the hero isn't right below. */
void swinger_jumps_off(u8 x)
{
    u8 skeleton;

    if (link_place[x] != SWINGER) return;
    if (swinger_waits[x] != 0) {
        swinger_waits[x]--;
        return;
    }
    if (distance_x(x, NULL) < 0x28) return;
    skeletons_s3_counted();
    if (tmp[0] >= 2) return;
    if (!free_slot_from_30(&skeleton, NULL)) return;
    swinger_lets_go(x, skeleton);
    for (u8 link = x - SWINGER; link <= x; link++) obj.state[link] = LINK_BURNS;
}

/* gives tmp[0] */
void skeletons_s3_counted(void)
{
    tmp[0] = 0;
    for (u8 slot = 0x30; slot < 0x40; slot++) {
        if (obj.kind[slot] == SKELETON) tmp[0]++;
    }
}

/* (The game means it to hop, but gives the speed to the slot it is about to clear.) */
void swinger_lets_go(u8 x, u8 skeleton)
{
    object_make(SKELETON, x, skeleton);
    obj.speed_y[x] = -4;
    if (SEEN_PAGE(skeleton) != 0) object_clear(skeleton);
    object_clear(x);
}

/* The skeleton falls off when it is hit; the others burn once it is gone. */
void swing_link_breaks(u8 x)
{
    enum { WAS_HIT = 0xE0 };                                 /* obj.traits */

    if (link_place[x] == SWINGER) {
        if ((obj.traits[x] & WAS_HIT) == 0) return;
        obj.kind[x] = SKELETON;
        obj.state[x] = 0;
        return;
    }
    u8 swinger = x + SWINGER - link_place[x];
    if (obj.kind[swinger] != SWING_LINK) obj.state[x] = LINK_BURNS;
}

/* ---- the skeleton on the ground ---- */

#define from_the_hall obj.param                              /* 1: one of those that were never on a chain */
#define throws_in obj.timer                                  /* frames */
#define goes_right obj.v1                                    /* it may walk backward */
#define has_thrown obj.v2                                    /* how often */
enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, LEAPS };         /* its states */
enum { STEPS = 0xC96C, ANIMATIONS = 0xC983 };                /* tables: how far a step goes; animations by number */
enum { THROWING = 2, CROUCHING = 4 };                        /* two of those */
enum { FEET = 8 };                                           /* its places for probe_level */
enum { FLOOR = 1, WALLS = 2, STAND_ON_IT = 8, KEEP_OUT = 0x20, AT_WALL = 2 };      /* objects/probing.c */

static void starts(u8 x, u8 state)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
}

void skeleton_s3_works(u8 x)
{
    skeleton_dies(x);
    /* 0 skeleton_s3_set_up, 1 skeleton_s3_falls, 2 skeleton_s3_comes_closer, 3 skeleton_s3_backs_off,
       4 skeleton_s3_throws, 5 skeleton_s3_leaps, 6 skeleton_s3_falls_apart */
    run_nth(0xC90A, obj.state[x], x);
}

void skeleton_s3_set_up(u8 x)
{
    object_set_up(x, NULL);
    throws_in[x] = 0x50;
    goes_right[x] = 0;
    has_thrown[x] = 0;
}

void skeleton_s3_falls(u8 x)
{
    if (fall_and_probe(FEET, x, NULL)) obj.state[x]++;
}

void skeleton_s3_comes_closer(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = way_to_hero(x) & 1;
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    skeleton_s3_minds_edge(x);
}

void skeleton_s3_backs_off(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = (way_to_hero(x) & 1) ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    skeleton_s3_minds_edge(x);
}

/* It leaps where the floor ends or a wall is in the way; else it throws when it is time. */
void skeleton_s3_minds_edge(u8 x)
{
    arg[4] = FEET;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (probes.kind[0] & probes.kind[1] & probes.kind[2] & 1) {
        arg[4] = FEET;
        probe_level(WALLS | KEEP_OUT, x);
        if (!(arg[3] & AT_WALL)) {
            if (--throws_in[x] == 0) starts(x, THROWS);
            return;
        }
    }
    obj.step[x] = 0;
    starts(x, LEAPS);
}

void skeleton_s3_throws(u8 x)
{
    enum { ARM_IS_BACK = 0x59 };                             /* a picture */
    bool ended;
    u8 bone;

    bool changes = faces_hero_and_animates(x, THROWING, ANIMATIONS, &ended);
    if (!ended) {
        if (!changes) return;
        if ((SEEN_PAGE(x) | obj.y_page[x]) == 0) {
            if (obj.picture[x] == ARM_IS_BACK && free_slot_from_30(&bone, NULL)) object_make(SKELETON_BONE, x, bone);
            return;
        }
    }
    starts(x, BACKS_OFF);
    has_thrown[x]++;
    throws_in[x] = rd(0xCA8F + (u8)((from_the_hall[x] << 2) + (has_thrown[x] & 3)));
}

/* ---- it leaps ---- */

void skeleton_s3_leaps(u8 x)
{
    /* 0 skeleton_s3_jumps_off, 1 skeleton_s3_lands, 2 skeleton_gets_up */
    run_nth(0xCAA9, obj.step[x], x);
}

/* The way it was walking, or one time in four the other way; those in the hall toward the middle of the screen. */
void skeleton_s3_jumps_off(u8 x)
{
    bool ended;

    bool c = faces_hero_and_animates(x, CROUCHING, ANIMATIONS, &ended);
    if (!ended) return;
    if (from_the_hall[x] == 0) {
        game.other = goes_right[x];
        if ((chance_from_objects(x, c) & 3) == 0) game.other ^= 1;
    } else {
        game.other = obj.x[x] < 0x80;
    }
    obj.speed_x[x] = rd(0xCAF7 + game.other);
    obj.speed_y[x] = -3;
    obj.speed_x_part[x] = 0;
    obj.speed_y_part[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

void skeleton_s3_lands(u8 x)
{
    if (fall_and_probe(FEET, x, NULL)) obj.step[x]++;
}

/* ---- it dies: its skull and bones fly off ---- */

void skeleton_s3_falls_apart(u8 x)
{
    enum { PARTS = 6, RECORDS = 0xCB65 };                    /* which picture, how long it lasts, and its speeds */
    u8 part;

    for (u8 n = 0; n < PARTS; n++) {
        game.other = n;
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(SKELETON_PART, x, part);
        obj.left[part] = obj.left[x];
        game.self = x;
        u16 record = RECORDS + (n << 3);
        obj.timer[part] = rd(record);
        obj.v1[part] = rd(record + 1);
        set_speed_x(part, rd16_high_first(record + 2));
        set_speed_y(part, rd16_high_first(record + 4));
    }
    object_clear(x);
}

/* ---- the bone it throws, in a high arc: the farther the hero, the faster ---- */

void skeleton_s3_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xC9B9);
        add_speed_y(x, 0x0024);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -16;                                    /* from over its head */
    object_moves_y(x);
    set_speed_x(x, nth(0xCBD0, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0480);
    if (way_to_hero(x) & 1) turn_speed_x(x);
}
