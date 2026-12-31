/* The hall of the last battle. When Dracula becomes a demon it goes, line by line, until only blue waves are left,
 * which flow on while they fight; when he is beaten it comes back in the same way. The picture is split for that
 * (system/split_effects.c: split_dissolves for bands of two lines, split_dissolves_coarse for the waves in bands of
 * eight).
 *
 * Also the moon behind the stairs and the hall's window, and the small lightning behind the demon. */
#include "final.h"

enum { SPLIT_DISSOLVES = 0x1A, SPLIT_DISSOLVES_COARSE };     /* game.raster */
enum { LINES = 0x70, BANDS = 0x1C };                         /* of the picture, in twos and in eights */
enum { GONE = 0x80 };                                        /* in `dissolve`; the rest: how far to the side */
enum { NONE = 0xFF };

#define waits_for obj.v1

void throne_hall_works(u8 x)
{
    /* 0 throne_hall_set_up, 1 does_nothing, 2 throne_hall_starts_to_go, 3 throne_hall_loses_line,
       4 throne_hall_waits, 5 throne_hall_waves_flow, 6 throne_hall_waves_end, 7 throne_hall_gets_line_back,
       8 does_nothing */
    run_nth(0xC146, obj.state[x], x);
}

void throne_hall_set_up(u8 x)
{
    object_set_up(x, NULL);
    for (int line = 0; line < LINES; line++) dissolve[line] = 0;
}

void throne_hall_starts_to_go(u8 x)
{
    game.raster = SPLIT_DISSOLVES;
    obj.state[x]++;
}

/* One that is gone, or one that isn't, by chance; after 16 that are the other way, the first there is. NONE: all are
 * the other way. */
static u8 find_line(u8 gone)
{
    u8 tries = 16;
    while (tries != 0) {
        random_next(NULL);
        u8 line = game.random & 0x7F;
        if (line >= LINES) continue;
        if ((dissolve[line] & GONE) == gone) return line;
        tries--;
    }
    for (u8 line = 0; line < LINES; line++) {
        if ((dissolve[line] & GONE) == gone) return line;
    }
    return NONE;
}

void throne_hall_loses_line(u8 x)
{
    u8 line = find_line(0);
    if (line != NONE) {
        dissolve[line] |= GONE;
        return;
    }
    colors_animate(0x85, 0x0B);
    waits_for[x] = 0x40;
    obj.state[x]++;
}

void throne_hall_waits(u8 x)
{
    if (--waits_for[x] != 0) return;
    obj.state[x]++;
    game.raster++;                                           /* SPLIT_DISSOLVES_COARSE */
}

/* Slowly at the top and the bottom, faster to the middle. As long as the boss's bar still goes down, that is, after
 * each hit, they flow back, twice as fast. Dracula ends this state. */
void throne_hall_waves_flow(u8 x)
{
#define odd_frame obj.timer
    odd_frame[x] = game.frame & 1;
    u8 life = obj.life[DRACULA];
    bool bar_goes_down = (s8)life >= 0 && life < game.boss_health_shown;

    for (u8 band = 0; band < BANDS; band++) {
        if (!(dissolve[band] & GONE)) continue;
        bool lower_half = band >= BANDS / 2;
        u8 from_edge = lower_half ? BANDS - 1 - band : band, moved;
        if (bar_goes_down) {
            moved = dissolve[band] + from_edge + 1 + (lower_half ? odd_frame[x] : 0);
        } else {
            moved = dissolve[band] - (from_edge / 2 + 1 + (from_edge & 1 ? odd_frame[x] : 0));
        }
        dissolve[band] = GONE | moved;
    }
}

void throne_hall_waves_end(u8 x)
{
    game.raster--;                                           /* SPLIT_DISSOLVES */
    obj.state[x]++;
}

void throne_hall_gets_line_back(u8 x)
{
    u8 line = find_line(GONE);
    if (line != NONE) {
        dissolve[line] = 0;
        return;
    }
    waits_for[x] = 0x40;
    game.raster = 0;
    obj.state[x]++;
}

/* ---- what is behind it ---- */

/* It goes with a layer of its own and hardly moves. */
void moon_behind_stairs_works(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    set_x(x, 0x0080);
}

/* One of four, somewhere across the picture. */
void far_lightning_works(u8 x)
{
    if (obj.state[x] != 0) {
        if (animation_ended(x, nth(0xC11D, obj.param[x]))) object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    random_next(NULL);
    obj.param[x] = game.random & 3;
    obj.x_page[x] = 0;
    set_y(x, 0x0078);
    random_next(NULL);
    u8 less = game.random & 0x1F;
    random_next(NULL);
    obj.x[x] = game.random - less + 0x10;
}
