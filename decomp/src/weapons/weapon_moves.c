/* What the weapons share: how they are put next to the hero, move, fall, start what they do, and feel the ground.
 * Several of these are there twice, once in Richter's code and once in Maria's: maria_weapon_starts is weapon_starts
 * with her table. */
#include "weapons.h"

enum { FASTEST_FALL = 7 };
enum { FLICKERS = 0x10 };                                    /* in obj.palette: drawn every other screen only */
enum { FAR_OUT = 0x40 };                                     /* pixels past the screen's sides */
enum { CARRIES = SOLID | SOFT | FIRM_STAIRS };              /* the shapes of the ground weapons come down on */

/* ---- in the hero's hand ---- */

/* The step of what the hero does in which something leaves the hand. */
bool throws_at_step(u8 step)
{
    return step == 4;
}

bool hero_throws_now(void)
{
    return throws_at_step(act_step[HERO]);
}

/* So many pixels in front of the hero's middle (tmp[4]) and below it (tmp[6]), both signed. */
void weapon_from_hero(u8 x)
{
    int front = (s8)tmp[4];
    if (obj.left[x] != 0) {
        front = -front;
        tmp[4] = front;
    }
    set_x(x, AT_X(HERO) + front);
    set_y(x, AT_Y(HERO) + (s8)tmp[6]);
}

void maria_weapon_at_hero(u8 x)
{
    SET16(tmp[0], AT_X(HERO));
    SET16(tmp[2], AT_Y(HERO));
    set_x(x, PTR(tmp[0]));
    set_y(x, PTR(tmp[2]));
}

void weapon_turned_as_hero(u8 x)
{
    obj.left[x] = obj.left[HERO];
}

/* Behind the background when the hero is. */
void weapon_behind_as_hero(u8 x)
{
    obj.behind[x] = obj.behind[HERO] << 1;
}

void weapon_faces(u8 x)
{
    weapon_behind_as_hero(x);
    weapon_turned_as_hero(x);
}

void maria_weapon_faces(u8 x)
{
    weapon_faces(x);
}

void weapon_faces_flickering(u8 x)
{
    weapon_flickers(x);
    weapon_faces(x);
}

/* ---- half transparent ---- */

void weapon_set_palette(u8 palette, u8 x)
{
    obj.palette[x] = palette;
}

void weapon_flickers(u8 x)
{
    obj.palette[x] |= FLICKERS;
}

void weapon_flickers_no_more(u8 x)
{
    obj.palette[x] &= ~FLICKERS;
}

void maria_weapon_flickers(u8 x)
{
    weapon_set_palette(obj.palette[x] | FLICKERS, x);
}

void maria_weapon_flickers_no_more(u8 x)
{
    weapon_set_palette(obj.palette[x] & ~FLICKERS, x);
}

/* ---- what they do ---- */

void weapon_starts(u8 act, u8 x)
{
    weapon_act_start(act, x, RICHTER_WEAPON_ACTS);
    obj.sheet[x] = 1;
    object_next_state(x);
}

void maria_weapon_starts(u8 act, u8 x)
{
    weapon_act_start(act, x, MARIA_WEAPON_ACTS);
    obj.sheet[x] = 1;
    object_next_state(x);
}

/* ---- moving ---- */

void object_moves_yx(u8 x)
{
    object_moves_y(x);
    object_moves_x(x);
}

/* It stays where it is in the level while the camera moves. */
void weapon_scrolls(u8 x)
{
    add_x(x, (s8)-layers.moved_x[0]);
    add_y(x, (s8)-layers.moved_y[0]);
}

/* (On the river the background goes its own way.) */
void maria_weapon_moves(u8 x)
{
    if (layers.background != WATERFALL) weapon_scrolls(x);
    object_moves_yx(x);
}

/* The two halves of adding pixels to an X: the first gives back what the page gets. */
bool weapon_x_plus(u8 pixels, u8 x, u8 *r_a)
{
    int to = obj.x[x] + pixels;
    obj.x[x] = to;
    if (r_a) *r_a = to;
    return to >> 8;
}

