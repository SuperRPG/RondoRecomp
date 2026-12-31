/* The stone balls that go round in a tall shaft (stage 4), each with a fleaman running on top of it. They roll in
 * from the left at the bottom, platforms on ropes take them up at the right, and at the top a giant lifts them
 * over his head, carries them to the left and throws them down again, fleaman and all. The hero can stand on the
 * platforms (and on the balls, whose own code is elsewhere: kind $45, and the fleamen's: kind $2E).
 *
 * An invisible object fills the room when the hero comes in: 16 platforms, the giant, and four balls. */
#include "objects.h"

enum { FLEAMAN_ON_BALL = 0x2E, GIANT = 0xBF, STONE_BALL = 0xC5, BALL_LIFT = 0xC7 };   /* kinds */
enum { FIRST_LIFT = 0x10, LIFTS = 16, FIRST_BALL = 0x30, GIANTS_SLOT = 0x4B };        /* slots */
enum { ON_LIFT = 1 };                                        /* a ball's state */
enum { OF_THE_SHAFT = 0x80, ROLLS_LEFT = 1 };                /* a parameter; the balls of other rooms lack the first */
enum { UP_AT = 0xAC, DOWN_AT = 0xD4 };                       /* where the platforms go up, and down */

#define balls_lift obj.v4
#define stands_on obj.timer                                  /* a fleaman: the slot of the ball, or of the giant */

/* ---- places in the room, and the balls ---- */

static u16 layer_y(void)
{
    return layers.y_page[0] << 8 | layers.y[0];
}

static u16 room_y(u8 x)
{
    return AT_Y(x) + layer_y();
}

static bool make_ball(u8 x, int at_x, int at_room_y, u8 param)
{
    u8 ball;

    if (!free_slot_from_30(&ball, NULL)) return false;
    object_make(STONE_BALL, x, ball);
    set_y(ball, at_room_y - layer_y());
    set_x(ball, at_x);
    obj.param[ball] = param;
    game.other = ball;
    return true;
}

static void make_fleaman_on_ball(void)
{
    u8 fleaman;

    if (!free_slot_from_30(&fleaman, NULL)) return;
    object_make(FLEAMAN_ON_BALL, game.other, fleaman);
    stands_on[fleaman] = game.other;
    obj.param[fleaman] = OF_THE_SHAFT;
}

void stone_ball_rolls_in(u8 x)
{
    if (make_ball(x, 0, 0x03A0, OF_THE_SHAFT)) make_fleaman_on_ball();
}

void ball_room_works(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up_from(x, 0xAD92);
    for (u8 lift = FIRST_LIFT; lift < FIRST_LIFT + LIFTS; lift++) {
        object_clear(lift);
        obj.kind[lift] = BALL_LIFT;
        obj.x[lift] = rd(0x9040 + lift);
        set_y(lift, (rd(0x9060 + lift) << 8 | rd(0x9050 + lift)) - layer_y());
        obj.param[lift] = rd(0x9070 + lift);
    }
    object_clear(GIANTS_SLOT);
    obj.kind[GIANTS_SLOT] = GIANT;
    obj.x[GIANTS_SLOT] = 0x70;
    set_y(GIANTS_SLOT, 0x0050 - layer_y());
    for (int n = 0; n < 4; n++) stone_ball_rolls_in(GIANTS_SLOT);
    /* three of them are on their way up already; each has its fleaman in the slot behind it */
    balls_lift[FIRST_BALL] = FIRST_LIFT + 1;
    balls_lift[FIRST_BALL + 2] = FIRST_LIFT + 3;
    balls_lift[FIRST_BALL + 4] = FIRST_LIFT + 5;
    obj.x[FIRST_BALL + 6] = 0x76;
}

