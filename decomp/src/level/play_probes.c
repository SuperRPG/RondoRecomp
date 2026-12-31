/* The entries of an area's program that the resident code and the objects come through (objects/probing.c, dissolving):
 * what the ground at a place is, and what the four places around an object find in it. The routines behind them are in
 * shapes.c, at other addresses in the areas where a stage ends (_end), whose program is a little longer. */
#include "../hero/hero.h"

/* where the routines for slopes and steps are listed, in both kinds of area */
enum { SLOPES = 0x971A, SLOPES_END = 0x9A2C };
enum { TELL_PLACES = 0x95AB, TELL_PLACES_END = 0x98BD, SPRITE_LOSES_DOT = 0x92DF };

u8 ground_at_entry(u16 slopes, bool *r_n)
{
    return ground_shape_at(slopes, r_n);
}

/* A sprite that dissolves: four more dots of it go. */
void picture_loses_dots_4(void)
{
    for (int n = 0; n < 4; n++) call_at(SPRITE_LOSES_DOT);
}

void probes_feel_here(u8 places, u8 x)
{
    call_at_ax(TELL_PLACES, places, x);
}

void probes_feel_here_end(u8 places, u8 x)
{
    call_at_ax(TELL_PLACES_END, places, x);
}

/* Only the top of the ground counts: where it goes on 8 pixels above a place, the place has found no floor. (Slopes
 * are left out.) The game's mistake: for a place in the first 8 lines of a screen it asks near the bottom of that same
 * screen and not of the one above, a line higher than meant.
 * gives tmp[0] to tmp[3], tmp[0xA] */
static void only_tops_stay(u16 places, u8 x, u16 slopes)
{
    enum { PLACES = 4, FLOOR = SLOPE | FIRM_STAIRS | SOLID };
    for (tmp[0xA] = 0; tmp[0xA] < PLACES; tmp[0xA]++) {
        u8 found = probes.kind[tmp[0xA]] & FLOOR;
        if (found == 0 || found & SLOPE) continue;
        u16 place = places + 4 * tmp[0xA];
        SET16(tmp[0], rd16(place) + AT_X(x));
        SET16(tmp[2], rd16(place + 2) + AT_Y(x));
        tmp[2] -= tmp[2] < 8 ? 9 : 8;
        if (ground_shape_at(slopes, NULL) & SOLID) probes.kind[tmp[0xA]] &= ~FLOOR;
    }
}

void probes_feel_tops_here(u8 size, u8 x, u16 sizes)
{
    four_places_told(size, x, sizes, SLOPES);
    only_tops_stay(nth(sizes, size), x, SLOPES);
}

void probes_feel_tops_here_end(u8 size, u8 x, u16 sizes)
{
    four_places_told(size, x, sizes, SLOPES_END);
    only_tops_stay(nth(sizes, size), x, SLOPES_END);
}

/* where stage 5 ends */
void probes_feel_tops_s5_end(u8 size, u8 x)
{
    enum { SIZES = 0xC511 };
    four_places_told_s5_end(size, x);
    only_tops_stay(nth(SIZES, size), x, SLOPES_END);
}
