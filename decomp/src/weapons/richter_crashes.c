/* The smaller ones of Richter's item crashes; the others have files of their own.
 * - Without a subweapon: a ring of flames goes round him once, the colors flash, and then he lashes out with a long
 *   whip of fire.
 * - The axe: a ring of axes turns round him, then out in a spiral, off the screen.
 * - The dagger: one dagger after another out of his hand, at different heights.
 * - The key: he holds it up, and nothing happens. */
#include "crashes.h"

enum { DAGGER_CRASH = 0x0C, WHIP_CRASH };                    /* kinds */
enum { AXE_SPINS = 8, FLAME_WHIP_LASHES = 0x15, FLAME_BURNS = 0x17 };  /* acts */
enum { RING_ANGLES = 0xCFFF, RING_TURNS = 0xCF57, RING_TURNS_AT_PACE = 0xCF5F };
enum { FLAME_WHIP_BOXES = 0xDD48, FLAME_WHIP_PICTURE = 0x6E, PARTS_END = 0x0F };

/* the ring */
#define ring_waits obj.v5                                    /* frames until it opens */
#define ring_turn obj.v6                                     /* how fast it turns: a place in RING_TURNS */

/* ---- the ring of the axes, and of the whip's flames ---- */

void axe_crash_works(void)
{
    /* 0 crash_ring_starts, 1 crash_ring_turns */
    run_state(0xCF12);
}

void crash_ring_starts(void)
{
    u8 x = game.self;
    if (act_step[HERO] != 2) return;
    weapon_faces_flickering(x);
    put_at_hero(x, 0, -8);
    pace[x]++;
    course[x] = rd(RING_ANGLES + x);
    obj.weapon[x] = AS_AXE;
    ring_waits[x] = 0x40;
    weapon_starts(AXE_SPINS, x);
    if (obj.kind[x] != WHIP_CRASH) play_sound(0x3D);
    play_sound(0x3E);
}

/* Round the hero first; then faster and faster, which makes a spiral. */
void crash_ring_turns(void)
{
    u8 x = game.self;
    course[x] += rd(RING_TURNS + (u8)(obj.left[x] + ring_turn[x]));
    if (ring_waits[x] != 0 && --ring_waits[x] == 0) {
        weapon_flickers_no_more(x);
        colors_flash(obj.kind[x] == DAGGER_CRASH ? 3 : 1, 3);  /* (the daggers don't come here) */
    }
    if (ring_waits[x] == 0) {
        add_pace(x, 0x0070);
        if (pace[x] == 0x0F) pace_part[x] = 0;
        ring_turn[x] = rd(RING_TURNS_AT_PACE + pace[x]);
    }
    if (obj.y_page[x] == 2 || outside_by(x, 0x20)) object_clear(x);
    else weapon_flies_round(x);
}

/* (the bible flies like this too) */
void weapon_flies_round(u8 x)
{
    weapon_act_step(x, RICHTER_WEAPON_ACTS);
    weapon_strikes(x);
    weapon_moves(x);
    set_speed_on_course(x);
}

/* ---- without a subweapon: the whip of fire ---- */

/* Slot 5 becomes the whip that is seen, those behind it only have its boxes. */
void whip_crash_works(void)
{
    /* 0 whip_crash_ring_starts, 1 whip_crash_ring_turns, 2 flame_whip_starts, 3 flame_whip_lashes */
    run_state(0xD2E4);
}

void whip_crash_ring_starts(void)
{
    crash_ring_starts();
    u8 x = game.self;
    if (obj.state[x] == 0) return;
    set_pace(x, 0x0160);
    ring_waits[x] = 0x3C;
    weapon_act_start(FLAME_BURNS, x, RICHTER_WEAPON_ACTS);
}

void whip_crash_ring_turns(void)
{
    crash_ring_turns();
    u8 x = game.self;
    if (ring_waits[x] != 0) return;
    obj.state[x]++;
    if (x != SUBWEAPONS) object_clear(x);
}

void flame_whip_starts(void)
{
    u8 x = game.self;
    if (obj.step[HERO] != 1) return;
    obj.weapon[x] = AS_CRASH;
    obj.sheet[x] = 1;
    weapon_faces(x);
    weapon_act_start(FLAME_WHIP_LASHES, x, RICHTER_WEAPON_ACTS);
    obj.state[x]++;
    flame_whip_at_hero(x);
    flame_whip_strikes(x);
}

void flame_whip_lashes(void)
{
    u8 x = game.self;
    weapon_faces(x);
    flame_whip_at_hero(x);
    if (!weapon_act_ended(x, RICHTER_WEAPON_ACTS)) {
        flame_whip_strikes(x);
        return;
    }
    do object_clear(x); while (++x != PARTS_END);
}

/* (Richter's states 11 and 12 are jumps no different from 3; nothing puts him in them any more.) */
void flame_whip_at_hero(u8 x)
{
    weapon_at_hero(x);
    if (obj.state[HERO] == 11) add_x(x, nth(0xD392, obj.left[x]));
    else if (obj.state[HERO] == 12) add_x(x, nth(0xD396, obj.left[x]));
}

void flame_whip_strikes(u8 x)
{
    SET16(tmp[0], nth(FLAME_WHIP_BOXES, obj.picture[x] - FLAME_WHIP_PICTURE));
    flame_whip_sets_boxes();
}

static u8 next_byte(u16 list, u8 *at)
{
    return rd(list + (*at)++);
}
static u16 next_word(u16 list, u8 *at)
{
    u8 low = next_byte(list, at);
    return next_byte(list, at) << 8 | low;
}

/* takes the picture's list in tmp[0], tmp[1]: how many boxes; and for each how far down and across it is, and which */
void flame_whip_sets_boxes(void)
{
    u16 list = PTR(tmp[0]);
    u8 at = 1;
    u8 part = SUBWEAPONS + 1;
    tmp[3] = rd(list);
    do {
        set_y(part, AT_Y(SUBWEAPONS) + next_word(list, &at));
        int across = next_word(list, &at);
        if (obj.left[SUBWEAPONS]) {
            tmp[4] = across;
            across = -across;
        }
        set_x(part, AT_X(SUBWEAPONS) + across);
        u8 box = next_byte(list, &at);
        weapon_box_set(box, part, at == 0);                  /* (which is never: the lists are short) */
        obj.weapon[part] = AS_CRASH;
        obj.side[part] = 1;
        part++;
    } while (--tmp[3] != 0);
}

/* ---- the dagger's and the key's ---- */

void dagger_crash_works(void)
{
    /* 0 dagger_crash_throws, 1 dagger_flies, 2 dagger_stuck, 3 weapon_drops */
    run_state(0xD065);
}

void dagger_crash_throws(void)
{
    u8 x = game.self;
    dagger_thrown(x);
    add_y(x, nth(0xD0A4, x - SUBWEAPONS));
    weapon_faces(x);
    add_x(x, nth(0xD0A0, obj.left[HERO]));
}

void key_crash_works(void)
{
    u8 x = game.self;
    if (obj.step[HERO] != 2 && obj.step[HERO] != 3) {
        hero_wonders();
        object_clear(x);
        return;
    }
    if (obj.state[x] != 0) {
        weapon_at_hero(x);
        obj.palette[x] = rd(0xD6EA + (game.frame & 1));
        return;
    }
    if (act_step[HERO] != 2) return;
    obj.picture[x] = 0x7A;
    obj.sheet[x] = 1;
    weapon_faces(x);
    weapon_at_hero(x);
    object_next_state(x);
}
