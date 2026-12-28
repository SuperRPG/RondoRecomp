/* How objects feel the level: is there floor below, a wall beside, are they in water? And what goes with it:
 * falling until there is floor, walking until it ends, and the hero landing on an object as if it were floor.
 *
 * An object feels at four places around it (probes.kind and so on). The area has lists of them, for objects of all
 * sizes: arg[4] is the list for the floor, the one after it is for the walls. In the floor's, 0 is the middle, 1
 * the left and 2 the right; in the walls', 0 and 1 are on the left, 2 and 3 on the right. */
#include "../hero/hero.h"
#include <stdlib.h>

enum { FEEL = 0x800C, FEEL_TOPS = 0x800F };                          /* the area's routines */
enum { OUT_OF_WALL = 0x62C3 };                                       /* how far to the right, by how deep it is */
enum { FLOOR = 1, WALLS = 2, STAND_ON_IT = 8, KEEP_OUT = 0x20 };     /* what to do: arg[2] */
enum { ON_FLOOR = 1, AT_WALL = 2, IN_WATER = 0x10 };                 /* what comes out: arg[3] */
/* what a place has: probes.kind (the shapes are in hero.h; for objects water is another one) */
enum { IS_FLOOR = SOLID | FIRM_STAIRS, IS_WATER = 0x10 };
enum { HERO_RIGHT = 1, HERO_BELOW = 2 };                             /* way_to_hero */
enum { SINKING = 0x0040 };

/* (the second probing may use it, so it has to be there and not in a variable) */
#define floor_was_found spare[0]

/* ---- probing ---- */

static bool begins_with_floor(u8 what)
{
    arg[3] = 0;
    arg[2] = what;
    return what & FLOOR;
}

void probe_level(u8 what, u8 x)
{
    if (!begins_with_floor(what)) {
        probe_walls(x);
        return;
    }
    probes_feel(arg[4], x);
    probe_floor(x);
}

/* The same, but only where a floor has its top: what goes on above the place is no floor. */
void probe_level_tops(u8 what, u8 x)
{
    if (!begins_with_floor(what)) {
        probe_walls(x);
        return;
    }
    probes_feel_tops(arg[4], x);
    probe_floor(x);
}

/* And that only below the object's middle: it falls off an edge at once. */
void probe_level_middle(u8 what, u8 x)
{
    if (!begins_with_floor(what)) {
        probe_walls(x);
        return;
    }
    probes_feel_tops(arg[4], x);
    if (probes.kind[0] & IS_WATER) probe_finds_water(x);
    else if (probes.kind[0] & SOLID) probe_finds_floor(x, 0);
    else probe_walls(x);
}

void probes_feel(u8 places, u8 x)
{
    call_at_ax(FEEL, places, x);
}

void probes_feel_tops(u8 places, u8 x)
{
    call_at_ax(FEEL_TOPS, places, x);
}

/* What the places for the floor have found; the walls come after it. */
void probe_floor(u8 x)
{
    if ((probes.kind[0] | probes.kind[1] | probes.kind[2]) & IS_WATER) {
        probe_finds_water(x);
        return;
    }
    for (u8 n = 0; n < 3; n++) {
        if (probes.kind[n] & IS_FLOOR) {
            probe_finds_floor(x, n);
            return;
        }
    }
    probe_walls(x);
}

/* Things sink in it, slowly. */
void probe_finds_water(u8 x)
{
    set_speed_x(x, 0);
    set_speed_y(x, SINKING);
    arg[3] |= IN_WATER;
    probe_walls(x);
}

void probe_finds_floor(u8 x, u8 n)
{
    arg[3] |= ON_FLOOR;
    if (arg[2] & STAND_ON_IT) add_y(x, -(s8)probes.y[n]);
    probe_walls(x);
}

/* Only on the side it goes to. */
void probe_walls(u8 x)
{
    if (!(arg[2] & WALLS)) return;
    probes_feel(arg[4] + 1, x);
    bool right = (s8)obj.speed_x[x] >= 0;
    u8 n = right ? 2 : 0;
    if (!(probes.kind[n] & WALL) && !(probes.kind[++n] & WALL)) return;
    arg[3] |= AT_WALL;
    if (!(arg[2] & KEEP_OUT)) return;
    add_x(x, right ? -probes.x[n] : rd(OUT_OF_WALL + probes.x[n]));
}

/* ---- falling, a frame at a time, until there is floor ---- */

