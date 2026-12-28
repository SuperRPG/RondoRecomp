/* The big green armor with the great sword (stage 7, the halls above the wheels). It stands still until the hero is
 * near or hits it, then it keeps a sword's length from them and attacks from time to time: a blow from high over its
 * head, with a step forward, or a long lunge. Each hit makes the next attack come sooner. Beaten, it stays as it
 * stood for a moment and then drops piece by piece, burning. */
#include "objects.h"

enum { BLADE = 0x4E, ARMOR_PART, SMALL_FLAMES = 0x9B };      /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, ATTACKS, FALLS_APART };  /* its states */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FEET = 0x0C };                                        /* its places for walks_until_wall */
enum { SOUND_SWORD = 0x1A, SOUND_LUNGE = 0x1F, SOUND_BLOW = 0x87, SOUND_FALLS_APART };

#define walks_left obj.v1                                    /* it may walk backward */
#define armor_ticks obj.v2                                   /* counts its frames */
#define attacks_done obj.v3
#define attacks_in obj.v4                                    /* frames */

void sword_armor_works(u8 x)
{
    armor_ticks[x]++;
    sword_armor_faces_hero(x);
    sword_armor_is_provoked(x);
    sword_armor_dies_when_beaten(x);
    /* 0 sword_armor_set_up, 1 sword_armor_waits_for_hero, 2 sword_armor_comes_closer, 3 sword_armor_backs_off,
       4 sword_armor_attacks, 5 sword_armor_falls_apart */
    run_nth(0xC5C2, obj.state[x], x);
}

void sword_armor_faces_hero(u8 x)
{
    enum { MAY_TURN = 0xC5E8 };                              /* by state */
    if ((armor_ticks[x] & 7) == 0 && rd(MAY_TURN + obj.state[x]) != 0) obj.left[x] = (way_to_hero(x) & 1) ^ 1;
}

void sword_armor_is_provoked(u8 x)
{
    if (obj.state[x] != ATTACKS && obj.hit_by[x] >= HIT_BY_WEAPON) attacks_in[x] >>= 1;
}

void sword_armor_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= FALLS_APART) return;
    object_clear(x + 1);
    obj.side[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = FALLS_APART;
    obj.step[x] = 0;
}

void sword_armor_set_up(u8 x)
{
    object_set_up(x, NULL);
    attacks_in[x] = 0xC0;
    u8 blade = x + 1;
    object_clear(blade);
    object_make(BLADE, x, blade);
}

void sword_armor_waits_for_hero(u8 x)
{
    if (obj.hit_by[x] != 0 || distance_x(x, NULL) < 0x68) obj.state[x]++;
}

void sword_armor_comes_closer(u8 x)
{
    sword_armor_walks(x);
    walks_left[x] = obj.left[x];
    if (!sword_armor_attacks_in_time(x) && distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
}

void sword_armor_backs_off(u8 x)
{
    sword_armor_walks(x);
    walks_left[x] = obj.left[x] ^ 1;
    if (!sword_armor_attacks_in_time(x) && distance_x(x, NULL) >= 0x74) obj.state[x] = COMES_CLOSER;
}

/* At one of these speeds, one for each way. True where it can't go on. */
static bool goes_at(u8 x, u16 speeds, u8 left)
{
    set_speed_x(x, nth(speeds, left));
    arg[4] = FEET;
    return walks_until_wall(x);
}

void sword_armor_walks(u8 x)
{
    animate(x, 0xC695);
    goes_at(x, 0xC6A2, walks_left[x]);
}

/* True: now. */
bool sword_armor_attacks_in_time(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return false;
    }
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
    attacks_in[x] = rd(0xC6C6 + (attacks_done[x] & 3));
    return true;
}

/* ---- it attacks ---- */

void sword_armor_attacks(u8 x)
{
    /* 0 sword_armor_chooses_attack, 1 sword_armor_strikes, 2 sword_armor_starts_lunge, 3 sword_armor_lunges */
    run_nth(0xC6F9, obj.step[x], x);
}

