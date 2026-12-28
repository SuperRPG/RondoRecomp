/* The pendulums of the great clock (stage 7, the hall with the statues). Two hang side by side from the ceiling and
 * swing against each other; the hero can stand on the weights and be carried from one to the other.
 *
 * Each is an object for the pivot, ten links of the chain and the weight, in twelve slots one after another. Only the
 * pivot reckons with an angle. The others hang from the one before them by what its way was a frame ago, so the chain
 * bends. */
#include "objects.h"
#include "../hero/hero.h"

enum { PENDULUM = 0xAA };                                    /* the kind, made only once */
enum { LEFT_SLOT = 0x18, RIGHT_SLOT = 0x24 };                /* where the two begin */
enum { PARTS_AFTER_PIVOT = 11, LINK_LENGTH = 15, HANGS_DOWN = 0x40 };

#define part_is obj.timer
enum { PIVOT, LINK, WEIGHT, LAST_LINK };                     /* the last link is behind the weight */
#define other_pivot obj.param                                /* of the pivot: the other pendulum's slot */
#define swing_clock obj.v1                                   /* of the pivot: 256 frames to and fro */
#define hangs_from obj.v2                                    /* the slot before it */
#define was_at_x obj.v4
#define was_at_x_part obj.v3
#define part_angle obj.v7

/* the way from the part before it and its angle, for the next frame */
#define next_x obj.v9
#define next_x_part obj.v8
#define next_y obj.hit
#define next_y_part obj.weapon
#define next_angle obj.v5

void pendulum_part_works(u8 x)
{
    /* 0 pendulum_part_set_up, 1 to 6 pendulum_swings */
    run_nth(0xD3F5, obj.state[x], x);
}

/* Whichever pendulum comes onto the screen first makes the other one, a screen further on. */
void pendulum_part_set_up(u8 x)
{
    enum { WEIGHT_PICTURE = 0x39, LINK_PICTURE };

    object_set_up(x, NULL);
    if (part_is[x] == LAST_LINK) return;
    if (part_is[x] == WEIGHT) {
        obj.picture[x] = WEIGHT_PICTURE;
        return;
    }
    obj.picture[x] = LINK_PICTURE;
    next_x[x] = -11;
    next_y[x] = 11;
    if (part_is[x] != PIVOT) return;

    swing_clock[x] = 0x40;
    u8 other = other_pivot[x];
    if (obj.kind[other] == PENDULUM) {
        swing_clock[x] = swing_clock[other] ^ 0x80;
    } else {
        other = x == LEFT_SLOT ? RIGHT_SLOT : LEFT_SLOT;
        object_clear(other);
        object_make(PENDULUM, x, other);
        other_pivot[other] = x;
        obj.x_page[other] += x == LEFT_SLOT ? 1 : -1;
    }
    u8 weight = x + PARTS_AFTER_PIVOT;
    for (u8 part = x + 1; part <= weight; part++) {
        object_clear(part);
        object_make(PENDULUM, x, part);
        part_is[part] = LINK;
        next_angle[part] = 0x5C;
        hangs_from[part] = part - 1;
    }
    part_is[weight - 1] = LAST_LINK;
    part_is[weight] = WEIGHT;
}

/* What was kept for this frame counts now, and the one before it gives what is kept for the next. */
static void takes_turn(u8 *now, u8 *next, u8 before)
{
    *now = *next;
    *next = before;
}

static void weight_carries_hero(u8 x)
{
    enum { FLAT = 6, HEIGHTS = 0xD5B0 };                     /* so far from its middle the top is level */

    set_speed_x(x, (obj.x[x] << 8 | obj.x_part[x]) - (was_at_x[x] << 8 | was_at_x_part[x]));
    u8 distance = distance_x(x, NULL);
    u8 down_slope = distance < FLAT ? 0 : distance - FLAT;
    if (down_slope > 0x0F) down_slope = 0x0F;
    tmp[9] = rd(HEIGHTS + down_slope) + 0x16;
    tmp[8] = 0x17;
    if (!hero_lands_on(x)) return;
    game.hero_flags |= CARRIED_ACROSS | ON_OBJECT;
    game.carried_x = obj.speed_x[x];
    game.carried_x_part = obj.speed_x_part[x];
}

void pendulum_swings(u8 x)
{
    enum { LINK_PICTURES = 0x3A };                           /* one for every eight steps of the angle */

    if (part_is[x] == PIVOT) {
        swing_clock[x]++;
        SET16(tmp[0], 0x1E00);                               /* 42 degrees to each side */
        sine_times(swing_clock[x]);
        part_angle[x] = HANGS_DOWN + arg[5] + (arg[4] >> 7);
        SET16(tmp[0], LINK_LENGTH << 8);
        set_speed_by_angle(part_angle[x], x);
    } else {
        u8 before = hangs_from[x];
        was_at_x[x] = obj.x[x];
        was_at_x_part[x] = obj.x_part[x];
        takes_turn(&obj.speed_x[x], &next_x[x], obj.speed_x[before]);
        takes_turn(&obj.speed_x_part[x], &next_x_part[x], obj.speed_x_part[before]);
        takes_turn(&obj.speed_y[x], &next_y[x], obj.speed_y[before]);
        takes_turn(&obj.speed_y_part[x], &next_y_part[x], obj.speed_y_part[before]);
        takes_turn(&part_angle[x], &next_angle[x], part_angle[before]);
        copy_place(before, x);
        object_moves(x);
        if (part_is[x] == WEIGHT) weight_carries_hero(x);
        if (part_is[x] >= WEIGHT) return;
    }
    obj.picture[x] = LINK_PICTURES + ((u8)(part_angle[x] - 0x1C) >> 3);
}
