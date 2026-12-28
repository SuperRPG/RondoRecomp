/* A ball of green faces that flies in circles in the hall below the burning town, green wisps rising from it. When the
 * hero strikes, its circles grow wider for a moment, and then narrow again. Hit, it stands still for a moment; once
 * little of its life is left it goes twice as fast. Beaten, it falls out of the room in explosions.
 *
 * Two objects: the middle of its circles, which has all of its states, and in the next slot the ball itself, which can
 * be hit. */
#include "objects.h"

enum { BALL = 0x4A, WISP = 0x4B, SMALL_EXPLOSION = 0x9D };   /* kinds */
enum { CIRCLES = 1, SWINGS_OUT, SWINGS_BACK, FALLS };        /* the middle's states */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { STAYS_ON_SCREEN = 1 };                                /* obj.flags */
enum { II = 2 };                                             /* game.pressed: the hero strikes */
enum { WHOLE = 0xD4C4, HURT = 0xD4C9, IS_HIT = 0xD4D0 };     /* animations */

/* the middle; obj.step: */
enum { AS_USUAL, FASTER, STANDS_STILL };
#define ball_angle obj.v1
#define ball_angle_part obj.timer
#define ball_wide obj.v3                                     /* how far to the sides the ellipse goes, */
#define ball_wide_part obj.v2
#define ball_high obj.v5                                     /* and up and down. The ball itself keeps the usual ones */
#define ball_high_part obj.v4
#define ball_to_hero obj.v6                                  /* an angle */
#define ball_swings_for obj.v7
#define ball_step_after obj.v8                               /* the step it had when it was hit */
#define ball_speed obj.v9

void ghost_ball_works(u8 x)
{
    ghost_ball_dies_when_beaten(x);
    /* 0 ghost_ball_set_up, 1 ghost_ball_waits, 2 ghost_ball_swings_out, 3 ghost_ball_swings_back, 4 ghost_ball_falls */
    run_nth(0xD4FF, obj.state[x], x);
}

void ghost_ball_set_up(u8 x)
{
    u8 ball = x + 1;

    object_set_up(x, NULL);
    animate(ball, WHOLE);
    ball_angle[x] = 0xC0;
    set_pair(&ball_wide[x], &ball_wide_part[x], 0x2000);
    set_pair(&ball_high[x], &ball_high_part[x], 0x1000);
    ball_speed[x] = 1;                                       /* (the game first puts $40 here, for 1 1/4 it seems) */
    object_clear(ball);
    obj.kind[ball] = BALL;
}

/* ---- it circles ---- */

static void copy_circle(u8 from, u8 to)
{
    ball_wide_part[to] = ball_wide_part[from];
    ball_wide[to] = ball_wide[from];
    ball_high_part[to] = ball_high_part[from];
    ball_high[to] = ball_high[from];
}

void ghost_ball_waits(u8 x)
{
    u8 ball = x + 1;

    ghost_ball_animates(x);
    if (obj.step[x] != STANDS_STILL && (game.pressed & II)) {
        copy_circle(x, ball);
        ball_to_hero[x] = angle_to_hero(ball);
        SET16(tmp[0], 0x0140);
        set_speed_by_angle(ball_to_hero[x], x);
        if ((s8)obj.speed_x[x] < 0) turn_speed_x(x);
        if ((s8)obj.speed_x[x] < 0) turn_speed_y(x);         /* (speed_y was meant: this never happens) */
        ball_swings_for[x] = 0x30;
        obj.state[x]++;
    }
    ghost_ball_circles(x);
}

void ghost_ball_circles(u8 x)
{
    u8 ball = x + 1;

    ghost_ball_goes_with_camera(ball);                       /* (for nothing: its place is worked out anew) */
    SET16(tmp[0], ball_wide[x] << 8 | ball_wide_part[x]);
    cosine_times(ball_angle[x]);
    set_x(ball, AT_X(x) + (s8)arg[5]);
    SET16(tmp[0], ball_high[x] << 8 | ball_high_part[x]);
    sine_times(ball_angle[x]);
    set_y(ball, AT_Y(x) + (s8)arg[5]);
    if (obj.step[x] == STANDS_STILL) return;
    add_pair(&ball_angle[x], &ball_angle_part[x], ball_speed[x] << 8 | ball_speed[x]);
}

