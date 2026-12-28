/* The flying eye with a tail of orbs. It sleeps until the hero is near, opens, and then comes after them in waves.
 * Three kinds of object work together: the eye, its pupil in the slot behind it, and six orbs in the slots after that. */
#include "objects.h"

enum { EYE_PUPIL = 0x26, EYE_ORB = 0x27, DYING = 0x9B, ORBS = 6 };
enum { EYE_ASLEEP = 1, EYE_OPENS, EYE_BOUNCES = 5 };         /* its states */
enum { NEAR = 0x78, FLOOR = 0xB8 };

/* the eye */
#define eye_course obj.timer                                 /* the angle it flies at */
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

void eye_works(u8 x)
{
    eye_dies_when_beaten(x, 0xBA4C);
    /* 0 eye_set_up, 1 eye_sleeps, 2 eye_opens, 3 eye_flies, 4 object_ends_after_v1, 5 eye_drops_in */
    run_nth(0xBA02, obj.state[x], x);
}

void eye_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.v1[x] = 0x60;
    object_clear(x + 1);
    object_make(EYE_PUPIL, x, x + 1);
    obj.timer[x] = 0xF0;
    if (obj.param[x] & 0x80) obj.state[x] = EYE_BOUNCES;
}

/* The one that drops in and bounces along before it opens. */
void eye_drops_in(u8 x)
{
    /* 0 eye_waits_to_drop, 1 eye_bounces_along */
    call_at_xy(go(nth(0xBA87, obj.step[x])), x, obj.step[x] << 1);
}

void eye_waits_to_drop(u8 x, u8 y)
{
    /* (the game takes the parameter of slot y here, which is the hero's: always the table's first) */
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) < rd(0xBAAC + (obj.param[y] & 0x7F))) return;
    set_speed_x(x, -0x0020);
    obj.step[x]++;
}

void eye_bounces_along(u8 x)
{
    gravity_to_limit(x);
    object_moves(x);
    if (obj.y_page[x] != 0 || obj.y[x] < FLOOR) return;
    obj.y[x] = FLOOR;
    if (eye_bounces[x] >= 3) {
        obj.timer[x] = 0x90;
        obj.state[x] = EYE_OPENS;
        return;
    }
    set_speed_y(x, nth(0xBAEB, eye_bounces[x]));
    eye_bounces[x]++;
}

void eye_sleeps(u8 x)
{
    if (distance_x(x, NULL) < NEAR) obj.state[x]++;
}

void eye_opens(u8 x)
{
    if (!animation_ended(x, 0xBB4F)) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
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

/* Towards the hero's head, turning a little each frame. The first one of the room with 22 in slot 10 only goes up and away. */
void eye_flies(u8 x)
{
    u8 to = 0xC0;
    animate(x, 0xBBDB);
    if (obj.param[x] == 1 && obj.kind[0x10] == 0x22) {
        if (obj.y_page[x] != 0) {
            for (int n = 0; n < 2 + ORBS; n++) object_clear(x + n);
            return;
        }
    } else {
        SET16(tmp[8], 0);
        SET16(tmp[0xA], -0x20);
        to = angle_to_hero_offset(x);
    }
    tmp[0] = 1;
    tmp[1] = eye_course[x];
    tmp[2] = to;
    eye_course[x] = turn_angle_towards();
    SET16(tmp[0], 0x00C0);
    cosine_times(eye_wave[x]);
    eye_wave[x] += 2;
    SET16(tmp[0], PTR(arg[4]) + 0x0140);
    set_speed_by_angle(eye_course[x], x);
    object_moves(x);
}

/* ---- the pupil, which looks at the hero ---- */

void eye_pupil_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    obj.palette[x] = obj.palette[x - 1];
    copy_place(x - 1, x);
    obj.picture[x] = ((u8)(angle_to_hero(x) + 0x10) >> 5) + 0x13;
}

/* ---- the orbs of the tail (stage 2 has the same tail on something else) ---- */

void eye_orb_works(u8 x, u16 table1)
{
    /* 0 object_set_up_only, 1 eye_orb_comes_out, 2 eye_orb_swings */
    run_nth(table1, obj.state[x], x);
}

/* They come out of the eye one after another. */
void eye_orb_comes_out(u8 x, u16 pictures)
{
    u8 eye = orb_eye[x];
    copy_place(eye, x);
    if (obj.state[eye] < 3 || --obj.timer[x] != 0) return;
    obj.picture[x] = rd(pictures + orb_place[x]);
    orb_angle[x] = 0x40;
    obj.state[x]++;
}

void eye_orb_swings(u8 x, u16 turns)
{
    obj.palette[x] = obj.palette[orb_eye[x]];
    eye_orb_follows(x);
    if (orb_dies_in[x] != 0 && --orb_dies_in[x] == 0) {
        play_sound(0x10);
        obj.kind[x] = DYING;
        obj.state[x] = 0;
        return;
    }
    if (orb_length[x] < 6) add_pair(&orb_length[x], &orb_length_part[x], 8);
    SET16(tmp[0], 0x0400);
    cosine_times(orb_phase[x]);
    add_pair(&orb_angle[x], &orb_angle_part[x], PTR(arg[4]));
    int phase = (orb_phase[x] << 8 | orb_phase_part[x]) + nth(turns, orb_quarter[x] & 3);
    set_pair(&orb_phase[x], &orb_phase_part[x], phase);
    if (phase < 0x10000) return;
    orb_angle[x] = 0x40;
    orb_angle_part[x] = 0;
    orb_quarter[x]++;
}

/* Its length away from the one before it, at its angle. */
void eye_orb_follows(u8 x)
{
    if (orb_place[x] == 0) {
        copy_place_from(x, x - 2);
        add_y(x, 4);
    } else {
        copy_place(x - 1, x);
    }
    tmp[0] = orb_length_part[x];
    tmp[1] = orb_length[x];
    set_speed_by_angle(orb_angle[x], x);
    object_moves(x);
}
