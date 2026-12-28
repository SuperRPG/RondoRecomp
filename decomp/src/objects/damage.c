/* What a hit does to an object: it flashes, stands still for a moment and loses life; at the end of that it dies with a
 * sound, gives its score, and may leave something behind when a weapon has killed it.
 *
 * Runs for each object in each frame before its own work (update.c). hits.c has said what has hit it. */
#include "objects.h"

#define cannot_be_hit obj.v11                                /* for so many frames */

/* obj.traits: how it dies, how a hit sounds, and what has become of it */
enum { DIES_AS = 7, HIT_SOUND_SHIFT = 3, HIT_SOUNDS = 3, SEES_THE_END = 0x20, SEES_THE_ROSARY = 0x40, DEAD = 0x80 };
enum { DIES_ITS_OWN_WAY = 0, VANISHES = 7, FLAME = 0x9A };   /* DIES_AS; the others are the flames 9B to 9E */
/* obj.traits2: frames it still flashes, what it may leave, how its death sounds */
enum { FLASHES = 3, LEAVES_SHIFT = 2, LEAVES = 7, DEATH_SOUND_SHIFT = 5 };
/* obj.flags */
enum { SLEEPS_OUTSIDE = 4, DIES_AT_THE_END = 0x20, DIES_OF_THE_ROSARY = 0x40 };
/* game.wiped_out */
enum { ROOM_IS_OVER = 1, ROSARY = 2 };
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it was the hero */
enum { FLASH_COLORS = 0x86, WORKS_WHILE_WAITING = 4 };

void object_takes_damage(u8 x)
{
    obj.traits[x] &= ~(SEES_THE_END | SEES_THE_ROSARY);
    if (obj.traits2[x] & FLASHES) {
        obj.traits2[x]--;
        if (!(obj.traits2[x] & FLASHES)) obj.palette[x] = obj.palette_kept[x];
    }
    if (obj.traits[x] & DEAD) return;
    if (game.wiped_out & ROOM_IS_OVER) {
        object_dies_with_boss(x);
    } else {
        object_is_hurt(x);
    }
}

/* The boss is beaten: what came with it goes too. */
void object_dies_with_boss(u8 x)
{
    obj.traits[x] |= SEES_THE_END;
    if (obj.flags[x] & DIES_AT_THE_END) {
        object_dies(x);
    } else {
        object_is_hurt(x);
    }
}

void object_is_hurt(u8 x)
{
    if (game.wiped_out & ROSARY) {
        obj.traits[x] |= SEES_THE_ROSARY;
        if (obj.flags[x] & DIES_OF_THE_ROSARY) {
            object_dies(x);
            return;
        }
    }
    if ((s8)obj.life[x] < 0 || obj.hit_by[x] == 0) return;
    call_at_x(0xA28D, x);                                    /* object_harm_by_hit, with the stage's table */
    u8 harm = tmp[0];
    if (harm == 0) return;
    cannot_be_hit[x] = rd(0xA26D + obj.hit_by[x]);
    obj.wait[x] = rd(0xA27D + obj.hit_by[x]);
    obj.palette_kept[x] = obj.palette[x];
    obj.palette[x] = FLASH_COLORS;
    obj.traits2[x] |= FLASHES;
    bool dead = obj.life[x] < harm;
    obj.life[x] -= harm;
    if (dead) {
        object_dies(x);
        return;
    }
    play_sound_if_seen(rd(0xA269 + (obj.traits[x] >> HIT_SOUND_SHIFT & HIT_SOUNDS)), x);
}

void object_dies(u8 x)
{
    mark_gone(x);
    /* object_gives_score, object_drops_item, object_dies_aloud: each stage has its own, with its tables */
    call_at_x(0xA2A3, x);
    call_at_x(0xA2C5, x);
    call_at_x(0xA2FE, x);
    u8 as = obj.traits[x] & DIES_AS;
    if (as == DIES_ITS_OWN_WAY) {
        obj.flags[x] &= ~SLEEPS_OUTSIDE;
        obj.class[x] = (obj.class[x] & 0x87) | WORKS_WHILE_WAITING;
        obj.traits[x] |= DEAD;
    } else if (as == VANISHES) {
        object_clear(x);
    } else {
        obj.kind[x] = FLAME + as;
        obj.state[x] = 0;
    }
}

void object_gives_score(u8 x, u16 scores)
{
    if (game.wiped_out & ROOM_IS_OVER) return;
    SET16(tmp[0], nth(scores, obj.kind[x] - 0x20));
    if (score_add_two_bytes()) hero_gets_life();
}

/* `table`: how likely it is for each of eight lists, and then the lists, of 16 things each. */
void object_drops_item(u8 x, u16 table)
{
    u8 slot;

    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    u8 list = obj.traits2[x] >> LEAVES_SHIFT & LEAVES;
    if (list == 0) return;
    list--;
    random_next(NULL);
    if (game.random >= rd(table + list)) return;
    u8 which = chance_from_objects(x, false) & 0x0F;
    u8 item = rd(table + 8 + (u8)(which + (list << 4)));
    if (free_slot_from_30(&slot, NULL)) object_make(item, x, slot);
}

void object_dies_aloud(u8 x, u16 sounds)
{
    u8 sound = obj.traits2[x] >> DEATH_SOUND_SHIFT;
    if (sound != 0) play_sound_if_seen(rd(sounds + sound - 1), x);
}

/* The flames most things die in, 9B to 9E: they rise, burn out, and are gone. */
void flame_works(u8 x)
{
    enum { FLAMES = 0x9B };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        set_speed_y(x, nth(0xA3B1, obj.kind[x] - FLAMES));
        return;
    }
    object_moves_y(x);
    obj.palette[x] = 0;
    if (animation_ended(x, nth(0xA3B9, obj.kind[x] - FLAMES))) object_clear(x);
}
