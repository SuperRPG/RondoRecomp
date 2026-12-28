/* The skeletons of stage 7: the one on the stairs and ledges between the wheels, which throws bones, and the big one
 * with claws further up, which crawls on all fours until it is hit or stands there from the start. */
#include "objects.h"

/* kinds */
enum { SKELETON_BONE = 0x36, SKELETON_PART, HEAD = 0x48, SPAT_BONE, CRAWLER_PART = 0x51, SMALL_FLAMES = 0x9B };
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLOOR = 1, WALLS = 2, STAND_ON_IT = 8, KEEP_OUT = 0x20, AT_WALL = 2 };      /* objects/probing.c */

static void starts(u8 x, u8 state)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
}

/* ---- the skeleton that throws bones ---- */

/* It keeps its distance, comes and goes, and leaps where the floor ends or a wall is in the way. */

#define throws_in obj.timer                                  /* frames */
#define goes_right obj.v1                                    /* it may walk backward */
#define has_thrown obj.v2                                    /* how often */
enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, LEAPS };         /* its states */
enum { STEPS = 0xB81A, ANIMATIONS = 0xB831 };                /* tables: how far a step goes; animations by number */
enum { THROWING = 2 };                                       /* one of those */
enum { FEET = 4 };                                           /* its places for probe_level */

void skeleton_s7_works(u8 x)
{
    skeleton_dies(x);
    /* 0 skeleton_s7_set_up, 1 falls_then_next_state, 2 skeleton_s7_comes_closer, 3 skeleton_s7_backs_off,
       4 skeleton_s7_throws, 5 skeleton_leaps, 6 skeleton_s7_falls_apart */
    run_nth(0xB7B8, obj.state[x], x);
}

void skeleton_s7_set_up(u8 x)
{
    object_set_up(x, NULL);
    throws_in[x] = 0x50;
    goes_right[x] = 0;
    has_thrown[x] = 0;
}

void skeleton_s7_comes_closer(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = way_to_hero(x) & 1;
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    skeleton_s7_minds_edge(x);
}

void skeleton_s7_backs_off(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = (way_to_hero(x) & 1) ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    skeleton_s7_minds_edge(x);
}

void skeleton_s7_minds_edge(u8 x)
{
    arg[4] = FEET;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (probes.kind[0] & probes.kind[1] & probes.kind[2] & 1) {
        arg[4] = FEET;
        probe_level(WALLS | KEEP_OUT, x);
        if (!(arg[3] & AT_WALL)) {
            if (--throws_in[x] == 0) starts(x, THROWS);
            return;
        }
    }
    obj.step[x] = 0;
    starts(x, LEAPS);
}

void skeleton_s7_throws(u8 x)
{
    enum { ARM_IS_BACK = 0x21 };                             /* a picture */
    bool ended;

    if (obj.y_page[x] == 0) {
        bool changes = faces_hero_and_animates(x, THROWING, ANIMATIONS, &ended);
        if (!ended) {
            if (changes && obj.picture[x] == ARM_IS_BACK) skeleton_s7_makes_bone(x);
            return;
        }
    }
    starts(x, BACKS_OFF);
    has_thrown[x]++;
    throws_in[x] = rd(0xB930 + (has_thrown[x] & 3));
}

void skeleton_s7_makes_bone(u8 x)
{
    u8 bone;
    if (free_slot_from_30(&bone, NULL)) object_make(SKELETON_BONE, x, bone);
}

void skeleton_s7_falls_apart(u8 x)
{
    enum { PARTS = 6, RECORDS = 0xB9E9 };                    /* which picture, how long it lasts, and its speeds */
    u8 part;

    for (u8 n = 0; n < PARTS; n++) {
        game.other = n;
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(SKELETON_PART, x, part);
        obj.left[part] = obj.left[x];
        game.self = x;
        u16 record = RECORDS + (n << 3);
        obj.timer[part] = rd(record);
        obj.v1[part] = rd(record + 1);
        set_speed_x(part, rd16_high_first(record + 2));
        set_speed_y(part, rd16_high_first(record + 4));
    }
    object_clear(x);
}

/* The bone, in a high arc: the farther the hero, the faster. */
void skeleton_s7_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xB867);
        add_speed_y(x, 0x0024);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -16;                                    /* from over its head */
    object_moves_y(x);
    set_speed_x(x, nth(0xBA54, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0480);
    if (way_to_hero(x) & 1) turn_speed_x(x);
}

