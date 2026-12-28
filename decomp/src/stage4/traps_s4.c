/* What crushes, cuts and shoots in stage 4: the spiked blocks that go up and down on chains, the blades that turn on
 * an axle in the wall, the arrows that a floor switch sets off (switches_s4.c), and the spiked block that slides out
 * of the way once a button is down. The hero can stand on both sorts of block. */
#include "objects.h"

/* ---- the crusher: a block, and the chain it hangs on, which is an object of its own and moves it ---- */

#define crusher_stops obj.timer                              /* when what has its parameter's number is gone: never */
#define chains_crusher obj.param                             /* the block's slot */
#define crusher_top obj.timer                                /* the chain: how high the block hangs at the most */
#define chain_clock obj.v1
#define chain_length obj.v3
#define chain_length_part obj.v2

enum { CHAIN_LONGEST = 0x1F };                               /* of 32 pictures, each two pixels longer */

void crusher_s4_works(u8 x)
{
    u8 byte;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_y[x] = 0x10;
        return;
    }
    if (obj.state[x] == 1) {
        u8 bit = bit_of_number(obj.param[x], &byte);
        if (room_list.gone[byte] & bit) {
            crusher_stops[x]++;
            obj.state[x]++;
        }
    }
    SET16(tmp[8], 0x1618);
    hero_lands_on(x);
}

void crusher_hangs_at(u8 length, u8 x)
{
    obj.picture[x] = 0x33 - length;
    obj.y[chains_crusher[x]] = crusher_top[x] + (length << 1);
}

static void chain_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    crusher_top[x] = obj.y[chains_crusher[x]];
}

/* The chain that lets it down and pulls it up evenly. */
void hoisting_chain_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        chain_set_up(x);
        return;
    case 1:
        if (crusher_stops[chains_crusher[x]] != 0) {
            obj.state[x]++;
            return;
        }
        SET16(tmp[0], 0x0FFF);
        chain_clock[x]++;
        sine_times(chain_clock[x] << 1);
        crusher_hangs_at((arg[5] + 0x10) & CHAIN_LONGEST, x);
        return;
    }
}

/* Another, which holds it at the top for 64 frames, drops it, and pulls it up slowly. (No room has it.) */
void dropping_chain_works(u8 x)
{
    enum { DROPS_AT = 0x40, GOES_UP_AT = 0x80 };             /* frames */

    switch (obj.state[x]) {
    case 0:
        chain_set_up(x);
        return;
    case 1:
        break;
    default:
        return;
    }
    if (crusher_stops[chains_crusher[x]] != 0) {
        obj.state[x]++;
        return;
    }
    u8 frame = ++chain_clock[x];
    if (frame == 0) {
        set_speed_y(x, 0);
        set_pair(&chain_length[x], &chain_length_part[x], 0);
    }
    if (frame < DROPS_AT) {
        crusher_hangs_at(0, x);
    } else if (frame < GOES_UP_AT) {
        add_speed_y(x, 0x0010);
        add_pair(&chain_length[x], &chain_length_part[x], obj.speed_y[x] << 8 | obj.speed_y_part[x]);
        crusher_hangs_at(chain_length[x] < CHAIN_LONGEST ? chain_length[x] : CHAIN_LONGEST, x);
    } else {
        crusher_hangs_at((0xFF - frame) >> 2, x);
    }
}

/* ---- the blade on its axle: it is seen from the side, so it gets longer and shorter ---- */

void spinning_blade_works(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
    animate(x, 0xC1CE);
    obj.box_h[x] = rd(0xC1C6 + (u8)(obj.picture[x] - 3));
}

/* ---- the arrows in the wall: a floor switch starts the first, and each the next one a little later ---- */

#define arrows_next obj.param                                /* the next one's slot, or 0; bit 7: it flies on */
#define arrow_flies_for obj.timer                            /* frames */
/* once it is stuck in the hero: where, from their place */
#define stuck_across obj.speed_x_part
#define stuck_down obj.speed_y_part

enum { ARROW_SET_UP, ARROW_WAITS, ARROW_STARTS, ARROW_FLIES, ARROW_DROPS, ARROW_STICKS };      /* its states */
enum { FLIES_ON = 0x80 };

static void wall_arrow_in_flight(u8 x)
{
    enum { NEXT_ONE_AT = 0x25, HERO_IS_HIT_END = 3 };        /* obj.hit_by, that one */

    u8 by = obj.hit_by[x];
    if (by != 0 && by < HERO_IS_HIT_END) {
        stuck_across[x] = obj.x[x] - obj.x[HERO];
        stuck_down[x] = obj.y[x] - obj.y[HERO];
        obj.timer[x] = 0x10;
        wall_arrow_starts_next(x);
        obj.state[x] = ARROW_STICKS;
        return;
    }
    if (by == 0) {
        object_moves_x(x);
        if (--arrow_flies_for[x] != 0) {
            u8 next = arrows_next[x] & 0x7F;
            if (arrow_flies_for[x] == NEXT_ONE_AT && next != 0) obj.state[next]++;
            return;
        }
        if (arrows_next[x] & FLIES_ON) return;
    }
    /* struck down */
    wall_arrow_starts_next(x);
    set_speed_x(x, 0x0080);
    obj.speed_y[x] = -2;
    obj.state[x] = ARROW_DROPS;
}

void wall_arrow_works(u8 x)
{
    switch (obj.state[x]) {
    case ARROW_SET_UP:
        object_set_up(x, NULL);
        obj.box_x[x] = -8;
        obj.speed_x[x] = -4;
        arrow_flies_for[x] = 0x35;
        return;
    case ARROW_WAITS:
        return;
    case ARROW_STARTS:
        play_sound(6);
        mark_gone(x);
        obj.state[x]++;
        return;
    case ARROW_FLIES:
        wall_arrow_in_flight(x);
        return;
    case ARROW_DROPS:
        add_speed_y(x, 0x0020);
        object_moves(x);
        return;
    default:
        if (--obj.timer[x] == 0) {
            object_clear(x);
            return;
        }
        obj.x[x] = obj.x[HERO] + stuck_across[x];
        obj.y[x] = obj.y[HERO] + stuck_down[x];
    }
}

/* If that hasn't been started yet: this one has been stopped before its time for it came. */
void wall_arrow_starts_next(u8 x)
{
    u8 next = arrows_next[x] & 0x7F;
    if (next != 0 && obj.state[next] == ARROW_WAITS) obj.state[next]++;
}

/* ---- the block with spikes on its right side: 80 pixels to the right when the button of its number has been pressed
 * ---- */

void sliding_block_works(u8 x)
{
    enum { SPIKES = 0x14 };                                  /* the box that hurts: so far to the right */
    u8 byte;

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.box_x[x] = SPIKES;
        obj.speed_x[x] = 2;
        obj.timer[x] = 0x28;
        return;
    case 1: {
        u8 bit = bit_of_number(obj.param[x], &byte);
        if (!(room_list.gone[byte] & bit)) break;
        obj.state[x]++;
        return;
    }
    case 2:
        object_moves(x);
        if (--obj.timer[x] != 0) break;
        obj.state[x]++;
        return;
    }
    obj.box_x[x] = 0;                                        /* the hero stands on the block, not on the spikes */
    SET16(tmp[8], 0x2618);
    hero_lands_on(x);
    obj.box_x[x] = SPIKES;
}
