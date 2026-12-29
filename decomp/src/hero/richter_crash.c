/* Richter's item crashes, which SELECT sets off if there are hearts for them (hero_attacks.c). He jumps up, hangs in
 * the air with his coat fluttering, and comes down when it is over; nothing can hurt him so long. Without a subweapon
 * it is the burning whip. The daggers are different: he keeps his feet on the ground, or on the stairs, and throws one
 * each frame for a second and a half.
 *
 * Here he does his part; what flies about is in ../weapons. */
#include "../weapons/weapons.h"

/* what he does (obj.act) */
enum { ACT_CRASH = 0x23, ACT_THROWS_DAGGERS = 0x2A };
/* the weapons (obj.kind) */
enum { AXE_CRASH = 0x0B, DAGGER, WHIP_CRASH, HOLY_RAIN, STOPWATCH_CRASH = 0x10, KEY_CRASH, CROSS_CRASH, BIBLE_CRASH };
enum { SUBWEAPON_DAGGER = 5 };                               /* game.subweapon */
/* obj.step: standing; on stairs; in the air */
enum { THROWS_DAGGERS = 2, THROWS_DAGGERS_ON_STAIRS = 5, RISES = 2, COMES_DOWN = 0 };
enum { DAGGERS_FOR = 0x60, HANGS_FOR = 0x40, COLORS_OF_CRASH = 0x0C };

void richter_crash(void)
{
    richter_forgets_buttons();
    if (game.subweapon == SUBWEAPON_DAGGER) {
        richter_dagger_crash();
        return;
    }
    obj.state[HERO] = JUMPS;
    obj.step[HERO] = RISES;
    richter_leaps();
    safe_for[HERO] = 0xFF;
    obj.side[HERO] = 0;
    hero_act_start(ACT_CRASH, RICHTER_ACTS);
    richter_says(SAYS_CRASH);
    /* 0 richter_whip_crash, 1 and 2 richter_axe_crash, 3 richter_cross_crash, 4 richter_water_crash, 5
     * richter_dagger_crash, 6 richter_watch_crash, 7 richter_key_crash, 8 richter_bible_crash */
    call_at(nth(0xA621, game.subweapon));
}

/* ---- in the air ---- */

void richter_crash_rises(void)
{
    richter_gravity();
    if (hero_act_goes_on(RICHTER_ACTS)) return;
    hero_colors_change(COLORS_OF_CRASH);
    obj.wait[HERO] = HANGS_FOR;
    hero_stops();
    obj.step[HERO]++;
}

void richter_crash_hangs(void)
{
    obj.picture[HERO] = rd(0xAAFD + (obj.wait[HERO] >> 1 & 1));
    if (--obj.wait[HERO] != 0) return;
    hero_colors_change(COLORS_AS_USUAL);
    safe_for[HERO] = obj.kind[SUBWEAPONS] == KEY_CRASH ? 1 : 0x28;
    hero.subweapon_unloaded = 1;
    hero_act_start(rd(0xAAFF + game.subweapon), RICHTER_ACTS);
    obj.step[HERO] = COMES_DOWN;
    obj.side[HERO] = 1;
    if (obj.kind[SUBWEAPONS] == WHIP_CRASH) obj.step[HERO]++;            /* goes on in the fall, like a strike */
}

/* ---- the weapons for it ---- */

/* one that makes the others itself, */
void richter_crash_makes(u8 kind)
{
    obj.kind[SUBWEAPONS] = kind;
}
/* or all of them at once */
void richter_crash_fills_slots(u8 kind)
{
    for (int x = SUBWEAPONS; x < WEAPONS_END; x++) obj.kind[x] = kind;
}

void richter_whip_crash(void)
{
    richter_crash_fills_slots(WHIP_CRASH);
}
void richter_axe_crash(void)
{
    richter_crash_fills_slots(AXE_CRASH);
}
void richter_cross_crash(void)
{
    richter_crash_makes(CROSS_CRASH);
}
void richter_water_crash(void)
{
    richter_crash_makes(HOLY_RAIN);
}
void richter_watch_crash(void)
{
    richter_crash_makes(STOPWATCH_CRASH);
}
/* (does nothing, and he can be hurt again sooner) */
void richter_key_crash(void)
{
    obj.kind[SUBWEAPONS] = KEY_CRASH;
    obj.side[HERO] = 1;
    safe_for[HERO] = 0x60;
}
void richter_bible_crash(void)
{
    richter_crash_makes(BIBLE_CRASH);
}

/* ---- the daggers ---- */

void richter_dagger_crash(void)
{
    hero_stops();
    hero_act_start(ACT_THROWS_DAGGERS, RICHTER_ACTS);
    richter_says(SAYS_CRASH);
    obj.state[HERO] = STANDS;
    obj.step[HERO] = THROWS_DAGGERS;
    crash_time[HERO] = DAGGERS_FOR;
}

/* act: for the way up or the way down */
void richter_daggers_on_stairs(u8 act)
{
    hero_act_start(act, RICHTER_ACTS);
    hero_stops();
    obj.step[HERO] = THROWS_DAGGERS_ON_STAIRS;
    crash_time[HERO] = DAGGERS_FOR;
}

/* On the ground he can turn around meanwhile. */
void richter_throws_daggers(void)
{
    if (game.pad & (obj.left[HERO] != 0 ? RIGHT : LEFT)) obj.left[HERO] = obj.left[HERO] == 0;
    richter_daggers_fly();
}

/* The end of his time, of the ground, or a jump puts an end to it. */
void richter_daggers_fly(void)
{
    bool on_stairs = obj.state[HERO] != STANDS;
    if (crash_time[HERO] == 0) {
        hero.subweapon_unloaded++;
        if (on_stairs) {
            hero_rests_on_stairs(0xB1A6);
        } else {
            richter_stands_still();
        }
        return;
    }
    crash_time[HERO]--;
    if (!on_stairs) {
        hero_feels_ground(RICHTER_FEET);
        if (hero_has_no_ground(RICHTER_FEET)) {
            hero.subweapon_unloaded++;
            richter_falls();
            return;
        }
    }
    if (hero_presses_jump()) {
        hero.subweapon_unloaded++;
        if (!on_stairs) {
            richter_jumps();
        } else if (obj.state[HERO] >= DOWN_RIGHT) {
            richter_leaves_stairs_down();
        } else {
            richter_leaves_stairs_up();
        }
        return;
    }
    hero_act_step(RICHTER_ACTS);
    for (int x = SUBWEAPONS; x < WEAPONS_END; x++) {
        if (obj.kind[x] != 0) continue;
        obj.kind[x] = DAGGER;
        return;
    }
}