/* ---- the crawling skeleton ---- */

/* On all fours it only goes to and fro. Upright it is as tall as the hero, keeps its distance, and attacks in two ways
 * in turn: its neck shoots out and lashes with the skull, or it spits a stream of bones. */


/* obj.param: how much life it has (which entry of a table, bits 4 up), and */
enum { STANDS = 1, GETS_UP_WHEN_HIT = 2 };
#define attacks_in obj.timer                                 /* frames */
#define walks_right obj.v1                                   /* it may walk backward */
#define attacks_done obj.v3
#define crawler_ticks obj.v4                                 /* counts its frames */
#define bones_spat obj.v5
#define turns_in obj.v6                                      /* frames until it may turn at the screen's edge again */
#define is_upright obj.v7
enum { WALKS_CLOSER = 4, WALKS_AWAY, ATTACKS, FALLS_APART }; /* its states */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */

void crawling_skeleton_works(u8 x)
{
    crawler_ticks[x]++;
    crawling_skeleton_dies_when_beaten(x);
    crawling_skeleton_box_by_picture(x);
    /* 0 crawling_skeleton_set_up, 1 next_state_when_seen, 2 crawling_skeleton_crawls, 3 crawling_skeleton_gets_up,
       4 crawling_skeleton_comes_closer, 5 crawling_skeleton_backs_off, 6 crawling_skeleton_attacks,
       7 crawling_skeleton_falls_apart */
    run_nth(0xBADF, obj.state[x], x);
}

void crawling_skeleton_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= FALLS_APART) return;
    play_sound_if_seen(rd(0xBB18 + is_upright[x]), x);
    obj.side[x] = 0;
    starts(x, FALLS_APART);
    obj.step[x] = 0;
}

void crawling_skeleton_box_by_picture(u8 x)
{
    enum { ON_ALL_FOURS = 7, LASHES = 0x0E };                /* pictures from here on */
    bool low = obj.picture[x] >= ON_ALL_FOURS && obj.picture[x] < LASHES;

    obj.box_x[x] = low ? -15 : 0;
    obj.box_y[x] = low ? 0x0D : 0;
    obj.box_w[x] = low ? 0x10 : 0x0C;
    obj.box_h[x] = low ? 0x0B : 0x16;
}

void crawling_skeleton_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 head = x + 1;
    object_clear(head);
    object_make(HEAD, x, head);
    obj.left[x] = way_to_hero(x) & 1;
    attacks_in[x] = 0x50;
    obj.life[x] = rd(0xBB8B + (obj.param[x] >> 4));
    if (!(obj.param[x] & STANDS)) return;
    is_upright[x] = 1;
    obj.picture[x] = 1;
    obj.state[x] = WALKS_CLOSER;
}

/* It turns at a wall, where the floor ends, and when it has left the screen. */
void crawling_skeleton_crawls(u8 x)
{
    if (obj.hit_by[x] >= HIT_BY_WEAPON && obj.param[x] & GETS_UP_WHEN_HIT) {
        is_upright[x] = 1;
        starts(x, obj.state[x] + 1);
        return;
    }
    animate(x, 0xBBEF);
    obj.speed_x[x] = rd(0xBBFE + obj.left[x]);
    arg[4] = 8;
    if (!walks_until_wall(x)) {
        if (turns_in[x] != 0) {
            turns_in[x]--;
            return;
        }
        if (SEEN_PAGE(x) == 0) return;
    }
    obj.left[x] ^= 1;
    turns_in[x] = 0x10;
}

void crawling_skeleton_gets_up(u8 x)
{
    if (animation_ended(x, 0xBC11)) obj.state[x]++;
}

/* ---- upright ---- */

void crawling_skeleton_comes_closer(u8 x)
{
    crawling_skeleton_walks(x);
    walks_right[x] = obj.left[x] = way_to_hero(x) & 1;
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = WALKS_AWAY;
    crawling_skeleton_waits_to_attack(x);
}

void crawling_skeleton_backs_off(u8 x)
{
    crawling_skeleton_walks(x);
    obj.left[x] = way_to_hero(x) & 1;
    walks_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = WALKS_CLOSER;
    crawling_skeleton_waits_to_attack(x);
}

/* A step with each new picture. */
void crawling_skeleton_walks(u8 x)
{
    if (!animate(x, nth(0xBC61, obj.state[x] - WALKS_CLOSER))) return;
    obj.speed_x[x] = rd(0xBC5F + walks_right[x]);
    arg[4] = 0x0A;
    walks_until_wall(x);
}

