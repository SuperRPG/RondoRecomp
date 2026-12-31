/* The giant golden skeleton at the bottom of stage 3's bell tower. It lies there as part of the scenery, and gets up
 * when the hero comes near; the door out is locked as long as it lives. It walks up to the hero and back again with a
 * bone in its hand as long as the hero is tall, and has three attacks in turn: it throws a bone, strides at the hero
 * with the one in its hand, or leaps, high enough to be gone from the screen for a while. Beaten it falls to a heap
 * and dissolves, rings the bell above, which drops food, and the lock falls off the door.
 *
 * The skeleton itself, the bone in its hand and its skull, on which the hero can stand, are three objects in slots
 * one after another. */
#include "objects.h"

enum { GIANT_SKELETON = 0x36, CLUB, THROWN_BONE, SKULL };    /* kinds */
enum { SKELETON_SLOT = 0x10, BELL_SLOT = 0x20 };
enum { COMES_CLOSER = 4, BACKS_OFF, ATTACKS, FLINCHES, DIES };           /* its states */
enum { FEET = 0x0F };                                        /* its places for probe_level */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { AS_WHIP = 5 };                                        /* obj.hit_by: from here on a weapon */
enum { HARM = 2 };                                           /* what it usually does */
enum { FIRST_PICTURE = 0xAD, IN_PIECES = 0xCD };             /* from this picture on it is falling apart */
enum { LANDS = 0x4A, SHOUTS = 0xA5, CRIES = 0xA6 };          /* sounds */

#define attacks_in obj.v1                                    /* frames */
#define goes_right obj.v2                                    /* it may walk backward */
#define attacks_ended obj.v3
#define frame_count obj.v5
#define dissolves_at obj.v6                                  /* which dot of each cell goes next */
#define attacks_begun obj.v7
#define cannot_be_hit obj.v11                                /* for so many frames */

static void animation_starts_over(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* As animate and animation_ended, but with both answers. */
static bool animate_until(u8 x, u16 pictures, bool *ended)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, ended);
}

/* `boxes`: one for each picture; none for the heap. */
static void takes_box(u8 x, u16 boxes, u8 picture)
{
    if (picture >= IN_PIECES) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u16 box = boxes + (u8)(picture - FIRST_PICTURE << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

void giant_skeleton_works(u8 x)
{
    frame_count[x]++;
    giant_skeleton_faces_hero(x);
    giant_skeleton_minds_hits(x);
    giant_skeleton_dies_when_beaten(x);
    giant_skeleton_box_by_picture(x);
    /* 0 giant_skeleton_set_up, 1 giant_skeleton_lies, 2 giant_skeleton_gets_up, 3 giant_skeleton_lands,
       4 giant_skeleton_comes_closer, 5 giant_skeleton_backs_off, 6 giant_skeleton_attacks, 7 giant_skeleton_flinches,
       8 giant_skeleton_dies (9 breakable_breaks: it never gets there) */
    run_nth(0xD56D, obj.state[x], x);
}

/* It is slow to turn, and doesn't while it attacks. */
void giant_skeleton_faces_hero(u8 x)
{
    enum { STATES_THAT_TURN = 0xD597 };

    if (rd(STATES_THAT_TURN + obj.state[x]) == 0 || (frame_count[x] & 0x0F) != 0) return;
    obj.left[x] = way_to_hero(x) & 1;
}

/* Hits stop it only while it walks. */
void giant_skeleton_minds_hits(u8 x)
{
    enum { STATES_THAT_FLINCH = 0xD5C2 };

    if (rd(STATES_THAT_FLINCH + obj.state[x]) == 0 || obj.hit_by[x] < AS_WHIP) return;
    animation_starts_over(x);
    obj.state[x] = FLINCHES;
}

void giant_skeleton_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || (obj.traits[x] & DEAD) == 0) return;
    play_sound_if_seen(CRIES, x);
    animation_starts_over(x);
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

void giant_skeleton_box_by_picture(u8 x)
{
    takes_box(x, 0xDC3D, obj.picture[x]);
}

/* ---- it gets up ---- */

void giant_skeleton_set_up(u8 x)
{
    u8 club = x + 1, skull = x + 2;

    object_set_up(x, NULL);
    attacks_in[x] = 0x50;
    game.doors_locked = 1;
    obj.behind[x] = 0x80;
    object_clear(club);
    object_make(CLUB, x, club);
    object_clear(skull);
    object_make(SKULL, x, skull);
}

void giant_skeleton_lies(u8 x)
{
    if (distance_x(x, NULL) < 0x60) obj.state[x]++;
}

/* With a hop to the front. */
void giant_skeleton_gets_up(u8 x)
{
    if (!animation_ended(x, 0xD66B)) return;
    obj.behind[x] = 0;
    obj.speed_y[x] = -3;
    obj.state[x]++;
}

/* Only now it can be hurt. */
void giant_skeleton_lands(u8 x)
{
    if (!fall_and_probe(FEET, x, NULL)) return;
    play_sound_if_seen(LANDS, x);
    obj.side[x] = 2;
    obj.state[x]++;
}

/* ---- it walks ---- */

void giant_skeleton_comes_closer(u8 x)
{
    giant_skeleton_walks(x);
    goes_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x30) {
        obj.state[x] = BACKS_OFF;
        return;
    }
    giant_skeleton_waits_to_attack(x);
}

