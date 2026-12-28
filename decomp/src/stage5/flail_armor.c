/* The large armor on the ship's deck with an iron ball on a chain. It keeps its distance, walks up and backs off with
 * the ball swinging from its hand, and every three seconds or so whirls it over its head and throws it at the hero,
 * higher and lower in turn. A hit makes the next throw come sooner. Some of them stand behind the rail.
 *
 * The chain is 15 objects, the last one the ball; each hangs on the one before it. The angle at the hand is remembered
 * for 128 frames, and each link hangs at the angle of a few frames earlier than the one before it: that makes the wave
 * that runs down the chain. */
#include "objects.h"

enum { ARMOR = 0xC1, LINK, ARMOR_PIECE, CHIP = 0x9A, SMALL_FLAMES = 0x9C, EXPLOSION };         /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLICKERS = 0x10 };                                    /* obj.palette */
enum { BEHIND_BACKGROUND = 0x80 };                           /* obj.behind */
enum { ARMOR_SLOT = 0x10, FIRST_LINK, LINKS = 15, BALL = LINKS - 1 };

/* the angles at the hand, the newest first. They are kept in the memory of the code, right behind flail_armor_works */
enum { ANGLES = 0xC7FC, ANGLES_KEPT = 0x80 };

static void all_angles_are(u8 a)
{
    for (int n = 0; n < ANGLES_KEPT; n++) wr(ANGLES + n, a);
}

static void animation_from_start(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* ---- the armor ---- */

enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, FALLS_APART };   /* its states */
enum { DOWNWARD = 0x40 };                                    /* an angle */

#define hand_angle obj.timer                                 /* where the chain hangs without the swinging */
#define swing obj.v1                                         /* how far it is from there */
#define swing_part obj.v2
#define swing_phase obj.v3
#define armor_frames obj.v4                                  /* counts them */
#define goes_right obj.v5
#define throws_in obj.v7                                     /* frames */
#define throws_made obj.weapon
#define chain_does obj.v9
enum { HANGS, WHIRLS, IS_THROWN };

void flail_armor_works(u8 x)
{
    armor_frames[x]++;
    flail_armor_hurries_when_hit(x);
    flail_armor_dies_when_beaten(x);
    flail_armor_acts(x);
    for (int n = ANGLES_KEPT - 1; n > 0; n--) wr(ANGLES + n, rd(ANGLES + n - 1));
    wr(ANGLES, swing[x] + hand_angle[x]);
}

void flail_armor_hurries_when_hit(u8 x)
{
    enum { HIT_BY_WEAPON = 5 };                              /* obj.hit_by, from here on */

    if (obj.hit_by[x] >= HIT_BY_WEAPON) throws_in[x] >>= 1;
}

void flail_armor_dies_when_beaten(u8 x)
{
    if (obj.traits[x] & DEAD) obj.state[x] = FALLS_APART;
}

void flail_armor_acts(u8 x)
{
    /* 0 flail_armor_set_up, 1 flail_armor_waits, 2 flail_armor_comes_closer, 3 flail_armor_backs_off,
     * 4 flail_armor_throws, 5 flail_armor_falls_apart */
    run_nth(0xC8A6, obj.state[x], x);
}

/* obj.param: it stands behind the rail */
void flail_armor_set_up(u8 x)
{
    object_set_up(x, NULL);
    if (obj.param[x] != 0) obj.behind[x] = BEHIND_BACKGROUND;
    throws_in[x] = 0x48;
    hand_angle[x] = DOWNWARD;
    all_angles_are(DOWNWARD);
    for (u8 n = 0; n < LINKS; n++) {
        u8 link = x + 1 + n;
        object_clear(link);
        object_make(LINK, x, link);
        obj.timer[link] = n;
    }
}

/* Until the hero is near, or hits it. */
void flail_armor_waits(u8 x)
{
    animate(x, 0xC91B);
    fall_and_probe(8, x, NULL);
    if (obj.hit_by[x] == 0 && distance_x(x, NULL) >= 0x70) return;
    animation_from_start(x);
    obj.side[x] = 2;
    obj.state[x]++;
}

void flail_armor_comes_closer(u8 x)
{
    flail_armor_walks(x);
    flail_armor_minds_distance(x);
}

static void turns_to_hero(u8 x)
{
    if ((armor_frames[x] & 3) == 0) obj.left[x] = way_to_hero(x) & 1;
}

void flail_armor_minds_distance(u8 x)
{
    flail_armor_swings_ball(x);
    goes_right[x] = obj.left[x];
    turns_to_hero(x);
    if (flail_armor_throws_in_time(x)) return;
    if (distance_x(x, NULL) < 0x50) obj.state[x] = BACKS_OFF;
}

