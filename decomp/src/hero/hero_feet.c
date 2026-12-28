/* What the heroes feel of the level: the ground below their feet, stairs that begin there, and what is above their
 * heads.
 *
 * hero_feels_ground asks at five places 22 pixels below their middle: right below it, in front, behind, and twice
 * further in front; how far to the side is in a table of each hero's (RICHTER_FEET, MARIA_FEET). It leaves the shapes
 * found in hero.ground and how deep the feet are in their cells in hero.sunk. */
#include "hero.h"

enum { PLACES = 5, FEET = 3 };                               /* those that can stand on something are the first three */
enum { FEET_BELOW = 22, ABOVE_FEET = 18 };                   /* from the hero's Y */
enum { TELL_GROUND = 0x8006 };                               /* the shape of the level at a place (level/ground.c) */

/* ---- one place: across in tmp[0], down in tmp[2] ---- */

u8 hero_probe(void)
{
    tmp[1] = 0;
    return call_regs(TELL_GROUND, (Regs){0}).a;
}

void hero_probe_outside(void)
{
}

/* `y` is the hero's and something: with a carry it is below the screen, where there is nothing. */
u8 hero_probe_below(u8 y, bool carry)
{
    tmp[2] = y;
    if (carry) return 0;
    tmp[3] = 0;
    return hero_probe();
}

/* `y` is the hero's less something, added as a negative number: without a carry it is above the screen. */
static u8 probe_above(u8 y, bool carry)
{
    tmp[2] = y;
    tmp[3] = carry ? 0 : 0xFF;
    return carry ? hero_probe() : 0;
}

u8 richter_probe_above(u8 y, bool carry)
{
    return probe_above(y, carry);
}

u8 maria_probe_above(u8 y, bool carry)
{
    return probe_above(y, carry);
}

u8 richter_probe_if_inside(bool inside)
{
    return inside ? call_regs(TELL_GROUND, (Regs){0}).a : 0;
}

u8 maria_probe_if_inside(bool inside)
{
    return inside ? call_regs(TELL_GROUND, (Regs){0}).a : 0;
}

/* How far to the side a place is, the way they face. */
u8 hero_foot(u8 place, u16 feet, bool *r_z, bool *r_n)
{
    u8 across = rd(feet + (u8)((place << 1) + obj.left[HERO]));
    if (r_z) *r_z = across == 0;
    if (r_n) *r_n = (s8)across < 0;
    return across;
}

/* The level at a foot, so far below their middle. */
static u8 at_foot(u8 place, u16 feet, u8 below)
{
    tmp[0] = hero_foot(place, feet, NULL, NULL) + obj.x[HERO];
    int y = obj.y[HERO] + below;
    return hero_probe_below(y, y >> 8);
}

/* ---- the ground ---- */

void hero_feels_ground(u16 feet)
{
    for (u8 place = 0; place < PLACES; place++) {
        hero.ground[place] = at_foot(place, feet, FEET_BELOW);
        hero.sunk[place] = tmp[2];
        hero.cell_x[place] = tmp[0];
    }
}

/* Do they stand on anything? r_x: with which foot, 3 for none. A slope only counts right below them; an object that
 * carries them does where the level has nothing; past the screen's sides there always is ground. */
bool hero_finds_ground(u8 *r_x)
{
    bool outside = obj.x_page[HERO] & 1;
    if (outside) hero.sunk[0] = 0;
    for (u8 foot = 0; foot < FEET; foot++) {
        u8 ground = hero.ground[foot] & (SOLID | SLOPE);
        if (!outside && (ground == 0 || (ground & SLOPE && foot != 0))) continue;
        game.hero_flags &= ~ON_OBJECT;
        if ((s8)hero.sunk_in_object < 0 || (s8)game.carried_y >= 0) game.hero_flags &= ~CARRIED_DOWN;
        if (r_x) *r_x = foot;
        return true;
    }
    if (game.hero_flags & ON_OBJECT) {
        hero.sunk[0] = hero.sunk_in_object;
        if (r_x) *r_x = 0;
        return true;
    }
    game.hero_flags &= ~(ON_OBJECT | CARRIED_DOWN);
    if (r_x) *r_x = FEET;
    return false;
}

/* (ground that goes on above the feet is a wall) */
bool hero_has_no_ground(u16 feet)
{
    u8 foot;
    return !hero_finds_ground(&foot) || !hero_lands_there(foot, feet);
}

/* Up by as much as the foot has sunk in. */
void richter_comes_up_to_ground(void)
{
    u8 foot;
    if (hero_finds_ground(&foot)) richter_comes_up_by(foot);
}

void richter_comes_up_by(u8 foot)
{
    add_y(HERO, -(s8)hero.sunk[foot]);
    if ((s8)obj.y_page[HERO] < 0) set_y(HERO, 2);
    hero.sunk[foot] = 0;
}

