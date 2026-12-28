/* The mummy, the third boss in Stage 6's last hall (stage6.h). A bandage comes down from the ceiling into the floor, and the
 * mummy winds itself up from it. It walks up to the hero and backs off, and attacks in three ways: it lashes out with its
 * bandages; it calls three stone slabs up through the floor, which hang there for a moment and then fly at the hero, who can
 * ride on them; and it sends sixteen bandages along the floor. A hit sets its head on blue fire for a moment, and has it
 * attack sooner. Beaten it falls apart and leaves food. */
#include "stage6.h"

enum { MUMMY = 0x31, MUMMY_LASH, MUMMY_COMING, STONE_SLAB, BANDAGE, MUMMY_FLAME, FOOD = 0x8B };      /* kinds */
enum { COMES_NEARER = 2, BACKS_OFF, ATTACKS, FALLS_APART };  /* its states */
enum { LASH_SLOT = 0x11, COMING_SLOT = 0x12, FOOD_SLOT = 0x30 };
enum { BANDAGES = 0x20, BANDAGES_END = 0x30, SLABS = 0x48, SLABS_END = 0x4B };       /* slots, too */
enum { MUMMY_FEELS = 6, FLOOR_FRONT = 0xBF };

#define mummy_clock obj.timer                                /* counts all frames */
#define walks_right obj.v1
#define attacks_in obj.v2                                    /* so many frames */
#define next_attack obj.v4
#define burns_for obj.v5                                     /* frames */

void mummy_works(u8 x)
{
    mummy_clock[x]++;
    mummy_burns_when_hit(x);
    mummy_meets_its_end(x);
    /* 0 mummy_set_up, 1 mummy_takes_shape, 2 mummy_comes_nearer, 3 mummy_backs_off, 4 mummy_attacks, 5 mummy_falls_apart */
    run_nth(0xC373, obj.state[x], x);
}

void mummy_burns_when_hit(u8 x)
{
    u8 flame;

    if (burns_for[x] == 0) {
        if (obj.state[x] >= FALLS_APART || obj.hit_by[x] < HIT_BY_WEAPON) return;
        burns_for[x] = 8;
        attacks_in[x] >>= 1;
        return;
    }
    burns_for[x]--;
    if ((mummy_clock[x] & 3) == 0 && free_slot_from_30(&flame, NULL)) object_make(MUMMY_FLAME, x, flame);
}

void mummy_meets_its_end(u8 x)
{
    if (obj.state[x] >= FALLS_APART || !(obj.traits[x] & DEAD)) return;
    object_clear(LASH_SLOT);
    floor_hides_nothing();
    obj.side[x] = 0;
    stands_still(x);
    animation_starts(x);
    changes_to(x, FALLS_APART);
}

void mummy_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.y[x] = 0xA4;
    make_in(LASH_SLOT, MUMMY_LASH, x);
    make_in(COMING_SLOT, MUMMY_COMING, x);
    tiles_put(0x83, 5);
    colors_animate(0x8F, 4);
    attacks_in[x] = 0x30;
}

/* When the bandage from above has come far enough. */
void mummy_takes_shape(u8 x)
{
    if (obj.step[x] == 0) {
        if (obj.y_page[COMING_SLOT] != 0 || obj.y[COMING_SLOT] < 0x50) return;
        play_sound(0x7B);
        obj.step[x]++;
        return;
    }
    if (!animation_ended(x, 0xC445)) return;
    obj.side[x] = 2;
    obj.state[x]++;
}

/* ---- to and fro before the hero ---- */

void mummy_comes_nearer(u8 x)
{
    mummy_walks(x);
    walks_right[x] = obj.left[x];
    if ((mummy_clock[x] & 3) == 0) {
        turns_to_hero(x);
        if (distance_x(x, NULL) < 0x60) {
            obj.state[x] = BACKS_OFF;
            return;
        }
    }
    mummy_may_attack(x);
}

/* A step whenever the picture changes: nearer and back have an animation each. */
void mummy_walks(u8 x)
{
    if (!animate(x, nth(0xC4D6, obj.state[x] - COMES_NEARER))) return;
    set_speed_x(x, nth(0xC4D2, walks_right[x]));
    moves_to_wall(x, MUMMY_FEELS);
}

void mummy_backs_off(u8 x)
{
    mummy_walks(x);
    walks_right[x] = obj.left[x] ^ 1;
    if ((mummy_clock[x] & 3) == 0) {
        turns_to_hero(x);
        if (distance_x(x, NULL) >= 0x70) {
            obj.state[x] = COMES_NEARER;
            return;
        }
    }
    mummy_may_attack(x);
}

void mummy_may_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    attacks_in[x] = 0x70;
    changes_to(x, ATTACKS);
}

/* ---- its attacks ---- */