void ghost_ball_animates(u8 x)
{
    u8 ball = x + 1;

    ghost_ball_sheds_wisp(x);
    if (obj.step[x] == AS_USUAL) {
        animate(ball, WHOLE);
    } else if (obj.step[x] == FASTER) {
        animate(ball, HURT);
    } else {
        if (!animation_ended(ball, IS_HIT)) return;
        obj.anim_wait[x] = 0;                                /* (the ball's were meant) */
        obj.anim_at[x] = 0;
        obj.step[x] = ball_step_after[x];
        return;
    }
    if (obj.hit_by[ball] < HIT_BY_WEAPON) return;
    ball_step_after[x] = obj.step[x];
    obj.step[x] = STANDS_STILL;
    if (obj.life[ball] >= 4) return;
    ball_speed[x] = 2;
    ball_step_after[x] = FASTER;
}

/* Wider and higher each frame, both by the speed across. */
void ghost_ball_swings_out(u8 x)
{
    ghost_ball_animates(x);
    ghost_ball_circles(x);
    if (obj.step[x] == STANDS_STILL) return;
    int more = obj.speed_x[x] << 8 | obj.speed_x_part[x];
    add_pair(&ball_wide[x], &ball_wide_part[x], more);
    add_pair(&ball_high[x], &ball_high_part[x], more);
    if (--ball_swings_for[x] != 0) return;
    turn_speed_x(x);
    turn_speed_y(x);
    ball_swings_for[x] = 0x30;
    obj.state[x]++;
}

void ghost_ball_swings_back(u8 x)
{
    ghost_ball_swings_out(x);
    if (obj.state[x] <= SWINGS_BACK) return;
    obj.state[x] = CIRCLES;
    copy_circle(x + 1, x);
}

/* One every fourth frame. It is to be 3 or 8 pixels to a side, but half the time the game reads on behind these four
 * numbers, and the wisp is far outside the screen. */
void ghost_ball_sheds_wisp(u8 x)
{
    u8 ball = x + 1, wisp;

    if ((game.frame & 3) != 0 || !free_slot_from_30(&wisp, NULL)) return;
    random_next(NULL);
    obj.kind[wisp] = WISP;
    set_x(wisp, AT_X(ball) + nth(0xD72C, game.random & 7));
    int y = obj.y[ball] - 12;
    obj.y[wisp] = y;
    obj.y_page[wisp] += y >> 8;                              /* (the ball's page was meant) */
}

/* An object's place is on the screen: so far it has to go along. */
void ghost_ball_goes_with_camera(u8 x)
{
    add_x(x, (s8)layers.moved_x[0]);
}

/* ---- it dies ---- */

void ghost_ball_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= FALLS || !(obj.traits[x + 1] & DEAD)) return;
    play_sound(0x83);
    mark_gone(x);
    obj.state[x] = FALLS;
    obj.step[x] = 0;
    obj.side[x + 1] = 0;
}

void ghost_ball_falls(u8 x)
{
    u8 ball = x + 1;

    if (obj.step[x] == 0) {
        obj.anim_wait[ball] = 0;
        obj.anim_at[ball] = 0;
        set_speed_y(ball, 0x0100);
        obj.step[x]++;
        obj.flags[ball] &= ~STAYS_ON_SCREEN;
        return;
    }
    ghost_ball_sheds_wisp(x);
    ghost_ball_explodes(x);
    animate(ball, IS_HIT);
    object_moves_y(ball);
    obj.palette[ball] |= 0x10;
    if (obj.y_page[ball] != 1 && obj.y[ball] < 0xF0) return;
    object_clear(x);
    object_clear(ball);
}

static int up_to_8_to_a_side(void)
{
    random_next(NULL);
    return (game.random & 0x0F) - 8;
}

void ghost_ball_explodes(u8 x)
{
    u8 ball = x + 1, explosion;

    if ((game.frame & 7) != 6 || !free_slot_from_30(&explosion, NULL)) return;
    int to_x = up_to_8_to_a_side(), to_y = up_to_8_to_a_side();
    set_x(explosion, AT_X(ball) + to_x);
    set_y(explosion, AT_Y(ball) + to_y);
    obj.kind[explosion] = SMALL_EXPLOSION;
}

/* ---- the ball itself, and its wisps ---- */

void ghost_ball_body_works(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
    else if (obj.kind[x - 1] == 0) object_clear(x);
}

void wisp_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        wisp_animates(x);
        return;
    }
    obj.y[x]--;
    if (wisp_animates(x)) object_clear(x);
}

/* True at the end. */
bool wisp_animates(u8 x)
{
    return animation_ended(x, 0xD4DB);
}
