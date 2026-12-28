/* The creature, the fourth boss in Stage 6's last hall (stage6.h): Frankenstein's, in a purple jacket. It drops in, walks up to
 * the hero and backs off again, and has three ways to attack: it comes up and strikes with its fist, which throws the hero into
 * the air; it jumps, and when it lands the hall shakes and rocks come down from the ceiling; and it throws a bolt of lightning
 * at the floor before the hero, which splinters. Beaten it breaks down and dissolves, the lower part first. */
#include "stage6.h"

enum { CEILING_ROCK = 0x39, CREATURE_BOLT, CREATURE_FIST };  /* kinds */
enum { COMES_NEARER = 2, BACKS_OFF, ATTACKS, DIES };         /* its states */
enum { FIST_SLOT = 0x11, BOLT_SLOT = 0x13 };
enum { ON_ITS_FEET = 0x93, CREATURE_FEELS = 0x0A };
enum { FIST_OUT = 0x74, FIST_BACK = 0x77 };                  /* its pictures with the fist out: from here to there */

#define creature_clock obj.timer                             /* counts all frames */
#define walks_right obj.v1
#define attacks_in obj.v2                                    /* so many frames */
#define creature_waits obj.v3                                /* frames, for this and that */
#define next_attack obj.v4
#define next_rock obj.v6                                     /* where the next one comes down */
#define next_rock_in obj.v7                                  /* so many frames */
#define dot_to_go obj.v8                                     /* as it dissolves */
#define fist_holds_hero obj.timer

static void picture_stands_still(void)
{
    layers.shake_y_high = 0;
    layers.shake_y = 0;
}

void creature_works(u8 x)
{
    creature_clock[x]++;
    creature_gets_angry(x);
    creature_meets_its_end(x);
    /* 0 creature_set_up, 1 creature_drops_in, 2 creature_comes_nearer, 3 creature_backs_off, 4 creature_attacks,
       5 creature_dies */
    run_nth(0xCA67, obj.state[x], x);
}

/* Whoever strikes it gets the next attack sooner. */
void creature_gets_angry(u8 x)
{
    if (obj.state[x] < DIES && obj.hit_by[x] >= HIT_BY_WEAPON) attacks_in[x] >>= 1;
}

void creature_meets_its_end(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    object_clear(FIST_SLOT);
    obj.side[x] = 0;
    stands_still(x);
    animation_starts(x);
    picture_stands_still();
    changes_to(x, DIES);
}

void creature_set_up(u8 x)
{
    object_set_up(x, NULL);
    make_in(FIST_SLOT, CREATURE_FIST, x);
    tiles_put(0x84, 5);
    colors_animate(0x8F, 4);
    attacks_in[x] = 0xB0;
}

/* Slowly: it moves in one frame of four. */
void creature_drops_in(u8 x)
{
    if ((creature_clock[x] & 3) != 0) return;
    if (!creature_falls_to_floor(x)) return;
    obj.side[x] = 2;
    obj.state[x]++;
}

bool creature_falls_to_floor(u8 x)
{
    return falls_down_to(x, ON_ITS_FEET, CREATURE_FEELS);
}

/* ---- to and fro before the hero ---- */

void creature_comes_nearer(u8 x)
{
    creature_walks(x);
    walks_right[x] = obj.left[x];
    if ((creature_clock[x] & 3) == 0) {
        turns_to_hero(x);
        if (distance_x(x, NULL) < 0x48) {
            obj.state[x] = BACKS_OFF;
            return;
        }
    }
    creature_may_attack(x);
}

/* A step whenever the picture changes. */
void creature_walks(u8 x)
{
    if (animate(x, 0xCB85)) creature_takes_step(x);
}

void creature_takes_step(u8 x)
{
    set_speed_x(x, nth(0xCB81, walks_right[x]));
    moves_to_wall(x, CREATURE_FEELS);
}

void creature_backs_off(u8 x)
{
    creature_walks(x);
    walks_right[x] = obj.left[x] ^ 1;
    if ((creature_clock[x] & 3) == 0) {
        turns_to_hero(x);
        if (distance_x(x, NULL) >= 0x70) {
            obj.state[x] = COMES_NEARER;
            return;
        }
    }
    creature_may_attack(x);
}