void sword_armor_chooses_attack(u8 x)
{
    enum { LIST = 0xC717 };                                  /* eight of them, over and over */
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = rd(LIST + (attacks_done[x] & 7));
    attacks_done[x]++;
}

static void has_attacked(u8 x)
{
    obj.state[x] = BACKS_OFF;
    obj.step[x] = 0;
}

void sword_armor_strikes(u8 x)
{
    enum { STEPS_FORWARD = 7, COMES_DOWN, STANDS = 0x0B };   /* how far on in the animation */

    if (animation_ended(x, 0xC766)) {
        has_attacked(x);
        return;
    }
    if (obj.anim_at[x] < STEPS_FORWARD || obj.anim_at[x] >= STANDS) return;
    if (obj.anim_at[x] == COMES_DOWN) {
        play_sound(SOUND_BLOW);
        play_sound_if_seen(SOUND_SWORD, x);
    }
    goes_at(x, 0xC789, obj.left[x]);
}

void sword_armor_starts_lunge(u8 x)
{
    set_speed_x(x, nth(0xC7A2, obj.left[x]));
    obj.step[x]++;
}

/* It slides forward, slower and slower. */
void sword_armor_lunges(u8 x)
{
    enum { SLIDES = 9, STANDS = 0x0E };                      /* how far on in the animation */
    enum { SLOWS_DOWN = 0xC7A6 };

    if (animation_ended(x, 0xC80C)) {
        has_attacked(x);
        return;
    }
    if (obj.anim_at[x] < SLIDES || obj.anim_at[x] >= STANDS) return;
    if (obj.anim_at[x] == SLIDES && obj.anim_wait[x] == 0x10) play_sound_if_seen(SOUND_LUNGE, x);
    if ((obj.speed_x[x] | obj.speed_x_part[x]) == 0) return;
    arg[4] = FEET;
    if (walks_until_wall(x)) set_speed_x(x, 0);
    else add_speed_x(x, nth(SLOWS_DOWN, obj.left[x]));
}

/* The blade is an object of its own, always in the slot after the armor: a box that goes with the armor's picture. */
void sword_armor_blade_works(u8 x)
{
    enum { FIRST_PICTURE = 0x57, BOXES = 0xC8B5 };
    u8 armor = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place_from(x, armor);
    obj.left[x] = obj.left[armor];
    u16 box = BOXES + (u8)((obj.picture[armor] - FIRST_PICTURE) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* ---- it falls apart ---- */

void sword_armor_falls_apart(u8 x)
{
    enum { PARTS = 6 };
    u8 part;

    if (!animation_ended(x, 0xC86A)) return;
    play_sound(SOUND_FALLS_APART);
    for (int n = 0; n < PARTS && free_slot_from_30(&part, NULL); n++) {
        object_make(ARMOR_PART, x, part);
        obj.left[part] = obj.left[x];
        obj.param[part] = n;
    }
    object_clear(x);
}

/* A piece hangs where it was until it is its turn, then it falls and leaves flames behind it. obj.param: which one. */
void sword_armor_part_works(u8 x)
{
    enum { COLORS = 0x10, PICTURES = 0x74 };
    enum { WAITS = 0xC943, MIDDLES = 0xC9A0 };               /* how long, and where in its picture it is */
    u8 flames;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.palette[x] = COLORS;
        obj.timer[x] = rd(WAITS + obj.param[x]);
        obj.picture[x] = PICTURES + obj.param[x];
        return;
    }
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
        return;
    }
    add_speed_y(x, 0x0010);
    object_moves_y(x);
    if ((game.frame & 7) != obj.param[x] || !free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    obj.left[flames] = obj.left[x];
    u16 middle = MIDDLES + (u8)(obj.param[x] << 1);
    obj.speed_x[flames] = rd(middle);
    obj.speed_y[flames] = rd(middle + 1);
    if (obj.left[flames] != 0) turn_speed_x(flames);
    object_moves(flames);
}
