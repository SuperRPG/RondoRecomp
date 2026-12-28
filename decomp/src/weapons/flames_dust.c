/* What surrounds the hero, in slots 1 and 2: two flames while they burn from a hit, going out in water, and dust at
 * their feet as they land hard. */
#include "weapons.h"

#define goes_out_in obj.anim_wait                            /* frames; before it burns: until it does */
#define flame_height obj.timer                               /* how far it has risen */
#define flame_place obj.v1

/* A flame at one of four places on the hero, by turns, for as long as they are safe from other hits. True when it has
 * just lit up (again). */
static bool flame_burns(u8 x, u8 act, u16 acts, u16 heights, u16 sides)
{
    if (obj.state[x] == 0) {
        if (goes_out_in[x] != 0 && --goes_out_in[x] != 0) return false;
        weapon_act_start(act, x, acts);
        obj.sheet[x] = 3;
        obj.state[x]++;
        flame_place[x] = (game.ticks & 2) | (x - 1);
        set_y(x, AT_Y(HERO) + rd(heights + flame_place[x]));
        obj.x[x] = obj.x[HERO] + rd(sides + flame_place[x]);
        return true;
    }
    if (goes_out_in[x] != 0 && --goes_out_in[x] == 0) {
        hero_colors_change(COLORS_FLASH);
        object_clear(x);
        return false;
    }
    obj.y[x] = obj.y[HERO] + rd(heights + flame_place[x]) - flame_height[x];
    flame_height[x]++;
    if (weapon_act_goes_on(x, acts)) return false;
    if (safe_for[HERO] >= 8 && !hero.invisible && game.phase != 3) {
        flame_height[x] = 0;
        obj.state[x] = 0;
    } else {
        object_clear(x);
    }
    return false;
}

static void flame_feels_water(u8 x)
{
    if (call_regs(TELL_GROUND, (Regs){0}).a & WATER) goes_out_in[x] = 0x10;
}

void richter_flame_works(void)
{
    u8 x = game.self;
    if (!flame_burns(x, 0x11, RICHTER_WEAPON_ACTS, 0xC2EF, 0xC2F3)) return;
    int feet = obj.y[HERO] + 0x10;
    SET16(tmp[0], obj.x[HERO]);
    tmp[2] = feet;
    if (feet >> 8) return;
    tmp[3] = 0;
    flame_feels_water(x);
}

/* (Maria's asks with the low byte where the page belongs: at every other height that is 256 pixels off.) */
void maria_flame_works(void)
{
    u8 x = game.self;
    if (!flame_burns(x, 3, MARIA_WEAPON_ACTS, 0xC63D, 0xC641)) return;
    int feet = obj.y[HERO] + 0x10;
    SET16(tmp[0], obj.x[HERO]);
    tmp[2] = feet;
    tmp[3] = feet + (feet >> 8);
    flame_feels_water(x);
}

/* ---- dust ---- */

/* `places`: two bytes for each slot, for each way the hero can stand; `which`: the first of them, by the hero's
 * state. */
void dust_at_feet(u8 x, u16 which, u16 places)
{
    u8 at = 2 * (x - 1) + rd(which + obj.state[HERO]);
    tmp[4] = rd(places + at);
    tmp[6] = rd(places + 1 + at);
    weapon_from_hero(x);
}

static void dust_works(u8 x, u8 act, u16 acts, u16 which, u16 places)
{
    if (obj.state[x] == 0) {
        weapon_faces(x);
        weapon_flickers(x);
        dust_at_feet(x, which, places);
        obj.sheet[x] = 3;
        weapon_act_start(act, x, acts);
        object_next_state(x);
        return;
    }
    weapon_moves(x);
    if (weapon_act_ended(x, acts)) object_clear(x);
    else dust_at_feet(x, which, places);
}

void richter_dust_works(void)
{
    dust_works(game.self, 0x1B, RICHTER_WEAPON_ACTS, 0xC396, 0xC386);
}

void maria_dust_works(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT) object_clear(x);
    else dust_works(x, 0x13, MARIA_WEAPON_ACTS, 0xC6D1, 0xC6BD);
}