void weapon_x_page_plus(u8 pages, u8 x, bool c)
{
    obj.x_page[x] += pages + c;
}

/* The speed they are given is for facing right. */
void turn_speed_x_if_left(u8 x)
{
    if (obj.left[x] != 0) turn_speed_x(x);
}

void weapon_stops_y(u8 x)
{
    set_speed_y(x, 0);
}

void weapon_stops(u8 x)
{
    weapon_stops_x(x);
    weapon_stops_y(x);
}

/* ---- falling ---- */

static void falls_by(u8 x, int more)
{
    add_speed_y(x, more);
    if ((s8)obj.speed_y[x] >= FASTEST_FALL) set_speed_y(x, FASTEST_FALL << 8);
}

/* Faster each frame by what pulls it: up, for some. */
void weapon_falls(u8 x)
{
    falls_by(x, weapon_pull[x] << 8 | weapon_pull_part[x]);
}

void weapon_pulled_down(u8 more, u8 x)
{
    falls_by(x, more);
}

/* A dagger or a cross that has bounced off something: down and out of the picture. */
void weapon_drops(void)
{
    u8 x = game.self;
    weapon_ends_outside(x);
    weapon_moves(x);
    add_speed_y(x, 0x38);
    weapon_act_step(x, RICHTER_WEAPON_ACTS);
}

void weapon_ends_outside(u8 x)
{
    if (obj.y_page[x] != 0) {
        object_clear(x);
        return;
    }
    if (SEEN_PAGE(x) == 0) return;
    if (SEEN_LOW(x) >= FAR_OUT && SEEN_LOW(x) < 0x100 - FAR_OUT) object_clear(x);
}

/* ---- the ground ---- */

/* The level's shape at a place tmp[4], tmp[5] beside the weapon's and tmp[6], tmp[7] below it; tmp[2] is how far down
 * in its cell that is. Anything that crosses the screen's bottom counts as nothing there, and so does nearly every
 * place above the weapon's: it is the carry that is asked. */
u8 weapon_probes(u8 x, bool *r_z, bool *r_n)
{
    int down = obj.y[x] + tmp[6];
    tmp[2] = down;
    if (down >> 8) {
        if (r_z) *r_z = (u8)down == 0;
        if (r_n) *r_n = (s8)down < 0;
        return 0;
    }
    tmp[3] = obj.y_page[x] + tmp[7];
    SET16(tmp[0], AT_X(x) + PTR(tmp[4]));
    Regs regs = call_regs(TELL_GROUND, (Regs){0});
    if (r_z) *r_z = LEFTOVER(z);
    if (r_n) *r_n = regs.n;
    return regs.a;
}

/* so many pixels to the right and down, both signed */
u8 weapon_feels_at(u8 right, u8 x, u8 down)
{
    SET16(tmp[6], (s8)down);
    SET16(tmp[4], (s8)right);
    return weapon_probes(x, NULL, NULL);
}

/* Something to stand on, straight below. */
u8 weapon_ground_below(u8 down, u8 x, bool *r_z)
{
    SET16(tmp[6], down);
    SET16(tmp[4], 0);
    u8 ground = weapon_probes(x, NULL, NULL) & CARRIES;
    if (r_z) *r_z = ground == 0;
    return ground;
}

u8 weapon_ground_at(u8 right, u8 x, u8 down, bool *r_z)
{
    u8 ground = weapon_feels_at(right, x, down) & (SOLID | SOFT);
    if (r_z) *r_z = ground == 0;
    return ground;
}

bool weapon_no_wall(u8 right, u8 x, u8 down)
{
    return !(weapon_feels_at(right, x, down) & WALL);
}

/* Nothing solid there: what is below it is a floor to land on, not the inside of the ground. */
bool weapon_in_free_cell(u8 down, u8 x)
{
    bool z, slope;
    SET16(tmp[6], down);
    SET16(tmp[4], 0);
    u8 ground = weapon_probes(x, &z, &slope);
    if (slope) return z;
    return !(ground & (SOLID | SOFT));
}