void creature_may_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    attacks_in[x] = 0xA0;
    changes_to(x, ATTACKS);
}

/* ---- its attacks ---- */

void creature_attacks(u8 x)
{
    /* 0 creature_chooses; 1 creature_comes_to_strike, 2 creature_strikes; 3 creature_jumps, 4 creature_lands,
       5 creature_shakes_hall; 6 creature_throws_bolt */
    run_nth(0xCBE4, obj.step[x], x);
}

/* From a list of eight: the step the attack starts with. */
void creature_chooses(u8 x)
{
    play_sound(0x7C);
    animation_starts(x);
    creature_waits[x] = 0x28;
    obj.step[x] = rd(0xCC12 + (next_attack[x] & 7));
    next_attack[x]++;
}

/* Until it is close enough, but no longer than those frames. */
void creature_comes_to_strike(u8 x)
{
    if (--creature_waits[x] != 0) {
        if (!animate(x, 0xCC4B)) return;
        creature_takes_step(x);
        turns_to_hero(x);
        walks_right[x] = obj.left[x];
        if (distance_x(x, NULL) >= 0x30) return;
    }
    animation_starts(x);
    obj.step[x]++;
}

/* Over at the end, or already before the blow if the fist holds nobody. */
void creature_strikes(u8 x)
{
    bool ended;

    bool changes = animate_and_tell(x, 0xCC8F, &ended);
    if (!ended) {
        if (!changes) return;
        if (obj.anim_at[x] == 4) {
            play_sound(0x1A);
            return;
        }
        if (obj.picture[x] != FIST_OUT + 1 || fist_holds_hero[FIST_SLOT] != 0) return;
    }
    animation_starts(x);
    changes_to(x, BACKS_OFF);
}

void creature_jumps(u8 x)
{
    if (!animation_ended(x, 0xCCCD)) return;
    set_speed_x(x, 0);
    set_speed_y(x, -0x04E0);
    obj.step[x]++;
}

/* (It falls less fast than others: some of the speed goes again each frame.) */
void creature_lands(u8 x)
{
    animate(x, 0xCD11);
    if (!creature_falls_to_floor(x)) {
        add_speed_y(x, -0x0018);
        return;
    }
    play_sound(0x4A);
    play_sound(0x7D);
    animation_starts(x);
    next_rock_in[x] = 1;
    obj.step[x]++;
}

void creature_shakes_hall(u8 x)
{
    creature_brings_rocks_down(x);
    creature_shakes_picture(x);
    if (!animation_ended(x, 0xCD3C)) return;
    picture_stands_still();
    changes_to(x, BACKS_OFF);
}

void creature_shakes_picture(u8 x)
{
    set_pair(&layers.shake_y_high, &layers.shake_y, nth(0xCD59, creature_clock[x] & 7));
}

/* One in every fifth frame, at 16 places in turn. */
void creature_brings_rocks_down(u8 x)
{
    u8 rock;

    if (obj.anim_at[x] >= 4 || --next_rock_in[x] != 0) return;
    next_rock_in[x] = 5;
    if (!free_slot_from_30(&rock, NULL)) return;
    object_make(CEILING_ROCK, x, rock);
    obj.x[rock] = rd(0xCD96 + (next_rock[x] & 0x0F));
    next_rock[x]++;
}

void creature_throws_bolt(u8 x)
{
    if (!animation_ended(x, 0xCDCB)) return;
    play_sound(0x21);
    make_in(BOLT_SLOT, CREATURE_BOLT, x);
    changes_to(x, BACKS_OFF);
}

/* ---- its end ---- */

/* of its picture in video RAM; one dot of 64 goes at a time */
#define cells_from spare[0]
#define cells_to spare[1]
enum { LOWER_CELLS = 4, ALL_CELLS = 18 };

void creature_dies(u8 x)
{
    /* 0 creature_breaks_down, 1 creature_begins_to_dissolve, 2 creature_dissolves */
    run_nth(0xCDFA, obj.step[x], x);
}

