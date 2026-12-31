/* Richter's whip. It is drawn over him, a picture for each of his: he stands, crouches, is on stairs. Whoever presses
 * forward just as it is stretched out gets a longer one. When it hits, he and it stay as they are for four frames,
 * and a spark shows. */
#include "weapons.h"

enum { STRIKES = 1, STRETCHED = 6 };                         /* the hero's step; the whip's */
enum { STRETCHES_AT = 0x0C, GLOWS_AT = 0x0E };               /* frames since it started */
enum { LONG_PICTURES = 0x8E, UNDER_STATUS_BAR = 0x28, OWN_PALETTE = 0x80, NO_ACT = 0xFF };

#define whip_time obj.timer
#define whip_longer obj.v2
#define whip_has_held obj.v3

bool (*hero_whips)(u8 x);                                    /* (the port's: view.h) */

void whip_works(void)
{
    u8 x = game.self;
    if (hero_whips && hero_whips(x)) return;
    if (obj.state[x] == 0) {
        obj.weapon[x] = AS_WHIP;
        weapon_faces(x);
        weapon_at_hero(x);
        weapon_starts(rd(0xC505 + obj.state[HERO]), x);
        return;
    }
    weapon_flickers_no_more(x);
    weapon_faces(x);
    whip_time[x]++;
    whip_gets_longer(x);
    weapon_at_hero(x);
    /* (he may land, or start to fall, with the whip out) */
    obj.act[x] = rd(0xC505 + obj.state[HERO]);
    if (obj.act[x] == NO_ACT || obj.step[HERO] != STRIKES) {
        object_clear(x);
        return;
    }
    whip_holds_on_hit(x);
    if (weapon_act_ended(x, RICHTER_WEAPON_ACTS)) {
        object_clear(x);
        return;
    }
    if (whip_time[x] >= GLOWS_AT) obj.palette[x] = rd(0xC4ED + whip_time[x] - GLOWS_AT) | OWN_PALETTE;
    whip_looks_longer(x);
    whip_sparks(x);
    weapon_strikes(x);
    if (obj.y[x] < UNDER_STATUS_BAR) weapon_flickers(x);
}

void whip_gets_longer(u8 x)
{
    if (whip_time[x] >= STRETCHES_AT && !whip_longer[x] && (game.pressed & rd(0xC4EB + obj.left[x]))) whip_longer[x]++;
}

/* Four of its pictures, every seventh, have it stretched out: these have longer ones. (Its colors change with the
 * time; the first two frames look up theirs past the table.) */
void whip_looks_longer(u8 x)
{
    if (!whip_longer[x]) return;
    for (u8 n = 0; n < 4; n++) {
        if (obj.picture[x] != 7 * (n + 1)) continue;
        obj.picture[x] = LONG_PICTURES + n;
        obj.palette[x] = rd(0xC4F9 + (u8)(whip_time[x] - GLOWS_AT)) | OWN_PALETTE;
        return;
    }
}

/* Once, for the whip and for him. */
void whip_holds_on_hit(u8 x)
{
    if (whip_has_held[x] || act_step[x] != STRETCHED || !hero.whip_has_hit) return;
    obj.wait[x] += 4;
    obj.wait[HERO] = obj.wait[x] - 1;
    whip_has_held[x]++;
}

void whip_sparks(u8 x)
{
    u8 what = obj.hit[x];
    if (what >= WEAPONS_END && obj.side[what] >= AN_ENEMY) {
        whip_makes_spark(x);
        hero.whip_has_hit = 1;
    }
    obj.hit[x] = 0;
}

/* It stays where it was made (whip_makes_spark) until it has burned out. */
void whip_spark_works(void)
{
    u8 x = game.self;
    weapon_moves(x);
    if (weapon_act_ended(x, RICHTER_WEAPON_ACTS)) object_clear(x);
}