void maria_comes_up_to_ground(void)
{
    u8 foot;
    if (hero_finds_ground(&foot)) maria_comes_up_by(foot);
}

void maria_comes_up_by(u8 foot)
{
    add_y(HERO, -(s8)hero.sunk[foot]);
    if ((s8)obj.y_page[HERO] < 0) set_y(HERO, 0);
}

/* ---- Maria's head, when she crouches or slides ---- */

/* Room to stand up: nothing 4 pixels above her middle, a pixel nearer to it than her feet are. */
bool maria_has_headroom(void)
{
    for (u8 place = 0; place < FEET; place++) {
        bool middle, behind;
        u8 across = hero_foot(place, MARIA_FEET, &middle, &behind);
        if (!middle) across += behind ? 1 : -1;
        tmp[0] = across + obj.x[HERO];
        if (maria_probe_above(obj.y[HERO] - 4, obj.y[HERO] >= 4) & WALL) return false;
    }
    return true;
}

/* The same 4 pixels below it: for one who lies on her belly. */
void maria_feels_ceiling(void)
{
    hero.under_ceiling = 0;
    for (u8 place = 0; place < FEET; place++)
        if (at_foot(place, MARIA_FEET, 4) & WALL) {
            hero.under_ceiling++;
            return;
        }
}

/* Crouching: she has to, or wants to. */
bool maria_stays_down(void)
{
    return !maria_has_headroom() || maria_holds_down();
}

/* ---- where stairs begin: going up, just above the hero's feet; going down, in the ground. Firm stairs take whoever
 * walks onto them, the others only with up or down held. ---- */

enum { ANY_STAIRS = STAIRS | FIRM_STAIRS, BEHIND = 2 };

/* Which foot has stairs (`feet_asked` when none has), and which kind. r_z: none. */
static u8 stairs_above_feet(u16 feet, u8 feet_asked, u8 *r_x, bool *r_z)
{
    u8 foot = 0, stairs;
    do stairs = at_foot(foot, feet, ABOVE_FEET) & ANY_STAIRS;
    while (stairs == 0 && ++foot < feet_asked);
    if (r_x) *r_x = foot;
    if (r_z) *r_z = stairs == 0;
    return stairs;
}

static u8 stairs_in_ground(u8 feet_asked, u8 *r_x, bool *r_z)
{
    u8 foot = 0, stairs;
    do stairs = hero.ground[foot] & ANY_STAIRS;
    while (stairs == 0 && ++foot < feet_asked);
    if (r_x) *r_x = foot;
    if (r_z) *r_z = stairs == 0;
    return stairs;
}

u8 richter_stairs_ahead(u8 *r_x, bool *r_z)
{
    return stairs_above_feet(RICHTER_FEET, 2, r_x, r_z);
}

u8 maria_stairs_ahead(u8 *r_x, bool *r_z)
{
    return stairs_above_feet(MARIA_FEET, 3, r_x, r_z);
}

u8 richter_stairs_at_feet(u8 *r_x, bool *r_z)
{
    return stairs_in_ground(2, r_x, r_z);
}

u8 maria_stairs_at_feet(u8 *r_x, bool *r_z)
{
    return stairs_in_ground(3, r_x, r_z);
}

/* tmp[1]: 0 up, 1 down */
static bool takes_stairs(u8 stairs, u8 foot, u8 way)
{
    if (stairs == 0 || !((stairs & FIRM_STAIRS && foot != BEHIND) || game.pad & way)) return false;
    tmp[1] = way == DOWN;
    return true;
}

/* r_x: at which foot */
bool richter_finds_stairs_up(u8 *r_x)
{
    u8 foot, stairs = richter_stairs_ahead(&foot, NULL);
    if (r_x) *r_x = foot;
    return takes_stairs(stairs, foot, UP);
}

bool richter_finds_stairs_down(u8 *r_x)
{
    u8 foot, stairs = richter_stairs_at_feet(&foot, NULL);
    if (r_x) *r_x = foot;
    return takes_stairs(stairs, foot, DOWN);
}

bool richter_finds_stairs(u8 *r_x)
{
    if (game.hero_flags & ON_OBJECT) return false;
    return richter_finds_stairs_up(r_x) || richter_finds_stairs_down(r_x);
}

bool maria_finds_stairs_up(u8 *r_x)
{
    u8 foot, stairs = maria_stairs_ahead(&foot, NULL);
    if (r_x) *r_x = foot;
    return takes_stairs(stairs, foot, UP);
}

bool maria_finds_stairs_down(u8 *r_x)
{
    u8 foot, stairs = maria_stairs_at_feet(&foot, NULL);
    if (r_x) *r_x = foot;
    return takes_stairs(stairs, foot, DOWN);
}

bool maria_finds_stairs(u8 *r_x)
{
    if (game.hero_flags & ON_OBJECT) return false;
    return maria_finds_stairs_up(r_x) || maria_finds_stairs_down(r_x);
}