void creature_breaks_down(u8 x)
{
    creature_falls_to_floor(x);
    if (!animation_ended(x, 0xCE19)) return;
    creature_waits[x] = 0x80;
    obj.step[x]++;
}

void creature_begins_to_dissolve(u8 x)
{
    cells_from = 0;
    cells_to = LOWER_CELLS;
    creature_loses_dots(x);
    if (--creature_waits[x] != 0) return;
    creature_waits[x] = 0x80;
    dot_to_go[x] = 0;
    obj.step[x]++;
}

void creature_dissolves(u8 x)
{
    cells_from = LOWER_CELLS;
    cells_to = ALL_CELLS;
    creature_loses_dots(x);
    if (--creature_waits[x] == 0) object_clear(x);
}

/* In every other frame. 0x11 at a time gets to each of the 64 dots once.
 * takes spare[0], spare[1] */
void creature_loses_dots(u8 x)
{
    if (creature_clock[x] & 1) return;
    cells_lose_dot(dot_to_go[x], 0xCE92, cells_from, cells_to);
    dot_to_go[x] = (dot_to_go[x] + 0x11) & 0x3F;
}

/* ---- the bolt ---- */

void creature_bolt_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xCF0D);
        object_moves(x);
        if (obj.y_page[x] != 0 || obj.y[x] < 0xC0) return;
        creature_bolt_hits_floor(x);
        object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xCEEA + obj.left[BOSS]);
    obj.speed_y[x] = -0x20;
    object_moves(x);
    set_speed_at(x, angle_beside_hero(x, 0, 0x14), 0x0600);  /* at the hero's feet */
}

void creature_bolt_hits_floor(u8 x)
{
    enum { SPLINTERS = 8 };
    u8 splinter;

    play_sound(0x19);
    for (u8 n = 0; n < SPLINTERS && free_slot_from_30(&splinter, NULL); n++) {
        object_make(SPLINTER, x, splinter);
        obj.y[splinter] = 0xBE;
        obj.timer[splinter] = n;
    }
}

/* ---- a rock from the ceiling, one of two pictures: it falls until it is out of the screen ---- */

void ceiling_rock_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.x_page[x] = 0;
        set_y(x, -0x0010);
        obj.picture[x] = chance(2) + 0x8D;
        return;
    }
    add_speed_y(x, 0x0018);
    object_moves_y(x);
    if (obj.y_page[x] == 1) object_clear(x);
}

/* ---- the fist: an invisible object that is only there while the fist is out ---- */

/* Whom it touches it takes along, and throws up. */
void creature_fist_works(u8 x)
{
    enum { PLAY_HERO_DIES = 4 };                             /* game.phase */
    enum { HERO_ONLY = 0x80, PLACES = 0xD010 };              /* obj.side: weapons don't count; and where the fist is */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.side[x] |= HERO_ONLY;
        return;
    }
    if (game.phase != PLAY_HERO_DIES) {
        copy_place(BOSS, x);
        if (creature_fist_is_out()) {
            obj.left[x] = obj.left[BOSS];
            obj.side[x] = HERO_ONLY | 2;
            u16 place = PLACES + (obj.picture[BOSS] - FIST_OUT) * 2;
            obj.box_x[x] = rd(place);
            obj.box_y[x] = rd(place + 1);
            if (fist_holds_hero[x] == 0) {
                if (obj.hit_by[x] != 0 && obj.hit_by[x] < HIT_BY_WEAPON) fist_holds_hero[x] = 1;
                return;
            }
            obj.speed_x[x] = obj.box_x[x];
            obj.speed_y[x] = obj.box_y[x];
            if (obj.left[x] != 0) turn_speed_x(x);
            object_moves(x);
            copy_place(x, HERO);
            copy_place(BOSS, x);
            set_speed_y(HERO, -0x0200);
            scripted_for[HERO] = 2;
            scripted_pad[HERO] = 0;
            return;
        }
    }
    obj.side[x] = 0;
    fist_holds_hero[x] = 0;
}

bool creature_fist_is_out(void)
{
    return obj.picture[BOSS] >= FIST_OUT && obj.picture[BOSS] < FIST_BACK;
}
