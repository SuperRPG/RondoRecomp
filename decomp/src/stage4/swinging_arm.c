/* The knob with an arm of links that swings round it (stage 4), of two sorts. One whirls round and round, all of it
 * spiked, with a big spiked ball at the end. A weapon that hits a link turns that one round: it goes the other way
 * from then on, and the arm folds up. The other sort has two arms of bare links, one with a step at its end that takes
 * the hero along, the other with the ball. They swing over the top from one side to the other, each to where the other
 * comes from.
 *
 * (The code has a third sort, one that curls up. No room has it.)
 *
 * The knob makes the others, in the slots behind it. Each hangs on the one before it, at an angle of its own; the arm
 * grows to its length when it appears. */
#include "../hero/hero.h"

enum { SPIKED_BALL = 0xAC, SWINGING_LINK = 0xBA };           /* kinds */
enum { TWO_ARMS = 0, WHIRLS = 0x80 };                        /* obj.param; anything between is the sort that curls */
enum { KNOB, LINK, STEP, BALL };                             /* arm_part */
enum { CURLS = 3, GOES_CLOCKWISE = 5 };                      /* states */
/* angles: 0 is right, 40 down */
enum { NEARLY_RIGHT = 0x0E, NEARLY_LEFT = 0x72, STARTS_UP = 0xE0 };
/* slots, their low four bits: the knob is in the first of sixteen, $20 (in a wide picture perhaps $10: objects/parts.c) */
enum { ARM_SLOTS_END = 0x0C, CURL_KEEPS_SPIKES = 3, CURL_OUTER = 4 };
#define arm_slot(x) ((x) & 0x0F)
enum { LONGEST = 15 };

#define arm_part obj.timer
#define arm_angle obj.v1
#define arm_angle_part obj.v8
#define arm_hangs_on obj.v2                                  /* the slot of the one before it */
#define arm_length obj.v7
#define was_x obj.v4                                         /* its place before it moved */
#define was_x_part obj.v3
#define was_y obj.v6
#define was_y_part obj.v5
#define cannot_be_hit obj.v11

void swinging_arm_works(u8 x)
{
    /* 0 swinging_arm_set_up, 1 platform_arm_goes_right, 2 platform_arm_goes_left, 3 curling_arm_goes_on,
       4 curling_arm_goes_back, 5 whirling_arm_goes_clockwise, 6 whirling_arm_goes_counterclockwise,
       7 swinging_arm_stands_still (none ever gets there) */
    run_nth(0xBD54, obj.state[x], x);
}

void swinging_arm_stands_still(void)
{
}

void swinging_arm_bare_link(u8 x)
{
    obj.picture[x] = 0x60;
    obj.harm[x] = 0;
}

/* `links` more of them from slot `to` on, the last one being something else. Gives the slot after them. */
static u8 make_arm(u8 x, u8 to, u8 links, u8 angle, u8 last)
{
    for (; links != 0; links--) {
        object_clear(to);
        object_make(SWINGING_LINK, x, to);
        arm_part[to] = LINK;
        obj.param[to] = obj.param[x];
        arm_angle[to] = angle;
        arm_hangs_on[to] = to - 1;
        to++;
    }
    arm_part[to - 1] = last;
    return to;
}

static void make_arms(u8 x)
{
    u8 slot = x + 1;
    if (obj.param[x] == TWO_ARMS) slot = make_arm(x, slot, 5, NEARLY_RIGHT, STEP);
    u8 first = slot;
    slot = make_arm(x, slot, obj.param[x] & WHIRLS ? 7 : 6, obj.param[x] == TWO_ARMS ? NEARLY_LEFT : STARTS_UP, BALL);
    arm_hangs_on[first] = x;
    while (arm_slot(slot) != ARM_SLOTS_END) object_clear(slot++);
}

