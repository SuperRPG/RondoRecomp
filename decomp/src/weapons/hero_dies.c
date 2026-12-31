/* The hero's death. Richter is thrown up and back, turning over, and bursts into fifteen splashes of blood while his
 * body dissolves in the air. Maria is thrown back, falls, lies there and dissolves. The camera stands still for
 * Richter. The splashes have the weapons' slots, and routines of their own as long as this lasts. */
#include "weapons.h"

enum { BLOOD = 1 };                                          /* a kind, for now */
enum { TURNS_OVER = 0x22, SPLASHES = 0x14, MARIA_THROWN = 0x1E, MARIA_LIES = 0x25 };     /* acts */
enum { DYING_RED = 0x0B, MARIA_PALE = 2, LEFT_EDGE = 0x10, RIGHT_EDGE = 0xF0, BELOW_SCREEN = 1 };
enum { DOTS_GO = 0x8009 };                                   /* the routine that takes dots from a part of a picture */
enum { HERO_PICTURE = 0x6080, BLOOD_PICTURE = 0x6C00, PARTS = 6 };        /* where in video RAM: parts of $40 words */

/* the hero's, once dead */
#define dissolves_for obj.v6                                 /* frames left of it, 64 */
#define dissolve_step obj.v7                                 /* which dots are next */

/* ---- Richter ---- */

void richter_dies(void)
{
    for (u8 x = EFFECTS; x != WEAPONS_END; x++) object_clear(x);
    tiles_put(0x60, 6);                                      /* the blood's pictures, where the subweapon's were */
    hero_colors_change(COLORS_OF_STONE);
    if (!hero.petrified && !(obj.hit_by[HERO] & HIT_PETRIFIES)) hero_colors_change(DYING_RED);
    set_speed_y(HERO, -0x0180);
    hero_act_start(TURNS_OVER, RICHTER_ACTS);
    set_speed_x(HERO, nth(0xC072, obj.left[HERO]));
    obj.state[HERO] = 0;
    obj.kind[HERO] = 1;
}

/* every frame from then on */
void richter_death_goes_on(void)
{
    u8 x = richter_falls_dead(HERO);
    layers.speed_x[0] = 0;
    layers.speed_x_part[0] = 0;
    layers.speed_y_part[0] = 0;
    layers.speed_y[0] = 0;
    blood_from_slot(x + 1);
}

/* His body. (What it gives back is 0, the hero's slot, in any case.) */
u8 richter_falls_dead(u8 x)
{
    if (obj.kind[x] == 0) return x;
    if (obj.state[HERO] == 0) {
        weapon_moves(x);
        richter_thrown_dead(obj.x[HERO], x, obj.x[HERO] >= LEFT_EDGE);
        return x;
    }
    if (!(game.ticks & 1)) {
        weapon_moves(x);
        body_falls_faster(x);
    }
    if (dissolves_for[HERO] > 0x40) {
        dissolves_for[HERO]--;
        return x;
    }
    SET16(tmp[8], HERO_PICTURE);
    return richter_dissolves(PARTS);
}

/* Not off the screen. As he has turned over, the blood comes, a splash every four frames. */
void richter_thrown_dead(u8 at, u8 x, bool in_screen)
{
    if (!in_screen) obj.x[HERO] = LEFT_EDGE;
    else if (at >= RIGHT_EDGE) obj.x[HERO] = RIGHT_EDGE;
    body_falls_faster(x);
    if (!hero_act_ended(RICHTER_ACTS)) return;
    for (u8 y = 1; y != WEAPONS_END; y++) {
        obj.kind[y] = BLOOD;
        obj.anim_wait[y] = 4 * y;
    }
    dissolves_for[HERO] = 0x60;
    dissolve_step[HERO] = 0;
    hero_death_sound();
    obj.state[HERO]++;
}

/* The same dots from so many parts of the picture at tmp[8], tmp[9]; other ones the next time. */
static u8 hero_loses_dots(u8 parts)
{
    bool last;
    do {
        tmp[0xF] = dissolve_step[HERO];
        parts = richter_dissolves_part(parts, &last);
    } while (!last);
    dissolve_step[HERO] = tmp[0xF];
    return parts;
}

/* After the last time he is gone. */
u8 richter_dissolves(u8 parts)
{
    parts = hero_loses_dots(parts);
    if (--dissolves_for[HERO] == 0) {
        obj.picture[HERO] = 0;
        obj.kind[HERO] = 0;
    }
    return parts;
}

u8 richter_dissolves_part(u8 parts, bool *r_z)
{
    call_at(DOTS_GO);
    SET16(tmp[8], PTR(tmp[8]) + 0x40);
    parts--;
    if (r_z) *r_z = parts == 0;
    return parts;
}

void body_falls_faster(u8 x)
{
    add_speed_y(x, 6);
}

/* ---- his blood ---- */

void blood_from_slot(u8 x)
{
    do blood_works(x);
    while (++x != WEAPONS_END);
}

u8 blood_next_slot(u8 x, bool z)
{
    if (z) return x;
    blood_from_slot(x);
    return LEFTOVER(x);
}

