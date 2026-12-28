/* What an attack will be, and what it costs: the whip or a subweapon for Richter, doves, an animal or her double for
 * Maria, and the item crash of both.
 *
 * II strikes, up and II throws the subweapon, SELECT starts the item crash. hero.attack is what came of it: 0 the whip
 * or the doves, else the subweapon (how Richter throws it), $FF Maria's double. Hearts are decimal numbers. The weapons
 * themselves are in slots 3 to $0F: whip and doves in 3 and 4, a subweapon in 5, a second and third in 8 and $0B. */
#include "hero.h"

enum { WHIP_SLOT = 3, FIRST_THROWN = 5, SECOND_THROWN = 8, THIRD_THROWN = 0x0B, WEAPONS_END = 0x10 };
enum { MARIA_WEAPONS_END = 0x0F };                           /* ($0F is for her double) */
enum { SUBWEAPON_PICTURES = 6 };                             /* which change of tiles and colors is theirs */

/* Tables with an entry for each subweapon, one after the other: its cost in hearts, its tiles, its colors. */
enum { SUBWEAPONS = 9 };
enum { RICHTER_THROWS = 0xBA1D, RICHTER_CRASHES = 0xB84D, MARIA_SENDS = 0xBCDE, MARIA_CRASHES = 0xBD4A };
static u8 cost(u16 costs) { return rd(costs + game.subweapon); }
static u8 tiles_of(u16 costs) { return rd(costs + SUBWEAPONS + game.subweapon); }
static u8 colors_of(u16 costs) { return rd(costs + 2 * SUBWEAPONS + game.subweapon); }
static void pays(u8 hearts) { game.hearts = bcd_sub(game.hearts, hearts, 1); }

/* ---- the item crash ---- */

/* SELECT, if no weapon is about and there are hearts for it. */
static bool starts_crash(u16 costs, u8 slots_end)
{
    if (game.pressed & SELECT) {
        u8 x = WHIP_SLOT;
        while (x < slots_end && obj.kind[x] == 0) x++;
        if (x == slots_end) {
            while (--x >= WHIP_SLOT) object_clear(x);
            if (game.hearts >= cost(costs)) {
                u8 pictures = tiles_of(costs), palette = colors_of(costs);
                if (pictures != 0) tiles_put(pictures, SUBWEAPON_PICTURES);
                hero.subweapon_unloaded = 0;
                if (palette != 0) colors_animate(palette, SUBWEAPON_PICTURES);
                pays(cost(costs));
                return true;
            }
        }
    }
    hero.kept_select = 0;
    return false;
}

bool richter_starts_crash(void)
{
    return starts_crash(RICHTER_CRASHES, WEAPONS_END);
}

bool maria_starts_crash(void)
{
    return starts_crash(MARIA_CRASHES, MARIA_WEAPONS_END);
}

/* For the status bar: the hearts flash while there are enough. */
void hero_can_afford_crash(u16 costs)
{
    hero.crash_affordable = game.hearts >= cost(costs) ? 0x0F : 0;
}

/* ---- Richter ---- */

static bool nothing_there(u8 end, u8 but)
{
    for (u8 x = FIRST_THROWN; x < end; x++)
        if (obj.kind[x] != 0 && obj.kind[x] != but) return false;
    return true;
}

bool richter_wants_strike(void)
{
    if (!(game.pressed & II)) return false;
    return game.pad & UP ? richter_picks_attack() : richter_takes_whip();
}

/* On stairs II held and then up will do, too: up alone takes him on. */
bool richter_wants_strike_on_stairs(void)
{
    if (richter_wants_strike()) return true;
    return game.pad & II && game.pressed & UP && richter_picks_attack();
}

/* The subweapon, or the whip when it can't be. */
bool richter_picks_attack(void)
{
    if (game.hearts < cost(RICHTER_THROWS)) return richter_takes_whip();
    /* 0 and 1 richter_takes_whip, axe, cross, holy water and dagger richter_takes_throwing_weapon, 6
     * richter_takes_stopwatch, 7 richter_takes_key, 8 richter_takes_bible */
    return call_regs(nth(0xB949, game.subweapon), (Regs){0}).c;
}

bool richter_takes_whip(void)
{
    hero.attack = 0;
    return true;
}

bool richter_pays_for_subweapon(void)
{
    hero.attack = rd(0xBA38 + game.subweapon);
    pays(cost(RICHTER_THROWS));
    return true;
}

/* A second one may be thrown with so many hearts left, a third with more. */
bool richter_takes_throwing_weapon(void)
{
    enum { FOR_THREE = 0xBA0B, FOR_TWO = 0xBA14 };
    if (hero.subweapon_unloaded) {
        if (!richter_nothing_thrown()) return richter_takes_whip();
        tiles_put(tiles_of(RICHTER_THROWS), SUBWEAPON_PICTURES);
        hero.subweapon_unloaded = 0;
        colors_animate(colors_of(RICHTER_THROWS), SUBWEAPON_PICTURES);
    }
    if (obj.kind[FIRST_THROWN] != 0) {
        if (game.hearts < cost(FOR_TWO)) return richter_takes_whip();
        bool third = obj.kind[SECOND_THROWN] != 0;
        if (third && (game.hearts < cost(FOR_THREE) || obj.kind[THIRD_THROWN] != 0)) return richter_takes_whip();
    }
    return richter_pays_for_subweapon();
}