/* A step with each new picture. */
void giant_skeleton_walks(u8 x)
{
    if (!animate(x, 0xD6CC)) return;
    obj.speed_x[x] = rd(0xD6CA + goes_right[x]);
    giant_skeleton_minds_edge(x);
}

void giant_skeleton_minds_edge(u8 x)
{
    arg[4] = FEET;
    walks_until_wall(x);
}

void giant_skeleton_waits_to_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
}

void giant_skeleton_backs_off(u8 x)
{
    giant_skeleton_walks(x);
    goes_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x50) {
        obj.state[x] = COMES_CLOSER;
        return;
    }
    giant_skeleton_waits_to_attack(x);
}

/* ---- it attacks ---- */

void giant_skeleton_attacks(u8 x)
{
    /* 0 giant_skeleton_chooses_attack, 1 giant_skeleton_throws_bone, 2 giant_skeleton_cries, 3 giant_skeleton_lunges,
       4 giant_skeleton_jumps, 5 giant_skeleton_in_the_air, 6 giant_skeleton_straightens */
    run_nth(0xD718, obj.step[x], x);
}

/* Always in the same order: the step each one begins with, and how much it hurts. */
void giant_skeleton_chooses_attack(u8 x)
{
    enum { ORDER = 0xD743, HARM_BY_STEP = 0xD74B };

    animation_starts_over(x);
    u8 step = rd(ORDER + (attacks_begun[x] & 7));
    obj.step[x] = step;
    obj.harm[x] = rd(HARM_BY_STEP + step);
    attacks_begun[x]++;
}

void giant_skeleton_throws_bone(u8 x)
{
    enum { LETS_GO = 0xC3 };                                 /* a picture */
    bool ended;
    u8 bone;

    bool changes = animate_until(x, 0xD77C, &ended);
    if (ended) {
        giant_skeleton_has_attacked(x);
        return;
    }
    if (!changes || obj.picture[x] != LETS_GO) return;
    play_sound(0x1A);
    if (!free_slot_from_30(&bone, NULL)) return;
    object_make(THROWN_BONE, x, bone);
    obj.left[bone] = obj.left[x];
}

void giant_skeleton_has_attacked(u8 x)
{
    animation_starts_over(x);
    obj.state[x] = COMES_CLOSER;
    attacks_ended[x]++;
    attacks_in[x] = rd(0xD7AD + (attacks_ended[x] & 3));
    obj.harm[x] = HARM;
}

void giant_skeleton_cries(u8 x)
{
    play_sound(SHOUTS);
    obj.step[x]++;
}

/* With the bone in its hand, in four great strides. */
void giant_skeleton_lunges(u8 x)
{
    enum { STRIDES = 0xB7, STRIDES_END = 0xBB };             /* pictures */
    bool ended;

    bool changes = animate_until(x, 0xD7E1, &ended);
    if (ended) {
        giant_skeleton_has_attacked(x);
        return;
    }
    if (!changes || obj.picture[x] < STRIDES || obj.picture[x] >= STRIDES_END) return;
    obj.speed_x[x] = rd(0xD7FC + obj.left[x]);
    giant_skeleton_minds_edge(x);
}

void giant_skeleton_jumps(u8 x)
{
    play_sound(SHOUTS);
    obj.speed_x[x] = rd(0xD820 + obj.left[x]);
    obj.speed_x_part[x] = 0;
    set_speed_y(x, -0x0600);
    obj.timer[x] = 0x60;
    obj.step[x]++;
}

/* First it crouches for a long time. It doesn't leap past the end of the room. */
void giant_skeleton_in_the_air(u8 x)
{
    enum { END_PAGE = 3, END = 0xD0 };

    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return;
    }
    animate(x, 0xD870);
    u16 in_room = (obj.x_page[x] << 8 | obj.x[x]) + (layers.x_page[0] << 8 | layers.x[0]);
    if (in_room >> 8 >= END_PAGE && (u8)in_room >= END) set_speed_x(x, 0);
    if (!fall_and_probe(FEET, x, NULL)) return;
    play_sound(LANDS);
    obj.harm[x] = HARM;
    animation_starts_over(x);
    obj.step[x]++;
}

void giant_skeleton_straightens(u8 x)
{
    if (animation_ended(x, 0xD896)) giant_skeleton_has_attacked(x);
}

/* ---- it is hit ---- */