void blood_works(u8 x)
{
    if (obj.kind[x] == 0) return;
    game.self = x;
    /* 0 blood_spurts, 1 blood_spreads, 2 blood_outlasts_body, 3 blood_dissolves */
    call_at(nth(0xC13D, obj.state[x]));
}

/* Each from its own place on the body, up and to its own side. */
void blood_spurts(void)
{
    u8 x = game.self;
    if (--obj.anim_wait[x] != 0) return;
    tmp[4] = rd(0xC218 + x);
    tmp[6] = rd(0xC228 + x);
    weapon_from_hero(x);
    obj.speed_y_part[x] = rd(0xC1E8 + x);
    obj.speed_y[x] = -1;
    set_speed_x(x, nth(0xC1F8, x));
    weapon_flickers(x);
    weapon_starts(SPLASHES, x);
}

/* True for the last of them, which does the rest for all. */
bool blood_falls(void)
{
    u8 x = game.self;
    weapon_moves(x);
    blood_falls_faster(x);
    return x == WEAPONS_END - 1;
}

void blood_spreads(void)
{
    blood_falls();
    if (!weapon_act_goes_on(game.self, RICHTER_WEAPON_ACTS)) object_next_state(game.self);
}

void blood_outlasts_body(void)
{
    if (!blood_falls() || dissolves_for[HERO] != 0) return;
    dissolves_for[HERO] = 0x40;
    dissolve_step[HERO] = 0;
    object_next_state(game.self);
}

void blood_dissolves(void)
{
    if (!blood_falls()) return;
    SET16(tmp[8], BLOOD_PICTURE);
    richter_dissolves(PARTS);
    if (dissolves_for[HERO] != 0) return;
    for (u8 x = EFFECTS; x != WEAPONS_END; x++) object_clear(x);
    game.hero_is_down = 1;
}

/* Adds to the low byte's sum (already in a) what it carried: gives the new speed back. */
u8 speed_y_plus(u8 part, u8 x, bool c, bool *r_n)
{
    obj.speed_y_part[x] = part;
    obj.speed_y[x] += c;
    if (r_n) *r_n = (s8)obj.speed_y[x] < 0;
    return obj.speed_y[x];
}

void blood_falls_faster(u8 x)
{
    add_speed_y(x, 3);
}

/* ---- Maria ---- */

void maria_dies(void)
{
    maria_finds_way_thrown();
    hero_off_the_ground();
    set_speed_y(HERO, -0x0340);
    hero_act_start(thrown_forward[HERO] + MARIA_THROWN, MARIA_ACTS);
    hero_death_sound();
    obj.step[HERO] = 0;
    obj.state[HERO] = JUMPS;
    safe_for[HERO] = 6;
    hero_colors_change(DYING_RED);
    if (hero.petrified) hero_colors_change(COLORS_OF_STONE);
}

/* every frame from then on; her doves and animals go on too */
void maria_death_goes_on(void)
{
    maria_falls_dead();
    hero_and_camera_move();
    maria_weapons_work();
}

static bool maria_hits_ground(void)
{
    u8 place;
    hero_feels_ground(MARIA_FEET);
    if (hero_finds_ground(&place) && hero_lands_there(place, MARIA_FEET)) {
        maria_comes_up_by(place);
        return true;
    }
    if (hero.ground[0] & WATER) maria_splashes();
    return false;
}

static void maria_stays_on_ground(void)
{
    hero_feels_ground(MARIA_FEET);
    hero_finds_ground(NULL);
    maria_comes_up_to_ground();
}

/* Down to the ground (or out of the screen); she lies there; and dissolves. */
void maria_falls_dead(void)
{
    switch (obj.step[HERO]) {
    case 0:
        if (safe_for[HERO] != 0 && --safe_for[HERO] == 0 && !hero.petrified) hero_colors_change(COLORS_FLASH);
        hero_act_step(MARIA_ACTS);
        maria_goes_way_thrown();
        if ((s8)obj.speed_y[HERO] >= 0 && maria_hits_ground()) {
            hero_stops();
            hero_act_start(MARIA_LIES, MARIA_ACTS);
            obj.step[HERO]++;
            if (!hero.petrified) hero_colors_change(MARIA_PALE);
            return;
        }
        add_speed_y(HERO, 0x20);
        if ((s8)obj.speed_y[HERO] >= 7) obj.speed_y_part[HERO] = 0;
        if (obj.y_page[HERO] != BELOW_SCREEN) return;
        break;
    case 1:
        maria_stays_on_ground();
        if (!hero_act_ended(MARIA_ACTS)) return;
        dissolve_step[HERO] = 0;
        dissolves_for[HERO] = 0x40;
        obj.step[HERO]++;
        return;
    default:
        maria_stays_on_ground();
        if (!maria_dissolves()) return;
    }
    game.hero_is_down = 1;
}

/* True when it is over. */
bool maria_dissolves(void)
{
    SET16(tmp[8], HERO_PICTURE);
    hero_loses_dots(PARTS);
    return --dissolves_for[HERO] == 0;
}

u8 maria_dissolves_part(u8 parts, bool *r_z)
{
    return richter_dissolves_part(parts, r_z);
}
