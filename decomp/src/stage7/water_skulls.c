/* The skulls of water in the clock tower (stage 7). They form in the water that falls beside the wheels: it splashes,
 * a blue skull appears in it, and then this floats after the hero, faster and faster, until it is hit and bursts into
 * drops. */
#include "objects.h"

enum { WATER_SKULL = 0x32, WATER_DROP = 0x34 };              /* kinds */
enum { BURSTS = 3 };                                         /* a state */
enum { DEAD = 0x80 };                                        /* obj.traits */

/* ---- where they come from: an invisible object in the water, while it is on the screen ---- */

#define next_in obj.timer                                    /* frames, in both */
#define next_in_low obj.v1


void water_skulls_come(u8 x)
{
    enum { SKULLS = 0x1C, END = 0x20 };                      /* slots: four skulls at once at most */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        random_next(NULL);
        next_in_low[x] = (game.random & 0x3F) + 0x40;
        return;
    }
    if (obj.y_page[x] != 0) return;
    if ((next_in[x] | next_in_low[x]) != 0) {
        add_pair(&next_in[x], &next_in_low[x], -1);
        return;
    }
    for (u8 slot = SKULLS; slot < END; slot++) {
        if (obj.kind[slot] != 0) continue;
        object_make(WATER_SKULL, x, slot);
        random_next(NULL);
        set_pair(&next_in[x], &next_in_low[x], (game.random & 0x3F) + 0x0100);
        return;
    }
    random_next(NULL);
    next_in_low[x] = (game.random & 0x3F) + 0x40;
}

/* ---- the skull ---- */

#define skull_course obj.v1                                  /* the angle it floats at */
#define skull_speed obj.v2
#define skull_speed_part obj.v3
#define skull_waits obj.v4
#define skull_ticks obj.v5                                   /* counts its frames */

void water_skull_works(u8 x)
{
    skull_ticks[x]++;
    water_skull_dies_when_beaten(x);
    /* 0 water_skull_set_up, 1 water_skull_takes_shape, 2 water_skull_floats, 3 water_skull_bursts */
    run_nth(0xB61D, obj.state[x], x);
}

void water_skull_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD)) return;
    obj.side[x] = 0;
    skull_waits[x] = 0x20;
    obj.picture[x] = 0;
    obj.state[x] = BURSTS;
}

void water_skull_set_up(u8 x)
{
    object_set_up(x, NULL);
    skull_waits[x] = 0x40;
}

/* Drops splash; then the skull is there, in the water's own colors, and nothing can be done to it yet. */
void water_skull_takes_shape(u8 x)
{
    enum { SKULL = 0x0E, WATER_COLORS = 0x10, AN_ENEMY = 2 };
    u8 drop;

    if (obj.step[x] == 0) {
        if ((skull_waits[x] & 7) == 0 && free_slot_from_30(&drop, NULL)) {
            object_make(WATER_DROP, x, drop);
            random_next(NULL);
            obj.param[drop] = game.random & 7;
        }
        if (--skull_waits[x] != 0) return;
        skull_waits[x] = 0x20;
        obj.picture[x] = SKULL;
        obj.palette[x] = WATER_COLORS;
        obj.step[x]++;
        return;
    }
    if (--skull_waits[x] != 0) return;
    obj.side[x] = AN_ENEMY;
    obj.palette[x] = 0;
    obj.state[x]++;
}

void water_skull_floats(u8 x)
{
    if (AT_Y(x) < -0x20 || AT_Y(x) >= 0x0120) {
        object_clear(x);
        return;
    }
    animate(x, 0xB70D);
    obj.left[x] = way_to_hero(x) & 1;
    if (!(skull_ticks[x] & 1)) {
        u8 wanted = angle_to_hero(x);
        tmp[0] = 1;
        tmp[1] = skull_course[x];
        tmp[2] = wanted;
        skull_course[x] = turn_angle_towards();
    }
    if (skull_speed_part[x] < 0xA0) add_pair(&skull_speed[x], &skull_speed_part[x], 2);
    SET16(tmp[0], skull_speed[x] << 8 | skull_speed_part[x]);
    set_speed_by_angle(skull_course[x], x);
    object_moves(x);
}

void water_skull_bursts(u8 x)
{
    u8 drop;

    for (int n = 5; n > 0 && free_slot_from_30(&drop, NULL); n--) {
        object_make(WATER_DROP, x, drop);
        obj.param[drop] = n;
    }
    object_clear(x);
}

/* A drop, or a little spray of them. obj.param: which way it flies, one of eight. */
void water_drop_works(u8 x)
{
    enum { PICTURES = 0x13, SPEEDS = 0xB773 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        random_next(NULL);
        obj.picture[x] = PICTURES + (game.random & 3);
        u16 speed = SPEEDS + (u8)(obj.param[x] << 2);
        set_speed_x(x, rd16(speed));
        set_speed_y(x, rd16(speed + 2));
        return;
    }
    if (AT_Y(x) >= 0x0100) {
        object_clear(x);
        return;
    }
    gravity(x);
    object_moves(x);
}
