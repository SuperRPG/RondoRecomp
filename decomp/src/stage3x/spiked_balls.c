/* The three spiked balls in the cave with the pit floor. Each hangs on a chain from a gear under the ceiling, which
 * turns back and forth and so lets the ball down and winds it up again. Nothing can be done to the ball, but a weapon
 * breaks the chain. The middle ball falls right through the floor of the room below: from then on there is a hole in
 * that, the way to another room.
 *
 * Chain, ball and gear are in three slots in a row. */
#include "objects.h"

enum { WEAPONS = 5 };                                        /* obj.hit_by: from here on */
enum { BALL_FALLS = 2 };                                     /* a state */
enum { SOUND_CLANG = 0x12 };

#define breaks_floor obj.param                               /* the chain's: its ball does */

/* ---- the chain ---- */

void ball_chain_works(u8 x)
{
    /* 0 ball_chain_set_up, 1 ball_chain_holds, 2 does_nothing */
    run_nth(0xB2B7, obj.state[x], x);
}

void ball_chain_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.box_y[x] = 8;
}

void ball_chain_holds(u8 x)
{
    enum { MENDED_FLOOR = 0x11 };                            /* the number of that object in the rooms' lists */

    if (obj.hit_by[x] < WEAPONS) return;
    play_sound(SOUND_CLANG);
    u8 ball = x + 1;
    mark_gone(ball);
    set_speed_y(ball, 0);
    obj.state[ball]++;
    obj.state[x]++;
    if (breaks_floor[x] != 0) mark_number_gone(MENDED_FLOOR);
}

/* ---- the ball ---- */

void wound_ball_works(u8 x)
{
    /* 0 wound_ball_set_up, 1 wound_ball_hangs, 2 wound_ball_falls */
    run_nth(0xB300, obj.state[x], x);
}

void wound_ball_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.box_y[x] = 0x4B;
}

void wound_ball_hangs(u8 x)
{
    if (obj.hit_by[x] < WEAPONS) return;
    play_sound(SOUND_CLANG);
    obj.v11[x] = 5;                                          /* frames until it can be hit again */
}

/* Far out of the picture; then it can be heard breaking the floor below. */
void wound_ball_falls(u8 x)
{
    u8 chain = x - 1;

    gravity(x);
    object_moves(x);
    if (obj.y_page[x] != 1 || obj.y[x] < 0x80) return;
    if (breaks_floor[chain] != 0) play_sound(0x4E);
    object_clear(x);
}

/* ---- the gear ---- */

#define gear_time obj.timer                                  /* an angle: the speed goes with its sine */
#define gear_rhythm obj.v1                                   /* 0; there are others, but nobody chooses one */
#define gear_turned obj.v2

/* It moves the chain, and the ball as long as that hangs on it. */
void ball_gear_turns(u8 x)
{
    enum { TURNS = 0xB3B6, RHYTHMS = 0xB3BA };               /* how fast it turns; how fast it goes and how far */
    enum { FIRST_PICTURE = 0x0A };
    u8 chain = x - 2, ball = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    gear_turned[x] += rd(TURNS + gear_rhythm[x]);
    obj.picture[x] = FIRST_PICTURE + (gear_turned[x] >> 4 & 1);
    u16 rhythm = RHYTHMS + (u8)(gear_rhythm[x] << 1);
    SET16(tmp[0], rd(rhythm + 1) << 8);
    sine_times(gear_time[x]);
    set_speed_y(chain, PTR(arg[4]));
    turn_speed_y(chain);
    object_moves_y(chain);
    if (obj.state[ball] < BALL_FALLS) {
        set_speed_y(ball, PTR(arg[4]));
        turn_speed_y(ball);
        object_moves_y(ball);
    }
    int time = gear_time[x] + rd(rhythm);
    gear_time[x] = time;
    if (time > 0xFF) gear_rhythm[x] = 0;
}

/* ---- the floor below ---- */

/* The room is made with the hole. This object, which is there until the ball has fallen, draws the whole floor over
 * it. */
void broken_floor_is_mended(u8 x)
{
    enum { WHOLE_FLOOR = 0x0B };

    draw_picture(WHOLE_FLOOR, 0);
    object_clear(x);
}
