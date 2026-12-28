/* What comes flying in stage 5'. Two are sent again and again (docks.c): the bats over the docks and in the ruins,
 * and the medusa heads in the ruins and the brick halls. The third are the flying eyes of the bridge, which hang
 * there asleep until the hero passes below (enemies/peeping_eye.c has those of other stages, which are built the
 * same: the eye, its pupil in the slot behind it, and a tail of six orbs in the slots after that). */
#include "objects.h"

enum { EYE_PUPIL = 0x3D, EYE_ORB, ORBS = 6 };                /* kinds, and how many orbs */

/* Up and down on its way; obj.timer is the angle of that. */
static void waves(u8 x, u16 height)
{
    SET16(tmp[0], height);
    cosine_times(obj.timer[x]);
    set_speed_y(x, PTR(arg[4]));
}

static void comes_from(u8 x, bool the_left, u8 how_far_out, u16 speed)
{
    if (the_left) {
        obj.left[x] = 1;
        set_x(x, -how_far_out);
        from_the_edge(x);
        set_speed_x(x, speed);
    } else {
        set_x(x, 0x0100 + how_far_out);
        from_the_edge(x);
        set_speed_x(x, -speed);
    }
}

/* ---- the bat ---- */

void bat_s5x_works(u8 x)
{
    bat_s5x_flaps(x);
    /* 0 bat_s5x_set_up, 1 bat_s5x_flies */
    run_nth(0xC3B2, obj.state[x], x);
}

void bat_s5x_flaps(u8 x)
{
    animate(x, 0xC3C2);
}

/* From the side the hero looks to, or from the other one if the hero is close to this one; as high as the hero's
 * head. */
void bat_s5x_set_up(u8 x)
{
    object_set_up(x, NULL);
    bool from_left = obj.x[HERO] >= 0xC0 || (obj.x[HERO] >= 0x40 && obj.left[HERO] != 0);
    comes_from(x, from_left, 0x20, 0x0140);
    set_y(x, AT_Y(HERO) - 4);
}

void bat_s5x_flies(u8 x)
{
    waves(x, 0x00A0);
    object_moves(x);
    obj.timer[x] += 2;
}

/* ---- the medusa head ---- */

#define head_petrifies obj.v2                                /* (nobody reads it: its harm says so) */

/* In high waves, from the side that is farther from the hero. One in four is yellow, and turns the hero to stone. */
void medusa_head_s5x_works(u8 x)
{
    enum { PETRIFIES = 0x21 };                               /* a harm */
    enum { UPWARDS = 2 };                                    /* that much further its pictures for the way up are */

    if (obj.state[x] != 0) {
        if (animate(x, 0xCFF2) && (s8)obj.speed_y[x] < 0) obj.picture[x] += UPWARDS;
        object_moves_x(x);
        waves(x, 0x0240);
        object_moves_y(x);
        add_pair(&obj.timer[x], &obj.v1[x], 0x0280);
        return;
    }
    object_set_up(x, NULL);
    if (obj.param[x] == 0) set_y(x, AT_Y(HERO) + 12);
    else set_y(x, 0x00C0);
    bool hero_right = obj.x[HERO] >= 0x88;
    bool hero_in_middle = !hero_right && obj.x[HERO] >= 0x78;
    comes_from(x, hero_right || (hero_in_middle && obj.left[HERO] != 0), 0x10, 0x0110);
    if (chance_from_objects(x, hero_right) & 3) return;
    obj.harm[x] = PETRIFIES;
    head_petrifies[x] = 1;
    obj.palette[x] = 0x8C;
}

/* ---- the flying eye ---- */

#define eye_course obj.timer                                 /* the angle it flies at */
#define eye_wave obj.v4                                      /* its speed goes up and down: the angle of that */
#define orb_eye obj.v8                                       /* the eye's slot */
#define orb_place obj.v9                                     /* 0: next to the eye */

void eye_s5x_works(u8 x)
{
    eye_dies_when_beaten(x, 0xD054);
    /* 0 eye_s5x_set_up, 1 eye_s5x_sleeps, 2 eye_s5x_opens, 3 eye_s5x_flies, 4 object_ends_after_v1 */
    run_nth(0xD00C, obj.state[x], x);
}

void eye_s5x_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.side[x] = 2;
    obj.v1[x] = 0x60;
    object_clear(x + 1);
    object_make(EYE_PUPIL, x, x + 1);
}

void eye_s5x_sleeps(u8 x)
{
    if (distance_x(x, NULL) < 0x20) obj.state[x]++;
}

void eye_s5x_opens(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
    eye_course[x] = 0xF0;
    obj.life[x] = 3;
    for (int n = 0; n < ORBS; n++) {
        u8 orb = x + 2 + n;
        object_clear(orb);
        object_make(EYE_ORB, x, orb);
        orb_eye[orb] = x;
        obj.timer[orb] = 3 + 8 * n;                          /* they come out one after another */
        orb_place[orb] = n;
    }
}

/* Towards the hero's head, turning a little each frame. */
void eye_s5x_flies(u8 x)
{
    animate(x, 0xD128);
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

/* The pupil looks at the hero. */
void eye_s5x_pupil_works(u8 x)
{
    enum { LOOKS_AHEAD = 0x75 };                             /* the first of its eight pictures */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    obj.palette[x] = obj.palette[x - 1];
    copy_place(x - 1, x);
    obj.picture[x] = LOOKS_AHEAD + ((u8)(angle_to_hero(x) + 0x10) >> 5);
}