/* As object_set_up, but from a table of this bank's own (a pointer to 12 bytes for each kind). */
void object_set_up_from(u8 x, u16 table)
{
    u16 p = nth(table, obj.kind[x] - 1);
    obj.harm[x] = rd(p);
    obj.score[x] = rd(p + 1);
    obj.life[x] = rd(p + 2);
    obj.side[x] = rd(p + 3) & 0x0F;
    obj.act[x] = rd(p + 3) >> 4;
    obj.box_w[x] = rd(p + 4);
    obj.box_h[x] = rd(p + 5);
    obj.sheet[x] = rd(p + 6);
    obj.picture[x] = rd(p + 7);
    obj.flags[x] = rd(p + 8);
    obj.class[x] = rd(p + 9);
    obj.traits[x] = rd(p + 10);
    obj.traits2[x] = rd(p + 11);
    obj.box_x[x] = 0;
    obj.box_y[x] = 0;
    obj.state[x]++;
}

/* ---- the platforms ---- */

enum { TOP = 0x004C, BALLS_GET_ON = 0x03B1, BOTTOM = 0x0438, BALL_COMES = 0x036C };   /* heights in the room */

#define lift_hill obj.timer                                  /* the angle of the little hill it goes over at the top */
#define rocks obj.v1
#define has_sent_ball obj.v2

void ball_lift_works(u8 x)
{
    /* 0 ball_lift_set_up, 1 ball_lift_goes_up, 2 ball_lift_crosses, 3 ball_lift_goes_down */
    run_nth(0x90A2, obj.state[x], x);
}

void ball_lift_set_up(u8 x)
{
    object_set_up_from(x, 0xAD92);
    obj.picture[x] = 0x39;
    obj.state[x] = obj.param[x];
    ball_lift_set_speed(x);
}

void ball_lift_set_speed(u8 x)
{
    u8 state = obj.state[x];
    obj.speed_x_part[x] = rd(0x90BF + state);
    obj.speed_y_part[x] = rd(0x90C2 + state);
    obj.speed_y[x] = rd(0x90C5 + state);
}

/* Past the floor it takes the ball that waits at the edge there. */
void ball_lift_goes_up(u8 x)
{
    object_moves(x);
    ball_lift_carries_hero(x);
    if (obj.y_part[x] != 0) return;
    if (room_y(x) == TOP) {
        obj.state[x]++;
        lift_hill[x] = 0xD8;
        ball_lift_set_speed(x);
        return;
    }
    if (room_y(x) != BALLS_GET_ON) return;
    for (u8 ball = OBJECTS_START; ball < SLOTS; ball++) {
        if (obj.kind[ball] != STONE_BALL || obj.state[ball] == ON_LIFT) continue;
        if (obj.x_page[ball] != 0 || obj.x[ball] < 0xA0) continue;
        balls_lift[ball] = x;
        obj.state[ball] = ON_LIFT;
        return;
    }
}

