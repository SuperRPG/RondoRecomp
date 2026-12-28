/* What Richter throws. The axe goes up and over in an arc, whirring. The dagger flies straight; three leave the hand
 * at once, spread a little, and stick in what they hit. The bottle of holy water falls in a short arc and breaks on
 * the ground, where its fire runs on (holy_fire_works). All leave the hand at one step of his throw, and none does if
 * he is hit before that. */
#include "crashes.h"

/* acts */
enum { DAGGER_ACT = 6, AXE_SPINS, AXE_SPINS_ON, DAGGER_WARDED_OFF = 0x0D, FIRE_RUNS = 0x12, WATER_BURSTS,
       AXE_WARDED_OFF = 0x1C };
enum { DAGGER = 5, DAGGER_PICTURE = 0x49, DAGGER_STUCK = 0x3D, BOTTLE = 0x55, BOTTLE_BROKEN = 0x56 };
enum { WHIRR = 6, THROW = 7, GLASS = 5, CLANK = 0x11 };      /* sounds */
enum { DAGGER_DROPS = 3, HOLY_FIRE_RUNS = 4 };               /* states */

/* False while it isn't time yet; gone when he was hit before the throw. */
static bool leaves_the_hand(u8 x)
{
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return false;
    }
    return hero_throws_now();
}

/* ---- the axe ---- */

void axe_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        if (!leaves_the_hand(x)) return;
        weapon_faces(x);
        put_at_hero(x, 20, -24);
        speed_x_nth(0, x, RICHTER_SPEEDS_X);
        weapon_speed_by_side(x);
        speed_y_nth(1, x, RICHTER_SPEEDS_Y);
        obj.weapon[x] = AS_AXE;
        obj.side[x]++;
        weapon_starts(AXE_SPINS, x);
        return;
    }
    if (obj.side[x] != 0 && (game.frame & 7) == 0) play_sound(WHIRR);
    if (weapon_hit[x] == BOUNCED_OFF) {                      /* it does no more harm and tumbles down */
        obj.side[x] = 0;
        weapon_hit[x] = 0;
        speed_x_nth(7, x, RICHTER_SPEEDS_X);
        weapon_speed_by_side(x);
        speed_y_nth(2, x, RICHTER_SPEEDS_Y);
        weapon_act_start(AXE_WARDED_OFF, x, RICHTER_WEAPON_ACTS);
        play_sound(CLANK);
    }
    if (weapon_act_ended(x, RICHTER_WEAPON_ACTS)) weapon_act_start(AXE_SPINS_ON, x, RICHTER_WEAPON_ACTS);
    weapon_box_by_picture(x);
    bool below = obj.y_page[x] == 1 || (obj.y_page[x] != 0xFF && obj.y[x] >= 0xF0);
    if (below || outside_by(x, 0x10)) {
        object_clear(x);
        return;
    }
    weapon_moves(x);
    weapon_pulled_down(0x44, x);
}

/* ---- the daggers ---- */

void dagger_works(void)
{
    /* 0 dagger_starts, 1 dagger_flies, 2 dagger_stuck, 3 weapon_drops */
    run_state(0xC85E);
}

/* The first of each three slots brings the other two along. */
void dagger_starts(void)
{
    u8 x = game.self;
    if (!leaves_the_hand(x)) return;
    if (x == SUBWEAPONS || x == SUBWEAPONS + 3 || x == SUBWEAPONS + 6) {
        obj.kind[x + 1] = DAGGER;
        obj.kind[x + 2] = DAGGER;
    }
    set_speed_y(x, nth(0xC866, x - SUBWEAPONS));
    dagger_thrown(x);
}

void dagger_thrown(u8 x)
{
    play_sound(THROW);
    weapon_faces(x);
    put_at_hero(x, 10, -11);
    speed_x_nth(2, x, RICHTER_SPEEDS_X);
    weapon_speed_by_side(x);
    obj.weapon[x] = AS_DAGGER;
    weapon_starts(DAGGER_ACT, x);
    obj.picture[x] = DAGGER_PICTURE;
}

