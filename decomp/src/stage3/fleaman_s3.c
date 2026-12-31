/* Stage 3's fleamen (enemies/spear_guard.c and enemies/fleaman_skeleton.c have what the stages share). One sits until
 * the hero is near, another comes sliding down the railing of the chapel's great stairs; then they jump at the hero,
 * one jump after another. */
#include "objects.h"

enum { SLIDES = 2, GETS_READY };                             /* states */

static u16 place_in_level(u8 x)
{
    return (obj.x_page[x] << 8 | obj.x[x]) + (layers.x_page[0] << 8 | layers.x[0]);
}

void fleaman_s3_works(u8 x)
{
    fleaman_s3_behind_railing(x);
    /* 0 fleaman_s3_set_up, 1 fleaman_s3_waits, 2 fleaman_s3_slides_down, 3 fleaman_gets_ready, 4 fleaman_jumps,
       5 fleaman_is_in_the_air */
    run_nth(0xC72B, obj.state[x], x);
}

/* On the stairs it jumps behind the railing, but slides on it. */
void fleaman_s3_behind_railing(u8 x)
{
    enum { STAIRS_BEGIN = 0x0830 };

    bool on_stairs = obj.y[x] >= 0x50 && place_in_level(x) >= STAIRS_BEGIN;
    obj.behind[x] = on_stairs ? rd(0xC767 + obj.state[x]) : 0;
}

void fleaman_s3_set_up(u8 x)
{
    enum { SITS, COMES_DOWN_RAILING };                       /* obj.param; the bell's drops in */
    enum { IN_THE_AIR = 5 };

    object_set_up(x, NULL);
    switch (obj.param[x]) {
    case SITS:
        return;
    case COMES_DOWN_RAILING:
        obj.left[x] = 1;
        set_speed_x(x, 0x0140);
        set_speed_y(x, 0x00A0);
        obj.state[x] = SLIDES;
        return;
    default:
        obj.state[x] = IN_THE_AIR;
        return;
    }
}

void fleaman_s3_waits(u8 x)
{
    animate(x, 0xC7BE);
    obj.left[x] = way_to_hero(x) & 1;
    if (distance_x(x, NULL) < 0x60) obj.state[x] = GETS_READY;
}

/* Until the hero is near, or the railing ends. */
void fleaman_s3_slides_down(u8 x)
{
    enum { END_PAGE = 0x0A, END = 0x7C };

    object_moves(x);
    u16 at = place_in_level(x);
    bool at_end = at >> 8 >= END_PAGE && (u8)at >= END;
    if (distance_x(x, NULL) < 0x4C || at_end) obj.state[x]++;
}