void mummy_attacks(u8 x)
{
    /* 0 mummy_chooses; 1 next_step, 2 mummy_lashes_out; 3 mummy_opens_floor, 4 mummy_calls_slabs; 5 mummy_sends_bandages */
    run_nth(0xC546, obj.step[x], x);
}

/* From a list of eight: the step the attack starts with. */
void mummy_chooses(u8 x)
{
    turns_to_hero(x);
    animation_starts(x);
    obj.step[x] = rd(0xC570 + (next_attack[x] & 7));
    next_attack[x]++;
}

void mummy_lashes_out(u8 x)
{
    enum { LASHES = 0x48 };                                  /* a picture */
    bool ended;

    bool changes = animate_and_tell(x, 0xC5A1, &ended);
    if (ended) changes_to(x, BACKS_OFF);
    else if (changes && obj.picture[x] == LASHES) play_sound(0x79);
}

/* What is below its edge is out of sight now: there the slabs come from. */
void mummy_opens_floor(u8 x)
{
    floor_hides_from(FLOOR_FRONT);
    obj.step[x]++;
}

void mummy_calls_slabs(u8 x)
{
    bool ended;

    bool changes = animate_and_tell(x, 0xC5F4, &ended);
    if (ended) {
        floor_hides_nothing();
        changes_to(x, COMES_NEARER);
        return;
    }
    if (!changes || obj.anim_at[x] != 3) return;
    for (u8 slab = SLABS; slab < SLABS_END; slab++) {
        make_in(slab, STONE_SLAB, x);
        obj.param[slab] = slab - SLABS;
        obj.timer[slab] = obj.left[x];
    }
}

void mummy_sends_bandages(u8 x)
{
    bool ended;

    bool changes = animate_and_tell(x, 0xC63E, &ended);
    if (ended) {
        changes_to(x, COMES_NEARER);
        return;
    }
    if (!changes || obj.anim_at[x] != 4) return;
    for (u8 bandage = BANDAGES; bandage < BANDAGES_END; bandage++) {
        make_in(bandage, BANDAGE, x);
        obj.param[bandage] = bandage - BANDAGES;
        obj.v5[bandage] = obj.left[BOSS];
    }
}

void mummy_falls_apart(u8 x)
{
    if (!animation_ended(x, 0xC68A)) return;
    make_in(FOOD_SLOT, FOOD, x);
    obj.speed_y[FOOD_SLOT] = -4;
    object_clear(x);
}

/* ---- what else belongs to it ---- */

/* The bandages it lashes out with are in its own pictures; this invisible object is what they hit with. */
void mummy_lash_works(u8 x)
{
    enum { FIRST = 0x43, END = 0x49, BOXES = 0xC6E1 };       /* the mummy's pictures, and a box for each */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    u8 picture = obj.picture[BOSS];
    if (picture < FIRST || picture >= END) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u16 box = BOXES + (picture - FIRST) * 4;
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    copy_place(BOSS, x);
    obj.left[x] = obj.left[BOSS];
}

/* The long bandage it comes from: straight down, from above the screen and into the floor. */
void mummy_coming_works(u8 x)
{
    enum { BELOW_SCREEN = 2 };                               /* a whole screen further, as it is so long */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = 4;
        object_moves_x(x);
        set_y(x, -0x00A0);
        set_speed_y(x, 0x0300);
        floor_hides_from(FLOOR_FRONT);
        return;
    }
    animate(x, 0xC743);
    object_moves_y(x);
    if (obj.y_page[x] != BELOW_SCREEN) return;
    floor_hides_nothing();
    object_clear(x);
}

/* A blue flame above its head. */
void mummy_flame_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_y[x] = chance(16) - 0x1C;
        object_moves_y(x);
        set_speed_y(x, -0x0180);
        return;
    }
    obj.palette[x] = 0x8C;
    object_moves_y(x);
    if (animation_ended(x, 0xCA1F)) object_clear(x);
}

/* ---- a stone slab ---- */

#define slab_waits obj.v1                                    /* frames */
#define slab_ridden obj.v2                                   /* the hero is on it, or was so in the last three frames */

void stone_slab_works(u8 x)
{
    stone_slab_carries_hero(x);
    /* 0 stone_slab_set_up (objects/places.c), 1 stone_slab_comes_up, 2 stone_slab_hangs, 3 stone_slab_flies */
    run_nth(0xC761, obj.state[x], x);
}

/* On top of it the hero rides along, and the ledges on the walls let them through. Beside it they are pushed; at a wall that
 * hurts. */