static bool takes_the_only_one(u8 pictures, u8 palette)
{
    if (!richter_nothing_thrown()) return richter_takes_whip();
    if (hero.subweapon_unloaded) {
        tiles_put(pictures, SUBWEAPON_PICTURES);
        colors_animate(palette, SUBWEAPON_PICTURES);
        hero.subweapon_unloaded = 0;
    }
    return richter_pays_for_subweapon();
}

bool richter_takes_stopwatch(void)
{
    return takes_the_only_one(0x54, 7);
}

bool richter_takes_bible(void)
{
    return takes_the_only_one(0x53, 0x15);
}

bool richter_takes_key(void)
{
    bool all_out = obj.kind[FIRST_THROWN] != 0 && obj.kind[SECOND_THROWN] != 0 && obj.kind[THIRD_THROWN] != 0;
    return all_out ? richter_takes_whip() : richter_pays_for_subweapon();
}

bool richter_nothing_thrown(void)
{
    return nothing_there(WEAPONS_END, 0);
}

/* ---- Maria ---- */

/* r_x: the animal's number, if up was held */
bool maria_wants_strike(u8 *r_x)
{
    if (strike_wait[HERO] != 0 || !(game.pressed & II)) return false;
    if (obj.state[HERO] < UP_RIGHT && hero.fist_ready) {
        hero.attack = 0xFF;
        return maria_strikes();
    }
    if (!(game.pad & UP)) return maria_takes_doves();
    maria_picks_attack();
    if (r_x) *r_x = game.subweapon;
    return true;
}

bool maria_wants_strike_on_stairs(void)
{
    if (maria_wants_strike(NULL)) return true;
    return game.pad & II && game.pressed & UP && maria_picks_attack();
}

/* An animal, or doves when it can't be: only some come a second time, and only with hearts enough. */
bool maria_picks_attack(void)
{
    enum { FOR_TWO = 0xBCD5 };
    if (game.hearts < cost(MARIA_SENDS) || game.subweapon < 2) return maria_takes_doves();
    if (hero.subweapon_unloaded) {
        if (!maria_nothing_sent()) return maria_takes_doves();
        u8 pictures = tiles_of(MARIA_SENDS), palette = colors_of(MARIA_SENDS);
        if (pictures != 0) tiles_put(pictures, SUBWEAPON_PICTURES);
        hero.subweapon_unloaded = 0;
        if (palette != 0) colors_animate(palette, SUBWEAPON_PICTURES);
    }
    bool second = obj.kind[FIRST_THROWN] != 0;
    if (second && (game.hearts < cost(FOR_TWO) || obj.kind[SECOND_THROWN] != 0)) return maria_takes_doves();
    hero.attack = 1;
    pays(cost(MARIA_SENDS));
    return maria_strikes();
}

bool maria_takes_doves(void)
{
    hero.attack = 0;
    return maria_strikes();
}

bool maria_strikes(void)
{
    strike_wait[HERO] = 16;
    return true;
}

bool maria_nothing_sent(void)
{
    enum { JUMP_STAR = 0x18 };                               /* what flies from her when she jumps again in the air */
    return nothing_there(MARIA_WEAPONS_END, JUMP_STAR);
}

/* Her state FIST: she stands while her double strikes. The last picture is held until there is little of it left. */
void maria_sends_double(void)
{
    hero_act_step(MARIA_ACTS);
    bool over = obj.picture[HERO] == 0x46 && obj.wait[HERO] < 12;
    hero_feels_ground(MARIA_FEET);
    bool falls = hero_has_no_ground(MARIA_FEET);
    if (!over) {
        if (!falls) maria_comes_up_to_ground();
        return;
    }
    hero.attack = 0;
    if (!falls) {
        maria_stands_still();
        return;
    }
    maria_falls();
    obj.step[HERO]++;
}

/* ---- for the weapons (src/weapons) ---- */

/* Twice the state of the weapon at work: where its routine is in a table of them. */
u8 own_state_offset(u8 *r_x)
{
    u8 offset = obj.state[game.self] << 1;
    if (r_x) *r_x = offset;
    return offset;
}

void speed_y_nth(u8 n, u8 x, u16 speeds)
{
    set_speed_y(x, nth(speeds, n));
}

void speed_x_nth(u8 n, u8 x, u16 speeds)
{
    set_speed_x(x, nth(speeds, n));
}

void weapon_stops_x(u8 x)
{
    set_speed_x(x, 0);
}