void swinging_arm_set_up(u8 x)
{
    switch (arm_part[x]) {
    case BALL:
        obj.kind[x] = SPIKED_BALL;
        object_set_up(x, NULL);
        obj.picture[x] = 0x5C;
        break;
    case STEP:
        object_set_up(x, NULL);
        obj.harm[x] = 0;
        obj.sheet[x] = 6;
        obj.picture[x] = 0x5F;
        return;
    case LINK:
        object_set_up(x, NULL);
        break;
    default:
        object_set_up(x, NULL);
        obj.picture[x] = 0x5D;
        make_arms(x);
        return;
    }
    if (obj.param[x] & WHIRLS) {
        obj.state[x] = GOES_CLOCKWISE;
        return;
    }
    if (obj.param[x] == TWO_ARMS) {
        if (arm_part[x] != BALL) swinging_arm_bare_link(x);
        return;
    }
    if (arm_part[x] != BALL && arm_slot(x) != CURL_KEEPS_SPIKES) swinging_arm_bare_link(x);
    obj.state[x] = CURLS;
}

/* ---- the arm that whirls ---- */

void whirling_arm_goes_counterclockwise(u8 x)
{
    add_pair(&arm_angle[x], &arm_angle_part[x], -0x0180);
    if (obj.hit_by[x] == 0) {
        swinging_arm_follows(x);
        return;
    }
    obj.state[x]--;
    whirling_arm_is_struck(x);
}

void whirling_arm_goes_clockwise(u8 x)
{
    add_pair(&arm_angle[x], &arm_angle_part[x], 0x0180);
    if (obj.hit_by[x] == 0) {
        swinging_arm_follows(x);
        return;
    }
    obj.state[x]++;
    whirling_arm_is_struck(x);
}

void whirling_arm_is_struck(u8 x)
{
    cannot_be_hit[x] = 0x10;
    swinging_arm_follows(x);
}

/* ---- the one that would curl up: the outer links turn twice as fast ---- */

void curling_arm_goes_back(u8 x)
{
    arm_angle[x] -= arm_slot(x) >= CURL_OUTER ? 2 : 1;
    if (arm_angle[x] == 0) obj.state[x]--;
    swinging_arm_follows(x);
}

void curling_arm_goes_on(u8 x)
{
    if (arm_slot(x) >= CURL_OUTER) arm_angle[x] += 2;
    else if (++arm_angle[x] == 0) obj.state[x]++;
    swinging_arm_follows(x);
}

/* ---- the two arms: over the top, and back the same way ---- */

void platform_arm_goes_left(u8 x)
{
    if (arm_angle[x] == NEARLY_LEFT) obj.state[x]--;
    else arm_angle[x]--;
    swinging_arm_follows(x);
}

void platform_arm_goes_right(u8 x)
{
    if (arm_angle[x] == NEARLY_RIGHT) obj.state[x]++;
    else arm_angle[x]++;
    swinging_arm_follows(x);
}

/* ---- all of them ---- */

/* To its place at its angle from the one it hangs on. What it has moved by that becomes its speed, which is the hero's
 * too as long as they stand on the step. The two arms go round in an ellipse, three quarters as wide as it is high. */
void swinging_arm_follows(u8 x)
{
    if (arm_part[x] == KNOB) return;
    tmp[0] = 0;
    tmp[1] = arm_length[x];
    if (arm_length[x] != LONGEST) arm_length[x]++;
    set_speed_by_angle(arm_angle[x], x);
    if (obj.param[x] == TWO_ARMS) {
        s16 half = (s16)(obj.speed_x[x] << 8 | obj.speed_x_part[x]) >> 1;
        set_speed_x(x, half + (half >> 1));
    }
    was_y[x] = obj.y[x];
    was_y_part[x] = obj.y_part[x];
    was_x[x] = obj.x[x];
    was_x_part[x] = obj.x_part[x];
    copy_place(arm_hangs_on[x], x);
    object_moves(x);
    set_speed_x(x, (obj.x[x] << 8 | obj.x_part[x]) - (was_x[x] << 8 | was_x_part[x]));
    set_speed_y(x, (obj.y[x] << 8 | obj.y_part[x]) - (was_y[x] << 8 | was_y_part[x]));
    if (arm_part[x] != STEP) return;
    SET16(tmp[8], 0x1E18);
    if (!hero_lands_on(x)) return;
    game.hero_flags |= CARRIED_ACROSS;
    game.carried_x = obj.speed_x[x];
    game.carried_x_part = obj.speed_x_part[x];
}
