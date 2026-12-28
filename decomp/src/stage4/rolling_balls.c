/* The stone balls of stage 4, and the fleamen that run on top of them. A ball rolls to one side, falls where the floor
 * ends, lies still for a moment after a hard fall, and turns round at a wall; on firm stairs it may bounce back the
 * way it came. The hero can stand on it and is taken along, faster than the ball itself, as its top is. In some rooms
 * they keep coming from above. Those of the tall shaft, with its platforms and its giant, are made by stone_balls.c:
 * they know where the shaft's floor ends and don't feel for it. */
#include "../hero/hero.h"

enum { FLEAMAN_ON_BALL = 0x2E, GIANT = 0xBF, STONE_BALL = 0xC5 };            /* kinds */
enum { RIDES_LIFT = 1, BALL_FALLS, BALL_ROLLS, BALL_TIPS_OVER, BALL_LIES };  /* a ball's states */
enum { OF_THE_SHAFT = 0x80, ROLLS_LEFT = 1 };                /* its parameter */
enum { SHAPES = 0x971A };                                    /* ground_shape_at */
enum { HALF_BALL = 16 };

#define balls_lift obj.v4                                    /* the platform's slot */
#define lies_for obj.v3                                      /* frames */
#define stands_on obj.timer                                  /* a fleaman: the slot of the ball, or of the giant */

/* ---- the fleaman ---- */

/* It runs against the way the ball rolls. When the giant has lifted the ball it stands on that; without either it is
 * gone. */
void fleaman_on_ball_works(u8 x)
{
    enum { ABOVE = 23 };
    u8 on;

    if (obj.state[x] == 0) {
        object_set_up(x, &on);                               /* (not the ball's slot: a slip, for this one frame) */
        obj.picture[x] = 0;
        if (obj.param[x] & OF_THE_SHAFT) obj.flags[x] |= 2;
        obj.traits2[x] = (obj.traits2[x] & 0xE3) | 8;
    } else {
        animate(x, 0xD9F0);
        on = stands_on[x];
        if (obj.kind[on] == GIANT) {
            set_x(x, AT_X(on) + (s8)obj.box_x[on]);
            set_y(x, AT_Y(on) + (s8)obj.box_y[on] - ABOVE);
            return;
        }
        if (obj.kind[on] != STONE_BALL) {
            object_clear(x);
            return;
        }
        obj.x[x] = obj.x[on];
        obj.x_page[x] = obj.x_page[on];
        set_y(x, AT_Y(on) - ABOVE);
        if (obj.state[on] == BALL_FALLS) return;
    }
    obj.left[x] = (s8)obj.speed_x[on] < 0;
}

/* ---- the ball ---- */

void stone_ball_works(u8 x)
{
    /* 0 stone_ball_set_up, 1 stone_ball_rides_lift, 2 stone_ball_falls, 3 stone_ball_rolls, 4 stone_ball_tips_over,
       5 stone_ball_lies */
    run_nth(0xDA07, obj.state[x], x);
}

void stone_ball_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.state[x]++;                                          /* BALL_FALLS */
    if (obj.param[x] & OF_THE_SHAFT) {
        obj.flags[x] |= 2;
        obj.state[x]++;                                      /* BALL_ROLLS */
        if (balls_lift[x] != 0) obj.state[x] = RIDES_LIFT;
    }
    obj.speed_x_part[x] = 0x40;
    if (obj.param[x] & ROLLS_LEFT) turn_speed_x(x);
}

/* What it has moved by with the platform becomes its speed, and the hero's. */
void stone_ball_rides_lift(u8 x)
{
    u8 lift = balls_lift[x];
    u16 was_x = obj.x[x] << 8 | obj.x_part[x], was_y = obj.y[x] << 8 | obj.y_part[x];
    obj.v5[x] = was_x;
    obj.v6[x] = was_x >> 8;
    obj.v7[x] = was_y;
    obj.v8[x] = was_y >> 8;
    obj.x[x] = obj.x[lift];
    obj.x_page[x] = obj.x_page[lift];
    obj.y_part[x] = obj.y_part[lift];
    set_y(x, AT_Y(lift) + 8);
    set_speed_x(x, (obj.x[x] << 8 | obj.x_part[x]) - was_x);
    set_speed_y(x, (obj.y[x] << 8 | obj.y_part[x]) - was_y);
    stone_ball_carries_hero(x);
}

