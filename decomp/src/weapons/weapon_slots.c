/* Every frame the weapons work slot by slot: first the two for what surrounds the hero, then the others. Each finds
 * its slot in game.self. Richter's kinds and Maria's have tables of their own, and are loaded with the hero. */
#include "weapons.h"

enum { RICHTER_EFFECTS = 0xC340, RICHTER_WEAPONS = 0xC3BE, MARIA_EFFECTS = 0xC6F7, MARIA_WEAPONS = 0xC73B };

/* ---- Richter's ---- */

void richter_effect_works(u8 x)
{
    /* 0 weapon_none, 1 and 2 richter_flame_works, 3 richter_question_works, 4 richter_dust_works */
    call_at(nth(RICHTER_EFFECTS, obj.kind[x]));
}

void richter_effects_work(void)
{
    for (u8 x = EFFECTS; x != WHIP_SLOT; x++) {
        game.self = x;
        richter_effect_works(x);
    }
}

void richter_weapon_works(u8 x)
{
    game.self = x;
    /* 0 weapon_none, 1 whip_works, 2 axe_works, 3 cross_works, 4 holy_water_works, 5 dagger_works, 6 stopwatch_works,
       7 key_works, 8 bible_works, 9 cross_trail_works, $0A holy_fire_works; the item crashes: $0B axe_crash_works,
       $0C dagger_crash_works, $0D whip_crash_works, $0E holy_rain_works, $0F holy_rain_drop_works,
       $10 stopwatch_crash_works, $11 key_crash_works, $12 cross_crash_works, $13 bible_crash_works,
       $14 bible_page_works; $15 weapon_none, $16 whip_spark_works */
    call_at(nth(RICHTER_WEAPONS, obj.kind[x]));
}

void richter_weapons_work(void)
{
    richter_effects_work();
    for (u8 x = WHIP_SLOT; x != WEAPONS_END; x++) richter_weapon_works(x);
}

/* ---- Maria's ---- */

void maria_effect_works(u8 x)
{
    /* 0 weapon_none, 1 and 2 maria_flame_works, 3 maria_question_works, 4 maria_dust_works */
    call_at(nth(MARIA_EFFECTS, obj.kind[x]));
}

void maria_effects_work(void)
{
    for (u8 x = EFFECTS; x != WHIP_SLOT; x++) {
        game.self = x;
        maria_effect_works(x);
    }
}

/* It gives back its slot. */
u8 maria_weapon_works(u8 x)
{
    game.self = x;
    /* 0 weapon_none, 1 dove_works, 2 cat_works, 3 dragon_works, 4 turtle_shell_works, 5 red_bird_works, 6 egg_works,
       7 dove_key_works, 8 song_works, 9 turtle_shell_breaks, $0A maria_double_works, $0B turtle_blast_works, $0C
       small_turtle_works; the item crashes: $0D phoenix_works, $0E tiger_works, $0F turtle_crash_works, $10
       dragon_crash_works, $11 egg_crash_works, $12 maria_key_crash_works, $13 song_crash_works; $14 egg_dove_works,
       $15 phoenix_fire_works, $16 dragon_body_works, $17 egg_crash_dove_works, $18 jump_star_works */
    return call_regs(nth(MARIA_WEAPONS, obj.kind[x]), (Regs){0}).x;
}

void maria_weapons_work(void)
{
    maria_effects_work();
    for (u8 x = WHIP_SLOT; x != WEAPONS_END; x++) x = maria_weapon_works(x);
}

/* ---- */

/* a free slot */
u8 weapon_none(void)
{
    return game.self;
}

/* a kind of object that is gone at once: 2, in the stages' own tables */
void object_ends(u8 x)
{
    object_clear(x);
}

/* Maria's, when she is hit, say: all but the turtle's shell and the small turtle on top of it. */
void weapons_clear_but_turtle(void)
{
    enum { SHELL = 4, SMALL_TURTLE = 0x0C, SITS = 2 };
    for (u8 x = EFFECTS; x != WEAPONS_END; x++)
        if (obj.kind[x] != SHELL && !(obj.kind[x] == SMALL_TURTLE && obj.state[x] == SITS)) object_clear(x);
    game.slowed = 0;
    hero.kept_select = 0;
    hero.kept_buttons = 0;
}
