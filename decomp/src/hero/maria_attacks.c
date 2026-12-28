/* What Maria sends out: doves, two at a time; the animal she has for a subweapon, two of them; or herself into the
 * turtle's shell. And her double, who comes out of her with fists when the pad was led the right way before
 * (hero_pad.c). */
#include "../weapons/weapons.h"

/* what she does (obj.act) */
enum { ACT_ATTACK = 0x20, ACT_INTO_SHELL = 0x26, ACT_INTO_SHELL_IN_AIR, ACT_FIST = 0x29 };
/* the weapons (obj.kind), of which 2 to 8 are the subweapons */
enum { DOVE = 1, TURTLE = 4, DOVE_KEY = 7, DOUBLE = 0x0A, SMALL_TURTLE = 0x0C };
enum { ATTACKS = 1 };                                        /* obj.step */
enum { DOVES_END = 5, DOUBLE_SLOT = 0x0F, SMALL_TURTLE_SLOT = 9 };
enum { SMALL_TURTLE_FROM = 0x50 };                           /* hearts */

/* True: she strikes the pose that goes with it; false: no dove can fly now, or something else has begun. */
bool maria_attacks(void)
{
    bool pose;
    if ((s8)hero.attack < 0) return maria_fist_starts();
    if (hero.attack != 0) return maria_sends_animal();
    maria_sends_dove(&pose);
    return pose;
}

/* Gives the dove's slot; *sent is false when both are out already. */
u8 maria_sends_dove(bool *sent)
{
    u8 x = WHIP_SLOT;
    if (obj.kind[x] != 0) x++;
    bool can = obj.kind[x] == 0;
    if (can) {
        object_clear(x);
        can = maria_dove_starts(DOVE, x);
    }
    if (sent) *sent = can;
    return x;
}

bool maria_dove_starts(u8 kind, u8 x)
{
    obj.kind[x] = kind;
    play_sound(4);
    return maria_attack_done();
}

bool maria_attack_done(void)
{
    hero.kept_buttons = 0;
    return true;
}

/* A dove carries the key: it is an object of its own, which goes where the dove goes (obj.timer: the dove's slot). */
static bool sends_key(void)
{
    bool sent;
    u8 dove = maria_sends_dove(&sent);
    if (!sent) return false;
    for (int x = SUBWEAPONS; x < DOUBLE_SLOT; x++) {
        if (obj.kind[x] != 0) continue;
        object_clear(x);
        obj.kind[x] = DOVE_KEY;
        obj.timer[x] = dove;
        return false;
    }
    return true;
}

/* On the ground or in the air, but not while she is hit. With hearts to spare a small turtle helps. */
static bool goes_into_shell(void)
{
    u8 how = rd(0xA4B2 + obj.state[HERO]);
    if (how == 2) return true;
    hero_act_start(how == 0 ? ACT_INTO_SHELL : ACT_INTO_SHELL_IN_AIR, MARIA_ACTS);
    obj.timer[HERO] = 0;
    obj.state[HERO] = IN_SHELL;
    obj.step[HERO] = 0;
    object_clear(SUBWEAPONS);
    obj.kind[SUBWEAPONS] = TURTLE;
    hero_stops();
    if (game.hearts < SMALL_TURTLE_FROM) return false;
    object_clear(SMALL_TURTLE_SLOT);
    obj.kind[SMALL_TURTLE_SLOT] = SMALL_TURTLE;
    return false;
}

bool maria_sends_animal(void)
{
    play_sound(0x69);
    u8 what = game.subweapon;
    if (what == DOVE_KEY) return sends_key();
    if (what == TURTLE) return goes_into_shell();
    u8 x = obj.kind[SUBWEAPONS] != 0 ? SUBWEAPONS + 3 : SUBWEAPONS;
    object_clear(x);
    obj.kind[x] = what;
    return maria_attack_done();
}

/* (what it gives means nothing) */
bool maria_fist_starts(void)
{
    play_sound(0x6A);
    obj.state[HERO] = FIST;
    obj.step[HERO] = 0;
    object_clear(DOUBLE_SLOT);
    obj.kind[DOUBLE_SLOT] = DOUBLE;
    bool given = hero_act_start(ACT_FIST, MARIA_ACTS);
    maria_forgets_buttons();
    hero_stops();
    return given;
}

/* ---- the pose, with an arm held out ---- */

void maria_attack_act(u8 act)
{
    hero_act_start(act, MARIA_ACTS);
    obj.step[HERO] = ATTACKS;
}

void maria_attack_standing(void)
{
    obj.state[HERO] = STANDS;
    maria_attack_act(ACT_ATTACK);
}

/* It doesn't keep her from anything she does standing. */
void maria_stands_attacking(void)
{
    if (!hero_act_ended(MARIA_ACTS)) {
        maria_waits();
        if (obj.act[HERO] == ACT_ATTACK) return;
    }
    hero_feels_ground(MARIA_FEET);
    if (!hero_has_no_ground(MARIA_FEET)) maria_comes_up_to_ground();
    if (obj.state[HERO] == STANDS) maria_stands_still();
}

void maria_attacks_crouched(void)
{
    if (!hero_act_ended(MARIA_ACTS)) {
        maria_stays_crouched();
        return;
    }
    hero.attack = 0;
    obj.step[HERO] = 0;
}

void maria_attacks_on_stairs(void)
{
    if (maria_attacks()) maria_attack_act(ACT_ATTACK);
}

void maria_stairs_attack_goes_on(void)
{
    if (hero_act_goes_on(MARIA_ACTS)) return;
    hero_rests_on_stairs(0xAF2D);
}