void stone_ball_falls(u8 x)
{
    enum { HARD = 2, LANDS_HARD = 0x2C };                    /* pixels a frame; a sound */

    stone_ball_carries_hero(x);
    stone_ball_goes_on(x);
    object_moves_y(x);
    if (!(obj.param[x] & OF_THE_SHAFT)) {
        bool nothing;
        u8 ground = stone_ball_finds_ground(x, &nothing);
        if (!nothing) {
            bool hard = obj.speed_y[x] >= HARD;
            obj.state[x]++;                                  /* BALL_ROLLS */
            if (hard && (SEEN_PAGE(x) | obj.y_page[x]) == 0) {
                obj.state[x] = BALL_LIES;
                lies_for[x] = 0x10;
                play_sound(LANDS_HARD);
            }
            if (hard && (ground & FIRM_STAIRS)) turn_speed_x(x);
            stone_ball_comes_up(x);
            set_speed_y(x, 0);
            stone_ball_turns(x);
            return;
        }
    }
    stone_ball_gets_faster(x);
    stone_ball_turns(x);
}

/* The shaft's floor ends at the platforms on the right; on the left the ball rolls out of the picture. */
void stone_ball_rolls(u8 x)
{
    enum { SHAFT_FLOOR_ENDS = 0xA2, OUT_OF_SHAFT = 0xF0 };
    bool nothing;

    stone_ball_carries_hero(x);
    stone_ball_goes_on(x);
    if (obj.param[x] & OF_THE_SHAFT) {
        if (obj.x_page[x] != 0 && obj.x[x] == OUT_OF_SHAFT) {
            object_clear(x);
            return;
        }
        nothing = obj.x_page[x] == 0 && obj.x[x] == SHAFT_FLOOR_ENDS;
    } else {
        stone_ball_ground_below(x, &nothing);
        if (!nothing) stone_ball_comes_up(x);
    }
    if (nothing) {
        obj.timer[x] = 0;                                    /* (nobody reads these three) */
        obj.v1[x] = 0;
        obj.v2[x] = obj.speed_x[x];
        obj.state[x]++;
    }
    stone_ball_turns(x);
}

void stone_ball_tips_over(u8 x)
{
    stone_ball_carries_hero(x);
    obj.state[x] = BALL_FALLS;
    stone_ball_turns(x);
}

void stone_ball_lies(u8 x)
{
    stone_ball_carries_hero(x);
    if (--lies_for[x] == 0) obj.state[x] = BALL_ROLLS;
}

/* ---- what it does in these states ---- */

/* The level at a place of the picture. Leaves in tmp[0] and tmp[2] how far in the cell of 8 pixels it is, across and
 * down. */
static u8 level_at(int at_x, int at_y)
{
    SET16(tmp[0], at_x);
    SET16(tmp[2], at_y);
    return ground_shape_at(SHAPES, NULL);
}

static u8 floor_at(int at_x, int at_y, bool *nothing)
{
    u8 ground = level_at(at_x, at_y) & (SOLID | FIRM_STAIRS);
    if (nothing) *nothing = ground == 0;
    return ground;
}

/* Under it to the left, to the right, and in the middle. Gives tmp[2]: so deep is it in the ground. */
u8 stone_ball_finds_ground(u8 x, bool *nothing)
{
    u8 ground = floor_at(AT_X(x) - 12, AT_Y(x) + 9, nothing);
    if (ground == 0) ground = floor_at(AT_X(x) + 12, AT_Y(x) + 9, nothing);
    return ground != 0 ? ground : stone_ball_ground_below(x, nothing);
}

/* Gives tmp[2], too. */
u8 stone_ball_ground_below(u8 x, bool *nothing)
{
    return floor_at(AT_X(x), AT_Y(x) + HALF_BALL, nothing);
}

/* Takes tmp[2]. */
void stone_ball_comes_up(u8 x)
{
    add_y(x, -tmp[2]);
    obj.y_part[x] = 0;
}

void stone_ball_gets_faster(u8 x)
{
    enum { FASTEST = 4 };

    add_speed_y(x, 0x0010);
    if (obj.speed_y[x] >= FASTEST) set_speed_y(x, FASTEST << 8);
}

/* To the side, and back from a wall. (At one on its left it is first put further in, by up to 7 pixels: a slip.) */
void stone_ball_goes_on(u8 x)
{
    object_moves_x(x);
    if (obj.param[x] & OF_THE_SHAFT) return;
    bool left = (s8)obj.speed_x[x] < 0;
    if (!(level_at(AT_X(x) + (s16)nth(0xDB0A, left) - 1, AT_Y(x) + 14) & WALL)) return;
    obj.x[x] += left ? rd(0xDB02 + tmp[0]) : -tmp[0];
    turn_speed_x(x);
}