/* And attacks all the sooner. */
void giant_skeleton_flinches(u8 x)
{
    if (!animation_ended(x, 0xD8E6)) return;
    attacks_in[x] >>= 2;
    animation_starts_over(x);
    obj.state[x] = BACKS_OFF;
    if (cannot_be_hit[x] < 3) cannot_be_hit[x] = 3;
}

/* It falls apart, then the heap dissolves. */
void giant_skeleton_dies(u8 x)
{
    enum { ITS_CELLS = 0xDBDF, RUNG_BY_SKELETON = 0xFF };

    fall_and_probe(FEET, x, NULL);
    if (obj.step[x] == 0) {
        if (!animation_ended(x, 0xD90D)) return;
        obj.timer[x] = 0x50;
        obj.step[x]++;
        return;
    }
    picture_loses_dots(dissolves_at[x] & 0x3F, ITS_CELLS);
    dissolves_at[x]++;
    if (--obj.timer[x] != 0) return;
    object_clear(x);
    obj.hit_by[BELL_SLOT] = RUNG_BY_SKELETON;                /* chapel.c */
    game.doors_locked = 0;
}

/* ---- a bone it throws, in a high arc: the farther the hero, the faster ---- */

void giant_skeleton_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xD9A2);
        gravity(x);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xD97F + obj.left[x]);               /* from its hand, over its head */
    obj.speed_y[x] = -48;
    object_moves(x);
    set_speed_x(x, nth(0xD981, distance_x(x, NULL) >> 5));
    obj.speed_y[x] = -4;
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* ---- the bone in its hand: nothing to be seen, only the box that hurts ---- */

void giant_skeleton_club_works(u8 x)
{
    u8 skeleton = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.kind[skeleton] != GIANT_SKELETON) {
        object_clear(x);
        return;
    }
    obj.harm[x] = obj.harm[skeleton];
    obj.score[x] = obj.score[skeleton];
    obj.side[x] = obj.side[skeleton];
    obj.left[x] = obj.left[skeleton];
    copy_place_from(x, skeleton);
    takes_box(x, 0xDA18, obj.picture[skeleton]);
}

/* ---- its skull: a place to stand on, and what is left in the end ---- */

#define skull_falls_for obj.v1                               /* frames */
#define skull_bounces obj.timer

void giant_skeleton_skull_works(u8 x)
{
    /* 0 object_set_up, 1 giant_skeleton_skull_follows; the one that drops off: 2 object_set_up,
       3 giant_skeleton_skull_drops, 4 does_nothing */
    run_nth(0xDAAA, obj.state[x], x);
}

void giant_skeleton_skull_follows(u8 x)
{
    enum { DROPS_OFF = 2 };                                  /* a state */
    enum { PLACES = 0xDB17 };                                /* by picture: across and down */
    u8 skeleton = x - 2;
    u8 skull;

    if (obj.state[skeleton] == DIES) {
        if (!free_slot_from_50(&skull)) return;
        object_make(SKULL, x, skull);
        skull_falls_for[skull] = 0xA0;
        obj.left[skull] = obj.left[x];
        obj.state[skull] = DROPS_OFF;
        object_clear(x);
        return;
    }
    if (obj.picture[skeleton] >= IN_PIECES) return;
    u16 place = PLACES + (u8)(obj.picture[skeleton] - FIRST_PICTURE << 1);
    obj.speed_x[x] = rd(place);
    obj.speed_y[x] = rd(place + 1);
    obj.left[x] = obj.left[skeleton];
    if (obj.left[x] != 0) obj.speed_x[x] = -obj.speed_x[x];
    copy_place_from(x, skeleton);
    object_moves(x);
    SET16(tmp[8], 0x1D11);                                   /* how large it is to who lands on it */
    hero_lands_on(x);
}

/* It bounces lower and lower. */
void giant_skeleton_skull_drops(u8 x)
{
    enum { BOUNCES = 0xDB85, LAST_BOUNCE = 6 };

    obj.picture[x] = 0xD6;
    if (--skull_falls_for[x] == 0) {
        obj.state[x]++;
        return;
    }
    if (!fall_and_probe(0, x, NULL)) return;
    set_speed_y(x, nth(BOUNCES, skull_bounces[x]));
    if (skull_bounces[x] != LAST_BOUNCE) skull_bounces[x]++;
}

/* ---- the lock on the door, in two halves ---- */

#define lock_half obj.param

void door_lock_s3_works(u8 x)
{
    /* 0 door_lock_s3_set_up, 1 door_lock_s3_waits, 2 falls_freely */
    run_nth(0xB3E2, obj.state[x], x);
}

void door_lock_s3_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = lock_half[x] + 1;
}

/* Once the skeleton is gone they fall to both sides. */
void door_lock_s3_waits(u8 x)
{
    if (SEEN_PAGE(x) != 0 || obj.kind[SKELETON_SLOT] == GIANT_SKELETON) return;
    mark_gone(x);
    obj.speed_x[x] = rd(0xB411 + lock_half[x]);
    obj.state[x]++;
}
