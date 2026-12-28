/* Maria's item crashes, which SELECT sets off if there are hearts for them (hero_attacks.c). She calls, standing or on
 * the stairs, and a great animal comes: the phoenix and the tiger take her along on their way over the screen, the
 * turtle and the dragon do it alone. For the last one she sings. Enemies stand still while it begins, and hardly
 * anything can hurt her.
 *
 * Here she does her part; the animals are in ../weapons. */
#include "../weapons/weapons.h"

/* what she does (obj.act), and the picture in which she has called; from there on the song has an act of its own */
enum { ACT_ON_TIGER = 0x2C, ACT_ON_PHOENIX, ACT_SINGS = 0x2F, PICTURE_HAS_CALLED = 0x52 };
enum { CRASH_KINDS = 0x0D };                                 /* the first weapon (obj.kind) of a crash */
enum { CRASH_ON_GROUND = 2, CRASH_ON_STAIRS = 5 };           /* obj.step */
enum { SHE_MOUNTS = 2 };                                     /* hero.crash_sign; from the animal it is 1: here I am */
enum { SLOWED_BY_CRASH = 2, COLORS_OF_CALL = 0x1B };

/* ---- how it begins and ends ---- */

void maria_crash_on_ground(void)
{
    obj.state[HERO] = STANDS;
    obj.step[HERO] = CRASH_ON_GROUND;
    maria_crash_starts(MARIA_CALLS);
}
void maria_crash_on_stairs(void)
{
    obj.step[HERO] = CRASH_ON_STAIRS;
    maria_crash_starts(MARIA_CALLS_ON_STAIRS);
}

void maria_crash_starts(u8 act)
{
    hero_act_start(act, MARIA_ACTS);
    hero_stops();
    object_clear(SUBWEAPONS);
    u8 kind = rd(0xA3AD + game.subweapon);
    obj.kind[SUBWEAPONS] = kind;
    hero.crash = kind - CRASH_KINDS;
    u8 sound = rd(0xA3B6 + hero.crash);
    if (sound != 0) play_sound(sound);
    hero.crash_step = 0;
    hero.crash_sign = 0;
    game.slowed = SLOWED_BY_CRASH;
    safe_for[HERO] = 0xFF;
    maria_forgets_buttons();
}

void maria_crash_works(void)
{
    hero_feels_ground(MARIA_FEET);
    if (!hero_has_no_ground(MARIA_FEET)) maria_comes_up_to_ground();
    /* 0 maria_phoenix_crash, 1 maria_tiger_crash, 2 (turtle) and 3 maria_dragon_crash, 4 (egg) and 5 (key)
     * maria_crash_plays_out, 6 maria_song_crash */
    call_at(nth(0xA4F9, hero.crash));
}

void maria_crash_next_step(void)
{
    hero.crash_step++;
}

void maria_crash_over(void)
{
    hero.subweapon_unloaded = 1;
    safe_for[HERO] = 0x20;                                   /* (and taken back at once) */
    safe_for[HERO] = 0;
}

void maria_crash_ends(void)
{
    maria_crash_over();
    if (obj.state[HERO] != STANDS) {
        obj.step[HERO] = 0;
        hero_rests_on_stairs(0xAF2D);
        return;
    }
    hero.on_stairs = 0;
    maria_stands_still();
}

/* ---- the calls ---- */

void maria_crash_calls(void)
{
    hero_act_step(MARIA_ACTS);
    if (obj.picture[HERO] != PICTURE_HAS_CALLED) return;
    hero_colors_change(COLORS_OF_CALL);
    maria_crash_next_step();
}

void maria_dragon_crash(void)
{
    if (hero.crash_step == 0) {
        maria_crash_calls();
        return;
    }
    if (!hero_act_ended(MARIA_ACTS)) return;
    game.slowed = 0;
    maria_crash_ends();
}

void maria_crash_plays_out(void)
{
    game.slowed = 0;
    if (hero_act_ended(MARIA_ACTS)) maria_crash_ends();
}

void maria_song_crash(void)
{
    if (hero.crash_step != 0) {
        if (hero_act_ended(MARIA_ACTS)) maria_crash_ends();
        return;
    }
    hero_act_step(MARIA_ACTS);
    if (obj.picture[HERO] != PICTURE_HAS_CALLED) return;
    hero_act_start(ACT_SINGS, MARIA_ACTS);
    maria_crash_next_step();
}

/* ---- with the phoenix and the tiger ---- */

void maria_tiger_crash(void)
{
    /* 0 maria_crash_calls, 1 maria_crash_mounts, 2 maria_crash_rides */
    call_at(nth(0xA553, hero.crash_step));
}
void maria_phoenix_crash(void)
{
    /* 0 maria_crash_calls, 1 maria_phoenix_mounts, 2 maria_crash_rides */
    call_at(nth(0xA5C7, hero.crash_step));
}

/* It is where she is: up, and through walls from now on. */
void maria_crash_mounts(void)
{
    if (hero.crash_sign == 0) return;
    hero_act_start(ACT_ON_TIGER, MARIA_ACTS);
    hero.crash_sign = SHE_MOUNTS;
    safe_for[HERO] = 0xFF;
    game.slowed = 0;
    hero.on_stairs = 1;
    game.hero_flags = 0;
    maria_crash_next_step();
}
void maria_phoenix_mounts(void)
{
    maria_crash_mounts();
    if (hero.crash_step != 1) hero_act_start(ACT_ON_PHOENIX, MARIA_ACTS);
}

/* When it comes by again, she jumps off. */
void maria_crash_rides(void)
{
    hero_act_step(MARIA_ACTS);
    hero.on_stairs = 1;
    game.hero_flags = 0;
    if (hero.crash_sign == 0) return;
    maria_crash_over();
    hero.on_stairs = 0;
    if (obj.y[HERO] < 0x10) obj.y[HERO] = 0;
    maria_jumps();
}