/* True at a wall; *r_a has bit 0 when it is on the floor, where it goes on across. */
bool fall_to_floor(u8 places, u8 x, u8 *r_a)
{
    arg[4] = places;
    object_moves(x);
    spare[1] = 0;
    gravity_to_limit(x);
    if ((s8)obj.speed_y[x] >= 0) {
        probe_level(FLOOR | STAND_ON_IT, x);
        if (arg[3] & ON_FLOOR) {
            spare[1]++;
            set_speed_y(x, 0);
        }
    }
    probe_level(WALLS | KEEP_OUT, x);
    bool at_wall = arg[3] & AT_WALL;
    if (r_a) *r_a = spare[1] | (at_wall ? 2 : 0);
    return at_wall;
}

static void fall_on(u8 places, u8 x)
{
    arg[4] = places;
    object_moves(x);
    floor_was_found = 0;
    gravity_to_limit(x);
}

/* True on the floor, where it stops; *r_a has bit 0 then, and bit 1 at a wall. */
bool fall_and_probe(u8 places, u8 x, u8 *r_a)
{
    fall_on(places, x);
    return fall_probes(x, r_a);
}

bool fall_and_probe_middle(u8 places, u8 x)
{
    fall_on(places, x);
    if ((s8)obj.speed_y[x] >= 0) {
        probe_level_middle(FLOOR | STAND_ON_IT, x);
        floor_was_found = arg[3];
    }
    return fall_stops_on_floor(x, NULL);
}

bool fall_probes(u8 x, u8 *r_a)
{
    if ((s8)obj.speed_y[x] >= 0) {
        probe_level_tops(FLOOR | STAND_ON_IT, x);
        floor_was_found = arg[3];
    }
    return fall_stops_on_floor(x, r_a);
}

bool fall_stops_on_floor(u8 x, u8 *r_a)
{
    probe_level(WALLS | KEEP_OUT, x);
    bool lands = floor_was_found & ON_FLOOR;
    if (lands) {
        set_speed_x(x, 0);
        set_speed_y(x, 0);
    }
    if (r_a) *r_a = (arg[3] & AT_WALL) | (lands ? 1 : 0);
    return lands;
}

/* ---- walking ---- */

/* A step across; at a wall, or where the floor ends, it turns round. True then. */
bool walks_until_wall(u8 x)
{
    object_moves_x(x);
    probe_level(FLOOR | STAND_ON_IT, x);
    bool right = (s8)obj.speed_x[x] >= 0;
    if (probes.kind[right ? 2 : 1] & SOLID) {
        probe_level(WALLS, x);
        u8 n = right ? 2 : 0;
        if (!((probes.kind[n] | probes.kind[n + 1]) & WALL)) return false;
    }
    turn_speed_x(x);
    object_moves_x(x);
    return true;
}

/* ---- the hero on objects ---- */

/* Is the hero standing on the object, tmp[8] pixels wide to each side and with its top tmp[9] above its place?
 * True then, and the object carries them. If they are beside it instead, they are pushed out. */
bool hero_lands_on(u8 x)
{
    u8 way = way_to_hero(x);
    if (game.character != 0) tmp[8] -= 4;                        /* Maria is slimmer */
    if ((s8)obj.speed_y[HERO] < 0) return false;                 /* jumping, one comes up through it */
    u8 half = tmp[8], top = tmp[9];
    u8 middle = obj.x[x] + (obj.left[x] != 0 ? -obj.box_x[x] : obj.box_x[x]);
    int across = abs((s16)((obj.x_page[x] << 8 | middle) - AT_X(HERO)));
    if (across > half) return false;
    int down = abs((s16)(AT_Y(x) - AT_Y(HERO)));
    tmp[2] = down;
    if (down > 0xFF) return false;
    if (way & HERO_BELOW) {
        if (down >= top) return false;
    } else if (down >= (u8)(top - 4)) {
        if (down >= (u8)(top + 5) || across == half) return false;
        hero.carrier = x;
        tmp[2] = obj.y[x] - obj.y[HERO];
        game.hero_flags |= ON_OBJECT;
        hero.sunk_in_object = top - tmp[2];
        return true;
    }
    u8 inside = half - across;
    if (way & HERO_RIGHT) {
        game.hero_flags |= OBJECT_LEFT;
        hero.pushed = inside < 3 ? 7 - inside : 5;
    } else {
        game.hero_flags |= OBJECT_RIGHT;
        hero.pushed = inside < 3 ? inside : 2;
    }
    return false;
}
