/* Each frame every object is looked at: does the hero or a weapon touch it? What then happens to both depends on
 * what kind of weapon it was (obj.weapon; the hero's body is one too). hits.c finds out whether they touch. */
#include "../weapons/weapons.h"

#define cannot_be_hit obj.v11                                /* for so many frames */

/* obj.class: what doesn't go into it but bounces off */
enum { STOPS_DAGGER = 1, STOPS_CROSS = 2, STOPS_AXE = 0x80 };

/* `kinds`: the routines below, by obj.weapon from 1 on. The hero: 1 to 4; the dagger 6, the axe 8, the cross 9;
 * hit_without_spark for holy water and 0x0C, hit_with_spark for the others.
 * gives tmp[0], tmp[1] */
void weapons_hit_objects(u16 kinds)
{
    weapons_find_middles();
    for (u8 x = SLOTS - 1; x >= WEAPONS_END; x--) {
        object_meets_weapons(x, kinds);
        if (cannot_be_hit[x] == 0) continue;
        obj.hit_by[x] = 0;
        cannot_be_hit[x]--;
    }
}

/* The object may be something to pick up or a door; if it is an enemy, it hurts the hero. The first one counts. */
void hero_meets_object(u8 x, u8 y)
{
    obj.hit_by[x] = obj.weapon[y];
    if (obj.hit_by[HERO] != 0) return;
    obj.hit_by[HERO] = obj.harm[x];
    obj.life[HERO] = obj.score[x];
}

void hit_without_spark(u8 x, u8 y)
{
    obj.hit_by[x] = obj.weapon[y];
}

/* ---- weapons that some objects stop ---- */

void hit_unless_bounced(u8 came_of_it, u8 x, u8 y)
{
    if (came_of_it != BOUNCED_OFF) hit_with_spark(x, y);
}

void dagger_hits(u8 x, u8 y)
{
    weapon_hit[y] = obj.class[x] & STOPS_DAGGER ? BOUNCED_OFF : WENT_IN;
    hit_unless_bounced(weapon_hit[y], x, y);
}

void cross_hits(u8 x, u8 y)
{
    weapon_hit[y] = obj.class[x] & STOPS_CROSS ? BOUNCED_OFF : WENT_IN;
    hit_unless_bounced(weapon_hit[y], x, y);
}

/* The axe hurts even what it bounces off, as if it were the whip. */
void axe_hits(u8 x, u8 y)
{
    weapon_hit[y] = obj.class[x] & STOPS_AXE ? BOUNCED_OFF : WENT_IN;
    if (weapon_hit[y] == BOUNCED_OFF) obj.weapon[y] = AS_WHIP;
    hit_with_spark(x, y);
}
