/* The red skeletons of stage 4, which can't be beaten. One lies there as a heap of bones until the hero comes near,
 * gets up, and walks at them, through them and on, turning only now and then. Struck, it falls into its bones, and
 * rises again after a while. Only the end of the room keeps it down. */
#include "objects.h"

enum { COMES_CLOSER = 3, WALKS_PAST, COLLAPSES };            /* its states */
enum { ROOM_OVER = 1, ROSARY = 2, HIT_BY_WEAPON = 5 };       /* game.wiped_out, obj.hit_by */
enum { WALKS_LIKE = 0x0F, STEPS_OUT = 0x10 };                /* obj.param: its pace, and that it appears otherwise */
enum { FALLS_SOUND = 0x16, RISES_SOUND };
enum { FEET = 8 };                                           /* where it feels the level: objects/probing.c */
enum { FLOOR = 1 };                                          /* probe_level: asked for with others, and found */
enum { LOOKS_EVERY = 0x40 };                                 /* frames */

#define clock obj.timer
#define goes_right obj.v2                                    /* it may walk backwards */

static bool is_struck(u8 x)
{
    return (game.wiped_out & (ROOM_OVER | ROSARY)) != 0 || obj.hit_by[x] >= HIT_BY_WEAPON;
}

static u8 appears_how(u8 x)
{
    return obj.param[x] & STEPS_OUT ? 1 : 0;
}

void red_skeleton_s4_works(u8 x)
{
    clock[x]++;
    red_skeleton_s4_minds_hits(x);
    /* 0 red_skeleton_s4_set_up, 1 red_skeleton_s4_lies, 2 red_skeleton_s4_rises, 3 red_skeleton_s4_comes_closer,
       4 red_skeleton_s4_walks_past, 5 red_skeleton_s4_collapses */
    run_nth(0xCC75, obj.state[x], x);
}

void red_skeleton_s4_minds_hits(u8 x)
{
    if (!is_struck(x) || obj.state[x] >= COLLAPSES) return;
    play_sound_if_seen(FALLS_SOUND, x);
    obj.side[x] = 0;
    obj.harm[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = COLLAPSES;
    obj.step[x] = 0;
}

/* ---- it appears ---- */

void red_skeleton_s4_set_up(u8 x)
{
    object_set_up(x, NULL);
    goes_right[x] = 0;
    obj.picture[x] = rd(0xCCC7 + appears_how(x));
}

void red_skeleton_s4_lies(u8 x)
{
    fall_and_probe(FEET, x, NULL);
    if (distance_x(x, NULL) >= 0x60 || distance_y(x) >= 0x20) return;
    obj.state[x]++;
    if (!(obj.param[x] & STEPS_OUT)) play_sound_if_seen(RISES_SOUND, x);
}

void red_skeleton_s4_rises(u8 x)
{
    if (!animation_ended(x, nth(0xCD0F, appears_how(x)))) return;
    obj.side[x] = 2;
    obj.state[x]++;
}

/* ---- it walks ---- */

/* True when it is time to look where the hero is. */
static bool looks_at_hero(u8 x)
{
    if (clock[x] % LOOKS_EVERY != 0) return false;
    obj.left[x] = way_to_hero(x) & 1;
    return true;
}

void red_skeleton_s4_comes_closer(u8 x)
{
    red_skeleton_s4_walks(x);
    goes_right[x] = obj.left[x];
    if (looks_at_hero(x) && distance_x(x, NULL) < 8) obj.state[x] = WALKS_PAST;
}

void red_skeleton_s4_walks_past(u8 x)
{
    red_skeleton_s4_walks(x);
    goes_right[x] = obj.left[x] ^ 1;
    if (looks_at_hero(x) && distance_x(x, NULL) >= 0x30) obj.state[x] = COMES_CLOSER;
}

/* A step with each new picture. */
void red_skeleton_s4_walks(u8 x)
{
    enum { PACES = 0xCDAB };                                 /* for each its speed to the left and to the right */

    arg[4] = FEET;
    probe_level(9, x);
    if (!(arg[3] & FLOOR)) {
        set_speed_x(x, 0);
        fall_and_probe(FEET, x, NULL);
        return;
    }
    if (!animate(x, 0xCDB3)) return;
    set_speed_x(x, rd16(PACES + (u8)(((obj.param[x] & WALKS_LIKE) << 2) + (goes_right[x] << 1))));
    arg[4] = FEET;
    walks_until_wall(x);
}

/* ---- it falls into its bones and rises again ---- */

/* Struck while it gets up it goes down again from the same picture: the one animation is the other backwards. */
void red_skeleton_s4_collapses(u8 x)
{
    enum { FALLING = 0xCE34, RISING = 0xCE38 };              /* animations, for each pace */
    u8 pace = obj.param[x] & WALKS_LIKE;

    red_skeleton_s4_box(x);
    if (obj.step[x] == 0) {
        if (!animation_ended(x, nth(FALLING, pace)) || (game.wiped_out & ROOM_OVER)) return;
        play_sound_if_seen(RISES_SOUND, x);
        obj.side[x] = 2;
        obj.step[x]++;
        return;
    }
    if (animation_ended(x, nth(RISING, pace))) {
        obj.harm[x] = 2;
        obj.box_w[x] = 6;
        obj.box_h[x] = 0x18;
        obj.box_x[x] = 0;
        obj.box_y[x] = 0;
        obj.state[x] = COMES_CLOSER;
        obj.step[x] = 0;
        return;
    }
    if (!is_struck(x)) return;
    play_sound_if_seen(FALLS_SOUND, x);
    obj.anim_at[x] = 0x0A - obj.anim_at[x];
    obj.anim_wait[x] = 0;
    obj.side[x] = 0;
    obj.step[x] = 0;
}

void red_skeleton_s4_box(u8 x)
{
    enum { IN_BONES = 0x5A, BOXES = 0xCF12 };                /* the first such picture */

    if (obj.picture[x] < IN_BONES) return;
    u16 box = BOXES + (u8)((obj.picture[x] - IN_BONES) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}