/* Not into a wall. */
void flail_armor_walks(u8 x)
{
    enum { IS_WALL = 2 };                                    /* probes.kind */

    animate(x, 0xC999);
    set_speed_x(x, nth(0xC995, goes_right[x]));
    object_moves_x(x);
    arg[4] = 8;
    probe_level(2, x);
    u8 side = obj.speed_x[x] & 0x80 ? 0 : 2;
    if (!((probes.kind[side] | probes.kind[side + 1]) & IS_WALL)) return;
    turn_speed_x(x);
    object_moves_x(x);
}

/* Back and forth, while the hand comes down again after a throw. */
void flail_armor_swings_ball(u8 x)
{
    tmp[2] = DOWNWARD;
    tmp[0] = 8;
    tmp[1] = hand_angle[x];
    hand_angle[x] = turn_angle_towards();
    SET16(tmp[0], 0x0200);
    cosine_times(swing_phase[x]);
    add_pair(&swing[x], &swing_part[x], PTR(arg[4]));
    swing_phase[x] += 4;
    if (swing_phase[x] >= 4) return;
    swing[x] = 0;                                            /* once around: whatever has added up is gone */
    swing_part[x] = 0;
    obj.v6[x] = 0x80;
}

bool flail_armor_throws_in_time(u8 x)
{
    if (throws_in[x] != 0) {
        throws_in[x]--;
        return false;
    }
    obj.v10[x] = 0;
    throws_in[x] = 0xC0;
    obj.state[x] = THROWS;
    obj.step[x] = 0;
    return true;
}

void flail_armor_backs_off(u8 x)
{
    flail_armor_walks(x);
    flail_armor_swings_ball(x);
    goes_right[x] = obj.left[x] ^ 1;
    turns_to_hero(x);
    if (flail_armor_throws_in_time(x)) return;
    if (distance_x(x, NULL) >= 0x60) obj.state[x] = COMES_CLOSER;
}

void flail_armor_throws(u8 x)
{
    /* 0 flail_armor_raises_arm, 1 flail_armor_whirls_ball, 2 flail_armor_recovers */
    run_nth(0xCA48, obj.step[x], x);
}

void flail_armor_raises_arm(u8 x)
{
    animation_from_start(x);
    obj.v10[x] = 0;
    obj.step[x]++;
    throws_made[x]++;
    chain_does[x] = WHIRLS;
}

/* Then the whole chain points at the hero at once. */
void flail_armor_whirls_ball(u8 x)
{
    enum { TURNS = 0xCAD5, AIMS_AT = 0xCAD7 };               /* by the way it faces; from the hero, up and down */

    hand_angle[x] += rd(TURNS + obj.left[x]);
    if (!animation_ended(x, 0xCABC)) return;
    play_sound(0x1A);
    SET16(tmp[8], 0);
    SET16(tmp[0xA], nth(AIMS_AT, throws_made[x] & 1));
    u8 aim = angle_to_hero_offset(x + 1) & 0xF8;
    hand_angle[x] = aim;
    all_angles_are(aim);
    chain_does[x] = IS_THROWN;
    obj.step[x]++;
}

void flail_armor_recovers(u8 x)
{
    enum { LOWERS_ARM = 0x0B };                              /* where the animation is then */

    if (obj.anim_at[x] >= LOWERS_ARM) {
        chain_does[x] = HANGS;
        flail_armor_swings_ball(x);
    }
    if (!animation_ended(x, 0xCB01)) return;
    chain_does[x] = HANGS;
    obj.state[x] = COMES_CLOSER;
    obj.step[x] = 0;
}

/* ---- the chain: obj.timer says which link it is, 14 is the ball ---- */

#define link_number obj.timer
#define link_angle obj.v1
#define link_length obj.v5
#define ball_has_landed obj.v6

/* Without the armor it burns. */
void flail_link_works(u8 x)
{
    if (obj.kind[ARMOR_SLOT] != ARMOR) {
        obj.kind[x] = SMALL_FLAMES;
        obj.state[x] = 0;
        return;
    }
    /* 0 flail_link_set_up, 1 flail_link_hangs, 2 flail_link_whirls, 3 flail_link_flies_out */
    run_nth(0xCBA7, obj.state[x], x);
}

/* Only the ball hits. */
void flail_link_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.behind[x] = obj.behind[ARMOR_SLOT];
    if (link_number[x] != BALL) {
        obj.side[x] = 0;
        obj.palette[x] = FLICKERS;
    }
    obj.picture[x] = rd(0xCBD6 + link_number[x]);
    link_length[x] = 5;
}

/* On from the link before it, at its angle; `flat`: as seen when it whirls over the head, half as high as wide. */
static void link_goes_on(u8 x, bool flat)
{
    tmp[0] = 0;
    tmp[1] = link_length[x];
    set_speed_by_angle(link_angle[x], x);
    if (flat) set_speed_y(x, (s16)(obj.speed_y[x] << 8 | obj.speed_y_part[x]) >> 1);
    object_moves(x);
}

