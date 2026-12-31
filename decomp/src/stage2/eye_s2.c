/* The flying eyes of stage 2 (enemies/peeping_eye.c has those of other stages, which are built the same: the eye, its
 * pupil in the slot behind it, and a tail of six orbs in the slots after that). One sleeps in an iron basket until a
 * weapon hits that (eye_basket.c); others drop in and bounce along the floor, or float in low over it. Then the eye
 * opens, the orbs come out of it, and it comes after the hero in waves. */
#include "objects.h"

enum { EYE_PUPIL = 0x34, EYE_ORB, FLAMES = 0x9B, ORBS = 6 }; /* kinds */
enum { OPENS = 2, COMES_IN = 5 };                            /* states of the eye */
enum { COMES_IN_BIT = 0x80, FLOATS_IN = 0xFF };              /* obj.param; without the bit: the basket's slot */
enum { FLOOR = 0xB8 };

/* the eye */
#define eye_course obj.timer                                 /* the angle it flies at; or that of its bobbing */
#define eye_wave obj.v4                                      /* its speed goes up and down: the angle of that */
#define eye_bounces obj.v6
/* an orb: how it swings from the one before it */
#define orb_angle obj.v1
#define orb_angle_part obj.v2
#define orb_phase obj.v3
#define orb_phase_part obj.v4
#define orb_quarter obj.v5
#define orb_length obj.v6
#define orb_length_part obj.v7
#define orb_eye obj.v8                                       /* the eye's slot */
#define orb_place obj.v9                                     /* 0: next to the eye */
#define orb_dies_in obj.weapon

/* ---- the eye ---- */

void eye_s2_works(u8 x)
{
    eye_dies_when_beaten(x, 0xC740);
    /* 0 eye_s2_set_up, 1 eye_s2_sleeps_in_basket, 2 eye_s2_opens, 3 eye_s2_flies, 4 object_ends_after_v1, 5
     * eye_s2_comes_in */
    run_nth(0xC6F6, obj.state[x], x);
}

void eye_s2_set_up(u8 x)
{
    enum { FLOATS = 2 };                                     /* a step of coming in */
    object_set_up(x, NULL);
    obj.v1[x] = 0x60;
    object_clear(x + 1);
    object_make(EYE_PUPIL, x, x + 1);
    if (!(obj.param[x] & COMES_IN_BIT)) return;
    obj.state[x] = COMES_IN;
    if (obj.param[x] == FLOATS_IN) obj.step[x] = FLOATS;
}

/* ---- it sleeps in the basket ---- */

void eye_s2_sleeps_in_basket(u8 x)
{
    if (SEEN_PAGE(x) != 0) return;
    eye_s2_stays_in_basket(x);
    if (obj.hit_by[obj.param[x]] != 0) obj.state[x]++;
}

void eye_s2_stays_in_basket(u8 x)
{
    u8 basket = obj.param[x];
    if (basket & COMES_IN_BIT || (SEEN_PAGE(x) | obj.y_page[x]) != 0) return;
    copy_place_from(x, basket);
    obj.speed_y[x] = 4;
    object_moves_y(x);
}

/* ---- it comes in ---- */

void eye_s2_comes_in(u8 x)
{
    /* 0 eye_s2_waits_to_drop, 1 eye_s2_bounces_along, 2 eye_s2_floats_along */
    call_at_xy(go(nth(0xC782, obj.step[x])), x, obj.step[x] << 1);
}

void eye_s2_waits_to_drop(u8 x, u8 y)
{
    /* (the game takes the parameter of slot y here, which is the hero's: always the table's first) */
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= rd(0xC7A9 + (obj.param[y] & 0x7F))) return;
    set_speed_x(x, 0x0020);
    obj.step[x]++;
}

void eye_s2_bounces_along(u8 x)
{
    gravity_to_limit(x);
    object_moves(x);
    if (obj.y_page[x] != 0 || obj.y[x] < FLOOR) return;
    obj.y[x] = FLOOR;
    if (eye_bounces[x] >= 3) {
        eye_s2_wakes(x);
        return;
    }
    set_speed_y(x, nth(0xC7E3, eye_bounces[x]));
    eye_bounces[x]++;
}