/* Eight pictures of it, sixteen frames each. */
void stone_ball_turns(u8 x)
{
    enum { FIRST_TURN = 0x3B, LAST_TURN = 0x42 };

    if (++obj.anim_wait[x] != 0x10) return;
    obj.anim_wait[x] = 0;
    if ((s8)obj.speed_x[x] < 0) {
        if (++obj.picture[x] == LAST_TURN + 1) obj.picture[x] = FIRST_TURN;
    } else {
        if (--obj.picture[x] == FIRST_TURN - 1) obj.picture[x] = LAST_TURN;
    }
}

/* It is round: the further from its middle the hero stands, the lower. */
void stone_ball_carries_hero(u8 x)
{
    enum { FLAT_TOP = 6, HEIGHTS = 0xDB74, HEIGHTS_END = 16 };

    u8 across = distance_x(x, NULL);
    across = across < FLAT_TOP ? 0 : across - FLAT_TOP;
    if (across >= HEIGHTS_END) across = HEIGHTS_END - 1;
    tmp[8] = 0x17;
    tmp[9] = 0x16 + rd(HEIGHTS + across);
    if (!hero_lands_on(x)) return;
    game.hero_flags |= CARRIED_DOWN | CARRIED_ACROSS | ON_OBJECT;
    game.carried_y = obj.speed_y[x];
    game.carried_y_part = obj.speed_y_part[x];
    /* One and a half times its speed. The sum of the low bytes goes over when it rolls to the left, and only then. */
    s16 half = (s16)(obj.speed_x[x] << 8 | obj.speed_x_part[x]) >> 1;
    game.carried_x_part = obj.speed_x_part[x] + half;
    game.carried_x = obj.speed_x[x] + (half >> 8) + (obj.speed_x[x] >> 7);
}

/* ---- where they come from: an object above the room ---- */

enum { BY_THE_PICTURE = 0, FROM_ONE_PLACE };                 /* its parameter: where to */
/* the next one comes when the last is so far across and down, for each of the two */
enum { LAST_IS_ACROSS = 0xDDC0, LAST_IS_DOWN = 0xDDC2 };
/* for the first: by how far down the picture is in the room, in steps of 8 pixels */
enum { COMES_AT_X = 0xDDC4, COMES_AT_Y = 0xDE05, COMES_AT_Y_PAGE = 0xDE46, COMES_WITH = 0xDE87 };

static bool last_ball_is_near(u8 param)
{
    for (u8 ball = OBJECTS_START; ball < SLOTS; ball++) {
        if (obj.kind[ball] != STONE_BALL || obj.x_page[ball] != 0) continue;
        if ((s8)obj.y_page[ball] < 0) return true;
        if (obj.y_page[ball] != 0) continue;
        if (obj.x[ball] < rd(LAST_IS_ACROSS + param) || obj.y[ball] < rd(LAST_IS_DOWN + param)) return true;
    }
    return false;
}

/* Just above the picture where the ball would be on its way down, or at the room's top. */
static void place_ball(u8 ball)
{
    enum { ROOMS_TOP = 0x40 };

    int layer_y = layers.y_page[0] << 8 | layers.y[0];
    u8 step = layer_y >> 3;
    obj.x[ball] = rd(COMES_AT_X + step);
    if ((s8)rd(COMES_AT_Y + step) < 0) {
        obj.y[ball] = rd(COMES_AT_Y + step);
        obj.y_page[ball] = rd(COMES_AT_Y_PAGE + step);
    } else {
        set_y(ball, ROOMS_TOP - layer_y);
    }
    obj.param[ball] = rd(COMES_WITH + step);
}

/* Three of four have a fleaman on them; those from one place all have. */
void stone_balls_come(u8 x)
{
    u8 ball, fleaman;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.y_page[x]--;
        return;
    }
    if (game.exit != 0 || last_ball_is_near(obj.param[x])) return;
    if (!free_slot_from_30(&ball, NULL)) return;
    object_make(STONE_BALL, x, ball);
    if (obj.param[x] == BY_THE_PICTURE) {
        place_ball(ball);
        random_next(NULL);
        if ((game.random & 3) == 0) return;
    } else {
        obj.x[ball] = 0x90;
        set_y(ball, 0x0008);
        obj.param[ball] = ROLLS_LEFT;
    }
    game.other = ball;
    if (!free_slot_from_30(&fleaman, NULL)) return;
    object_make(FLEAMAN_ON_BALL, x, fleaman);
    stands_on[fleaman] = game.other;
}