void crawling_skeleton_waits_to_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
}

void crawling_skeleton_attacks(u8 x)
{
    /* 0 crawling_skeleton_chooses_attack, 1 crawling_skeleton_lashes, 2 crawling_skeleton_spits_bones */
    run_nth(0xBCC2, obj.step[x], x);
}

void crawling_skeleton_chooses_attack(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = (attacks_done[x] & 1) + 1;
    attacks_done[x]++;
}

static void has_attacked(u8 x, u8 next_state, u8 frames)
{
    attacks_in[x] = frames;
    obj.state[x] = next_state;
    obj.step[x] = 0;
}

void crawling_skeleton_lashes(u8 x)
{
    enum { SOUND_LASH = 0x1A };
    if (obj.anim_at[x] == 9 && obj.anim_wait[x] == 3) play_sound_if_seen(SOUND_LASH, x);
    if (animation_ended(x, 0xBD09)) has_attacked(x, WALKS_CLOSER, 0x40);
}

void crawling_skeleton_spits_bones(u8 x)
{
    enum { SOUND_SPITS = 0x11 };
    u8 bone;

    if (animation_ended(x, 0xBD9E)) {
        has_attacked(x, WALKS_AWAY, 0x20);
        return;
    }
    if ((crawler_ticks[x] & 3) != 0 || !free_slot_from_30(&bone, NULL)) return;
    play_sound(SOUND_SPITS);
    object_make(SPAT_BONE, x, bone);
    obj.timer[bone] = bones_spat[x]++ & 7;
    obj.left[bone] = obj.left[x];
}

/* The skull at the end of its neck, always in the slot after it: a box that only hurts as long as it lashes. */
void crawling_skeleton_head_works(u8 x)
{
    enum { LASHES = 0x10, LASHES_END = 0x17, AN_ENEMY = 2 };
    u8 body = x - 1, picture = obj.picture[body];

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (picture < LASHES || picture >= LASHES_END) {
        obj.side[x] = 0;
        return;
    }
    obj.side[x] = AN_ENEMY;
    copy_place_from(x, body);
    obj.left[x] = obj.left[body];
    u16 place = 0xBF6F + (picture - LASHES) * 2;
    obj.box_x[x] = rd(place);
    obj.box_y[x] = rd(place + 1);
}

void spat_bone_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xBE5D);
        add_speed_y(x, 0x001A);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xBE2C + obj.left[x]);               /* from its mouth */
    obj.speed_y[x] = -16;
    object_moves(x);
    random_next(NULL);
    set_speed_x(x, nth(0xBE2E, game.random & 7));
    obj.speed_y[x] = -5;
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* ---- the crawling skeleton falls to pieces: others when it is upright than on all fours ---- */

void crawling_skeleton_falls_apart(u8 x)
{
    u8 part;

    object_clear(x + 1);
    SET16(tmp[0], nth(0xBDEE, is_upright[x]));               /* the first of its pieces, and where they end */
    do {
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(CRAWLER_PART, x, part);
        obj.left[part] = obj.left[x];
        obj.param[part] = tmp[0]++;
    } while (tmp[0] < tmp[1]);
    object_clear(x);
}

/* A piece flies off and leaves flames behind it. obj.param: which one. */
void crawling_skeleton_part_works(u8 x)
{
    enum { SHEET = 8, COLORS = 0x10, PICTURES = 0x28 };
    enum { SPEEDS = 0xBEB0, MIDDLES = 0xBF20 };              /* where in its picture it is */
    u8 flames;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = SHEET;
        obj.palette[x] = COLORS;
        obj.picture[x] = PICTURES + obj.param[x];
        u16 speed = SPEEDS + (u8)(obj.param[x] << 2);
        set_speed_x(x, rd16(speed));
        set_speed_y(x, rd16(speed + 2));
        if (obj.left[x] != 0) turn_speed_x(x);
        return;
    }
    add_speed_y(x, 0x0020);
    object_moves(x);
    random_next(NULL);
    if ((game.random & 7) != 0 || !free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    obj.left[flames] = obj.left[x];
    u16 middle = MIDDLES + (u8)(obj.param[x] << 1);
    obj.speed_x[flames] = rd(middle);
    obj.speed_y[flames] = rd(middle + 1);
    if (obj.left[flames] != 0) turn_speed_x(flames);
    object_moves(flames);
}