void stone_slab_carries_hero(u8 x)
{
    enum { HALF_WIDTH = 0x17, ITS_TOP = 0x24, FLIES = 3, AT_WALL = 2 };
    tmp[8] = HALF_WIDTH;
    tmp[9] = ITS_TOP;
    if (hero_lands_on(x)) {
        game.hero_flags |= CARRIED_ACROSS | CARRIED_DOWN;
        game.carried_x_part = obj.speed_x_part[x];
        game.carried_x = obj.speed_x[x];
        slab_ridden[x] = 3;
        for (u8 tile = LEDGE_TILES; tile < LEDGE_TILES_END; tile++) wr(TILE_SHAPES + tile, 0);
        return;
    }
    if (slab_ridden[x] != 0) {
        slab_ridden[x]--;
        return;
    }
    if (obj.hit_by[x] == 0) return;
    game.hero_flags |= CARRIED_ACROSS;
    int slabs = obj.speed_x[x] << 8 | obj.speed_x_part[x], heros = obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO];
    set_pair(&game.carried_x, &game.carried_x_part, slabs - heros);
    if (obj.state[x] < FLIES) return;
    arg[4] = 8;
    probe_level(WALLS, x);
    if (arg[3] & AT_WALL) obj.harm[x] = 2;
}

void stone_slab_comes_up(u8 x)
{
    object_moves_y(x);
    if (slab_waits[x] == 0x0C) play_sound(0x46);
    if (--slab_waits[x] != 0) return;
    set_speed_y(x, 0);
    slab_waits[x] = 0x20;
    obj.state[x]++;
}

/* Then they fly off, the way the mummy looked when it called them. */
void stone_slab_hangs(u8 x)
{
    if (--slab_waits[x] != 0) return;
    obj.state[x]++;
    set_speed_x(x, nth(0xC86E, obj.param[x]));
    if (obj.timer[x] != 0) turn_speed_x(x);
}

void stone_slab_flies(u8 x)
{
    object_moves_x(x);
}

/* ---- a bandage: out of the mummy, level along the floor, and then straight up or down to where the hero is ---- */

#define bandage_number obj.param
#define bandage_angle obj.timer
#define bandage_waits obj.v1                                 /* frames */
#define bandage_speed obj.v2
#define bandage_speed_part obj.v3
#define bandage_turns_to obj.v4
#define bandage_goes_right obj.v5                            /* the way the mummy faced */
enum { UP_AND_DOWN = 0xC8F0 };                               /* a table of these two angles */

void bandage_works(u8 x)
{
    animate(x, nth(0xC9B9, (bandage_angle[x] & 0x70) >> 5));
    /* 0 bandage_set_up, 1 bandage_flies_out, 2 bandage_flies_along, 3 bandage_turns_to_hero, 4 bandage_flies_off */
    run_nth(0xC8A3, obj.state[x], x);
}

/* Each has its angle, its speed and its time; the angles are counted from straight up or down. */
void bandage_set_up(u8 x)
{
    enum { TIMES = 0xC912, ANGLES = 0xC8E0, SPEEDS = 0xC8F2 };
    object_set_up(x, NULL);
    obj.speed_y[x] = -0x10;
    object_moves_y(x);
    u8 n = bandage_number[x];
    bandage_waits[x] = rd(TIMES + n);
    bandage_angle[x] = rd(ANGLES + n) + rd(UP_AND_DOWN + bandage_goes_right[x]);
    set_pair(&bandage_speed[x], &bandage_speed_part[x], nth(SPEEDS, n));
}

void bandage_flies_out(u8 x)
{
    tmp[0] = bandage_speed_part[x];
    bandage_turns_level(x);
}

/* takes tmp[0]: the speed's low byte */
void bandage_turns_level(u8 x)
{
    enum { TO_THE_RIGHT = 0, TO_THE_LEFT = 0x80 };
    tmp[1] = bandage_speed[x];
    set_speed_by_angle(bandage_angle[x], x);
    object_moves(x);
    u8 level = bandage_goes_right[x] & 1 ? TO_THE_RIGHT : TO_THE_LEFT;
    bandage_angle[x] = turned(bandage_angle[x], level, 1);
    if (bandage_angle[x] == level) obj.state[x]++;
}

void bandage_flies_along(u8 x)
{
    object_moves_x(x);
    if (--bandage_waits[x] != 0) return;
    bool below = way_to_hero(x) >> 1 & 1;
    bandage_turns_to[x] = rd(UP_AND_DOWN + below);
    obj.state[x]++;
}

void bandage_turns_to_hero(u8 x)
{
    set_speed_at(x, bandage_angle[x], bandage_speed[x] << 8 | bandage_speed_part[x]);
    object_moves(x);
    bandage_angle[x] = turned(bandage_angle[x], bandage_turns_to[x], 2);
    if (bandage_angle[x] == bandage_turns_to[x]) obj.state[x]++;
}

/* Until it is out of the screen; from below it may still come up. */
void bandage_flies_off(u8 x)
{
    object_moves_y(x);
    s8 page = obj.y_page[x];
    if (page < 0 || (page > 0 && (s8)obj.speed_y[x] >= 0)) object_clear(x);
}
