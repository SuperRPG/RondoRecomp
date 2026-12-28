/* The spiked ball on a chain that whirls round a knob in the wall (stage 4): a ball with seven links in the slots
 * before it. It hangs straight down first. Then each part swings on its own from the one before it, and begins a
 * little later than that one, so the chain bends. Its first link is on the knob and stays there; when that has
 * gone out of sight, all the others go, one after another. */
#include "objects.h"

enum { CHAIN_LINK = 0xC4, LINKS = 7, DOWN = 0x40 };

#define which_chain obj.param                                /* how wide it swings, how late each part begins */
#define swing_angle obj.timer
#define swing_angle_part obj.v1
#define swing_phase obj.v2
#define link_place obj.v3                                    /* 0 on the knob, LINKS the ball */
#define waits_for obj.v4

static u8 frames_to_wait(u8 x)
{
    return rd(0xC430 + (u8)((which_chain[x] << 3) + link_place[x]));
}

/* ---- the ball ---- */

void chained_ball_works(u8 x)
{
    /* 0 chained_ball_set_up, 1 chain_link_waits, 2 chained_ball_swings */
    run_nth(0xC3E1, obj.state[x], x);
}

void chained_ball_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.side[x] = 0x82;
    swing_angle[x] = DOWN;
    link_place[x] = LINKS;
    for (int n = 0; n < LINKS; n++) {
        u8 link = x - LINKS + n;
        object_clear(link);
        object_make(CHAIN_LINK, x, link);
        which_chain[link] = which_chain[x];
        link_place[link] = n;
    }
    waits_for[x] = frames_to_wait(x);
}

void chained_ball_swings(u8 x)
{
    if (obj.kind[x - 1] != CHAIN_LINK) {
        object_clear(x);
        return;
    }
    copy_place_from(x, x - 1);
    SET16(tmp[0], 0x1000);                                   /* 16 pixels from the last link */
    set_speed_by_angle(swing_angle[x], x);
    chain_link_swings(x);
}

/* ---- the links ---- */

void chain_link_works(u8 x)
{
    /* 0 chain_link_set_up, 1 chain_link_waits, 2 chain_link_hangs */
    run_nth(0xC4E8, obj.state[x], x);
}

void chain_link_set_up(u8 x)
{
    object_set_up(x, NULL);
    swing_angle[x] = DOWN;
    obj.speed_y[x] = rd(0xC514 + link_place[x]);             /* to its place, in one step */
    object_moves_y(x);
    waits_for[x] = frames_to_wait(x);
}

/* The ball too: straight down from the one before it, until its turn has come. */
void chain_link_waits(u8 x)
{
    if (link_place[x] != 0) {
        copy_place_from(x, x - 1);
        tmp[0] = 0;
        tmp[1] = rd(0xC46F + link_place[x]);                 /* so far from it */
        set_speed_by_angle(swing_angle[x], x);
        object_moves(x);
    }
    if (--waits_for[x] == 0) obj.state[x]++;
}

void chain_link_hangs(u8 x)
{
    if (link_place[x] != 0) {
        if (obj.kind[x - 1] != CHAIN_LINK) {
            object_clear(x);
            return;
        }
        copy_place_from(x, x - 1);
        SET16(tmp[0], 0x0800);
        set_speed_by_angle(swing_angle[x], x);
        chain_link_swings(x);
        return;
    }
    s8 page = SEEN_PAGE(x);
    if (page < 0 ? SEEN_LOW(x) < 0xA0 : page > 0 && SEEN_LOW(x) >= 0x60) object_clear(x);
}

/* To its place at its angle, and the angle for the next frame. After a whole swing it starts over from straight
 * down. */
void chain_link_swings(u8 x)
{
    object_moves(x);
    SET16(tmp[0], nth(0xC4D0, which_chain[x]));
    cosine_times(swing_phase[x]);
    add_pair(&swing_angle[x], &swing_angle_part[x], PTR(arg[4]));
    swing_phase[x] += 2;
    if (swing_phase[x] != 0) return;
    swing_angle[x] = DOWN;
    swing_angle_part[x] = 0;
}