static u8 angle_for_link(u8 x)
{
    enum { FRAMES_BEFORE = 0xCC1B };                         /* for each link */
    return rd(ANGLES + rd(FRAMES_BEFORE + link_number[x]));
}

void flail_link_hangs(u8 x)
{
    flail_link_follows(x);
    link_angle[x] = angle_for_link(x);
    link_goes_on(x, false);
    if (chain_does[ARMOR_SLOT] != HANGS) obj.state[x]++;
}

/* To the place of the one before it, the first to the armor's hand, which depends on its picture. */
void flail_link_follows(u8 x)
{
    enum { HANDS = 0xCC5C };                                 /* across and down from the armor's middle */

    obj.side[x] = obj.side[ARMOR_SLOT];
    copy_place_from(x, x - 1);
    if (link_number[x] != 0) return;
    u16 hand = HANDS + (u8)(obj.picture[ARMOR_SLOT] - 1 << 1);
    obj.speed_x[x] = rd(hand);
    obj.speed_y[x] = rd(hand + 1);
    if (obj.left[ARMOR_SLOT] != 0) turn_speed_x(x);
    object_moves(x);
}

void flail_link_whirls(u8 x)
{
    flail_link_follows(x);
    if (chain_does[ARMOR_SLOT] == WHIRLS) {
        link_angle[x] = angle_for_link(x);
    } else {
        ball_has_landed[x] = 0;
        obj.state[x]++;
    }
    link_goes_on(x, true);
}

/* Each link goes on around until it points where the armor has aimed: the chain stretches out. */
void flail_link_flies_out(u8 x)
{
    enum { TURNS = 0xCD51, ANY_SURFACE = 3 };                /* by the way the armor faces; arg[3] */

    flail_link_follows(x);
    if ((link_angle[x] & 0xF8) != hand_angle[ARMOR_SLOT]) {
        link_angle[x] += rd(TURNS + obj.left[ARMOR_SLOT]);
    } else if (link_number[x] == BALL && ball_has_landed[x] == 0) {
        ball_has_landed[x]++;
        arg[4] = 0;
        probe_level(3, x);
        if (arg[3] & ANY_SURFACE) {
            play_sound(0x19);
            flail_ball_strikes_level(x);
        }
    }
    link_goes_on(x, false);
    if (chain_does[ARMOR_SLOT] == HANGS) obj.state[x] -= 2;
}

/* Six chips fly out of the floor or wall. */
void flail_ball_strikes_level(u8 x)
{
    enum { CHIPS = 6 };
    u8 chip;

    for (u8 n = 0; n < CHIPS; n++) {
        game.other = n;
        if (!free_slot_from_30(&chip, NULL)) return;
        obj.timer[chip] = 1;
        object_make(CHIP, x, chip);
        obj.behind[chip] = BEHIND_BACKGROUND;
        obj.v1[chip] = n;
    }
}

/* ---- its end: eight pieces of the armor, in the slots of the chain ---- */

enum { PIECES = 8 };

void flail_armor_falls_apart(u8 x)
{
    for (u8 piece = FIRST_LINK; piece < FIRST_LINK + PIECES; piece++) {
        object_clear(piece);
        object_make(ARMOR_PIECE, x, piece);
        obj.behind[piece] = obj.behind[x];
    }
    object_clear(x);
}

void flail_armor_piece_works(u8 x)
{
    enum { PLACES = 0xCC82, SPEEDS = 0xCDCB };               /* two bytes and two words for each: across and down */
    enum { ARMORS_SHEET = 7, FIRST_PICTURE = 0x14 };

    if (obj.state[x] != 0) {
        flail_armor_piece_burns(x);
        gravity_to_limit(x);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.sheet[x] = ARMORS_SHEET;
    obj.palette[x] = FLICKERS;
    u8 n = x - FIRST_LINK;
    obj.picture[x] = n + FIRST_PICTURE;
    obj.speed_x[x] = rd(PLACES + (u8)(n << 1));
    obj.speed_y[x] = rd(PLACES + 1 + (u8)(n << 1));
    object_moves(x);
    set_speed_x(x, rd16(SPEEDS + (u8)(n << 2)));
    set_speed_y(x, rd16(SPEEDS + 2 + (u8)(n << 2)));
}

/* Each in its turn. */
void flail_armor_piece_burns(u8 x)
{
    u8 explosion;

    if ((u8)(x - FIRST_LINK) != (game.frame & 7) || !free_slot_from_30(&explosion, NULL)) return;
    play_sound(0x18);
    object_make(EXPLOSION, x, explosion);
    obj.behind[explosion] = obj.behind[x];
}