void ball_lift_crosses(u8 x)
{
    SET16(tmp[0], 0x00C0);
    lift_hill[x]++;
    sine_times(lift_hill[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves(x);
    ball_lift_carries_hero(x);
    if (obj.x[x] != DOWN_AT) return;
    obj.y_part[x] = 0;
    obj.state[x]++;
    rocks[x]++;
    ball_lift_set_speed(x);
}

/* Every other one sends a new ball in on its way. Out of sight at the bottom it is back at the other side. */
void ball_lift_goes_down(u8 x)
{
    object_moves(x);
    ball_lift_carries_hero(x);
    ball_lift_rocks(x);
    if (obj.y_part[x] != 0) return;
    if (room_y(x) == BOTTOM) {
        obj.x[x] = UP_AT;
        obj.state[x] = 1;
        rocks[x] = 0;
        has_sent_ball[x] = 0;
        ball_lift_set_speed(x);
        return;
    }
    if (room_y(x) < BALL_COMES || room_y(x) >= 0x0400 || has_sent_ball[x] != 0 || (x & 1) == 0) return;
    has_sent_ball[x]++;
    stone_ball_rolls_in(x);
}

void ball_lift_carries_hero(u8 x)
{
    SET16(tmp[8], 0x0818);
    if (!hero_lands_on(x)) return;
    game.hero_flags |= 0x31;
    game.carried_x = obj.speed_x[x];
    game.carried_x_part = obj.speed_x_part[x];
    game.carried_y = obj.speed_y[x];
    game.carried_y_part = obj.speed_y_part[x];
}

/* It rocks once after it has come over the top. */
void ball_lift_rocks(u8 x)
{
    if (rocks[x] != 0 && animation_ended(x, 0x9203)) rocks[x] = 0;
}

/* ---- the giant ---- */

#define his_ball obj.timer
#define his_fleaman obj.v1                                   /* the one on that ball; 0: none */

enum { COMES, LIFTS_BALL, GOES_BACK, THROWS };               /* his animations */

void ball_carrier_works(u8 x)
{
    /* 0 ball_carrier_set_up, 1 ball_carrier_comes, 2 ball_carrier_waits, 3 ball_carrier_lifts_ball,
       4 ball_carrier_goes_back, 5 ball_carrier_throws_ball */
    run_nth(0x8E02, obj.state[x], x);
}

void ball_carrier_set_up(u8 x)
{
    object_set_up_from(x, 0xAD92);
    obj.speed_x[x] = 8;
}

/* Eight pixels to the right with each picture. */
void ball_carrier_comes(u8 x)
{
    bool there;

    bool steps = ball_carrier_animates(x, COMES << 1, &there);
    if (there) object_state_ends(x);
    else if (steps) object_moves_x(x);
}

void ball_carrier_waits(u8 x)
{
    for (u8 ball = OBJECTS_START; ball < SLOTS; ball++) {
        if (obj.kind[ball] != STONE_BALL || obj.state[ball] != ON_LIFT) continue;
        if (room_y(ball) >= 0x62 || obj.x[ball] != UP_AT) continue;
        his_ball[x] = ball;
        object_state_ends(x);
        return;
    }
}

/* From then on the ball is part of his pictures, and the fleaman stands on him. */
void ball_carrier_lifts_ball(u8 x)
{
    bool ended;

    bool steps = ball_carrier_animates(x, LIFTS_BALL << 1, &ended);
    if (ended) {
        obj.speed_x[x] = -8;
        obj.state[x]++;
        return;
    }
    if (!steps || obj.picture[x] != 0x50) return;
    object_clear(his_ball[x]);
    his_fleaman[x] = 0;
    for (u8 slot = OBJECTS_START; slot < SLOTS; slot++) {
        if (obj.kind[slot] != FLEAMAN_ON_BALL || stands_on[slot] != his_ball[x]) continue;
        his_fleaman[x] = slot;
        stands_on[slot] = GIANTS_SLOT;
        return;
    }
}

void ball_carrier_goes_back(u8 x)
{
    bool there;

    ball_carrier_sees_rider(x);
    bool steps = ball_carrier_animates(x, GOES_BACK << 1, &there);
    if (there) object_state_ends(x);
    else if (steps) object_moves_x(x);
}

/* The hero may have beaten the fleaman. */
void ball_carrier_sees_rider(u8 x)
{
    if (obj.kind[his_fleaman[x]] != FLEAMAN_ON_BALL) his_fleaman[x] = 0;
}

/* The ball that rolls off to the left is a new one, and so is its fleaman. */
void ball_carrier_throws_ball(u8 x)
{
    bool ended;

    ball_carrier_sees_rider(x);
    bool steps = ball_carrier_animates(x, THROWS << 1, &ended);
    if (ended) {
        obj.state[x] = 1;
        obj.speed_x[x] = 8;
        return;
    }
    if (!steps || obj.picture[x] != 0x4B) return;
    if (his_fleaman[x] != 0) object_clear(his_fleaman[x]);
    if (make_ball(x, 0x28, 0x0040, OF_THE_SHAFT | ROLLS_LEFT) && his_fleaman[x] != 0) make_fleaman_on_ball();
}

/* With the box and the damage that go with each picture: another while the ball is over his head. True at each new
 * picture. */
bool ball_carrier_animates(u8 x, u8 which, bool *r_ended)
{
    bool ended;

    SET16(arg[0], rd16(0x8FAD + which));
    bool steps = animate_step(x, NULL, &ended);
    u8 ball_at = rd(0x8F90 + (u8)(obj.picture[x] - 0x43));
    obj.box_x[x] = rd(0x8F9F + ball_at);
    obj.box_y[x] = rd(0x8FA6 + ball_at);
    obj.harm[x] = rd(0x8F8C + (ball_at != 0));
    obj.score[x] = rd(0x8F8E + (ball_at != 0));
    if (r_ended) *r_ended = ended;
    return steps;
}