void eye_s2_wakes(u8 x)
{
    obj.state[x] = OPENS;
}

void eye_s2_floats_along(u8 x)
{
    if (distance_x(x, NULL) < 0x30) {
        eye_s2_wakes(x);
        return;
    }
    set_speed_x(x, -0x0040);
    object_moves_x(x);
    eye_s2_bobs(x);
}

/* Up and down, starting from the same height each time. */
void eye_s2_bobs(u8 x)
{
    SET16(tmp[0], 0x0020);
    cosine_times(eye_course[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    eye_course[x] += 2;
    if (eye_course[x] < 2) obj.y[x] = 0xCE;
}

/* ---- it wakes ---- */

void eye_s2_opens(u8 x)
{
    eye_s2_stays_in_basket(x);
    if (obj.param[x] == FLOATS_IN) eye_s2_bobs(x);
    if (!animation_ended(x, 0xC8BC)) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
    eye_course[x] = 0xF0;
    obj.side[x] = 2;
    obj.life[x] = 3;
    for (int n = 0; n < ORBS; n++) {
        u8 orb = x + 2 + n;
        object_clear(orb);
        object_make(EYE_ORB, x, orb);
        orb_eye[orb] = x;
        obj.timer[orb] = 3 + 8 * n;
        orb_place[orb] = n;
    }
}

/* Towards the hero's head, turning a little each frame. */
void eye_s2_flies(u8 x)
{
    animate(x, 0xC922);
    SET16(tmp[8], 0);
    SET16(tmp[0xA], -0x20);
    tmp[2] = angle_to_hero_offset(x);
    tmp[0] = 1;
    tmp[1] = eye_course[x];
    eye_course[x] = turn_angle_towards();
    SET16(tmp[0], 0x00C0);
    cosine_times(eye_wave[x]);
    eye_wave[x] += 2;
    SET16(tmp[0], PTR(arg[4]) + 0x0140);
    set_speed_by_angle(eye_course[x], x);
    object_moves(x);
}

/* ---- the pupil, which looks at the hero ---- */

void eye_s2_pupil_works(u8 x)
{
    /* 0 object_set_up, 1 eye_s2_pupil_looks */
    run_nth(0xCA43, obj.state[x], x);
}

void eye_s2_pupil_looks(u8 x)
{
    obj.palette[x] = obj.palette[x - 1];
    copy_place(x - 1, x);
    obj.picture[x] = ((u8)(angle_to_hero(x) + 0x10) >> 5) + 0x85;
}

/* ---- the orbs of the tail ---- */

void eye_s2_orb_works(u8 x)
{
    /* 0 object_set_up, 1 eye_orb_comes_out, 2 eye_s2_orb_swings */
    run_nth(0xC946, obj.state[x], x);
}

void eye_s2_orb_swings(u8 x)
{
    obj.palette[x] = obj.palette[orb_eye[x]];
    eye_orb_follows(x);
    if (orb_dies_in[x] != 0 && --orb_dies_in[x] == 0) {
        play_sound_if_seen(0x10, x);
        obj.kind[x] = FLAMES;
        obj.state[x] = 0;
        return;
    }
    if (orb_length[x] < 6) add_pair(&orb_length[x], &orb_length_part[x], 8);
    SET16(tmp[0], 0x0400);
    cosine_times(orb_phase[x]);
    add_pair(&orb_angle[x], &orb_angle_part[x], PTR(arg[4]));
    int phase = (orb_phase[x] << 8 | orb_phase_part[x]) + nth(0xC9F6, orb_quarter[x] & 3);
    set_pair(&orb_phase[x], &orb_phase_part[x], phase);
    if (phase < 0x10000) return;
    orb_angle[x] = 0x40;
    orb_angle_part[x] = 0;
    orb_quarter[x]++;
}