void dagger_flies(void)
{
    u8 x = game.self;
    weapon_ends_outside(x);
    if (obj.side[obj.hit[x]] == AN_ENEMY) {
        if (weapon_hit[x] == WENT_IN) {
            weapon_stops_x(x);
            obj.picture[x] = DAGGER_STUCK;
            obj.state[x]++;
            /* (in something that doesn't count as an enemy anymore it was to stay for 6, harmless; but then it
             * doesn't get here) */
            obj.wait[x] = 4;
            obj.side[x] = 1;
            return;
        }
        if (weapon_hit[x] == BOUNCED_OFF) {
            obj.side[x] = 0;
            set_speed_x(x, nth(0xC98D, obj.left[x]));
            weapon_act_start(DAGGER_WARDED_OFF, x, RICHTER_WEAPON_ACTS);
            speed_y_nth(2, x, RICHTER_SPEEDS_Y);
            play_sound(CLANK);
            obj.state[x] = DAGGER_DROPS;
            return;
        }
    }
    weapon_moves(x);
    weapon_strikes(x);
    weapon_hit[x] = 0;
}

void dagger_stuck(void)
{
    u8 x = game.self;
    weapon_moves(x);
    if (--obj.wait[x] == 0) object_clear(x);
}

/* ---- the holy water ---- */

#define breaks_inside obj.timer                              /* in the ground or on stairs: the fire can't run there */

void holy_water_works(void)
{
    /* 0 holy_water_starts, 1 holy_water_flies, 2 holy_water_breaks, 3 holy_water_bursts, 4 holy_fire_runs, 5
     * holy_fire_falls */
    run_state(0xCB72);
}

void holy_water_starts(void)
{
    u8 x = game.self;
    if (!leaves_the_hand(x)) return;
    weapon_faces(x);
    put_at_hero(x, 12, -18);
    speed_x_nth(3, x, RICHTER_SPEEDS_X);
    weapon_speed_by_side(x);
    speed_y_nth(4, x, RICHTER_SPEEDS_Y);
    obj.weapon[x] = AS_HOLY_WATER;
    obj.sheet[x] = 1;
    obj.picture[x] = BOTTLE;
    obj.state[x]++;
}

void weapon_moves_striking(u8 x)
{
    weapon_strikes(x);
    weapon_moves(x);
}

enum { FLIES_ON, BREAKS_ON_FLOOR, BREAKS_INSIDE };

/* A floor is ground with nothing in the bottle's own place, or none left 16 pixels farther down. */
static u8 bottle_meets(u8 x)
{
    if (obj.y_page[x] == 0 && (s8)obj.speed_y[x] >= 0) {
        u8 ground = weapon_ground_below(8, x, NULL);
        if (ground & FIRM_STAIRS) return BREAKS_INSIDE;
        if (ground != 0) {
            if (weapon_ground_below(0, x, NULL) == 0) return BREAKS_ON_FLOOR;
            if (weapon_ground_below(0x10, x, NULL) != 0) return BREAKS_INSIDE;
        }
    }
    return weapon_ground_below(0, x, NULL) & FIRM_STAIRS ? BREAKS_INSIDE : FLIES_ON;
}

void holy_water_flies(void)
{
    u8 x = game.self;
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    u8 how = bottle_meets(x);
    if (how == FLIES_ON) {
        weapon_moves_striking(x);
        return;
    }
    if (how == BREAKS_INSIDE) breaks_inside[x] = 1;
    play_sound(GLASS);
    obj.y[x] -= tmp[2];
    weapon_stops(x);
    obj.y_part[x] = 0;
    obj.picture[x] = BOTTLE_BROKEN;
    obj.wait[x] = 3;
    object_next_state(x);
}

void holy_water_breaks(void)
{
    u8 x = game.self;
    weapon_moves_striking(x);
    if (--obj.wait[x] != 0) return;
    if (breaks_inside[x]) {
        weapon_act_start(WATER_BURSTS, x, RICHTER_WEAPON_ACTS);
        object_next_state(x);
        return;
    }
    weapon_act_start(FIRE_RUNS, x, RICHTER_WEAPON_ACTS);
    speed_x_nth(6, x, RICHTER_SPEEDS_X);
    weapon_speed_by_side(x);
    obj.v2[x] = obj.x[x];                                    /* where the fire starts from */
    obj.v3[x] = obj.x_page[x];
    obj.v4[x] = obj.x_part[x];
    obj.state[x] = HOLY_FIRE_RUNS;
}
