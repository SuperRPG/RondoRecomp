/* The great bat, the first boss in Stage 6's last hall (stage6.h). It flickers into sight in the magic circle and flutters about
 * between four places of the screen. Every two seconds or so it spits a ball of fire at the hero, or screams, folds its wings,
 * shoots up and dives at them, into the floor, which splinters, and up again. Beaten it bursts, and twelve small bats scatter;
 * each leaves a heart. */
#include "stage6.h"

enum { GREAT_BAT = 0x28, BAT_FIRE, SMALL_BAT };              /* kinds */
enum { BAT_FLUTTERS = 2, BAT_ATTACKS, BAT_DIES };            /* its states */
enum { FLUTTERS_FOR = 0x80 };
enum { HOVERS = 0xB4A3, IS_FOLDED = 0xB682 };                /* animations */

#define bat_angle obj.timer
#define bat_waits obj.v1                                     /* frames, for this and that */
#define bat_clock obj.v2                                     /* counts all frames */
#define bat_picture obj.v3                                   /* obj.picture is 0 while it flickers */
#define bat_flutters_for obj.v4
#define bat_attack obj.v5                                    /* which one of the list comes next */

void great_bat_works(u8 x)
{
    bat_clock[x]++;
    great_bat_meets_its_end(x);
    /* 0 great_bat_set_up, 1 great_bat_appears, 2 great_bat_flutters, 3 great_bat_attacks, 4 great_bat_dies */
    u16 its_work = go(nth(0xB430, obj.state[x]));
    call_at_ax(its_work, its_work >> 8, x);                  /* (what comes after the table's end wants its high byte) */
}

void great_bat_meets_its_end(u8 x)
{
    if (obj.state[x] < BAT_DIES && (obj.traits[x] & DEAD)) changes_to(x, BAT_DIES);
}

void great_bat_set_up(u8 x)
{
    object_set_up(x, NULL);
    bat_waits[x] = 0x70;
    bat_flutters_for[x] = FLUTTERS_FOR;
}

/* It flickers, less and less; then it can hurt and be hurt. */
void great_bat_appears(u8 x)
{
    enum { SEEN_IN = 0xB49B };                               /* in which frames of eight, for each 16 frames */
    animate(x, HOVERS);
    if (obj.picture[x] != 0) bat_picture[x] = obj.picture[x];
    bool seen = bat_clock[x] & 7 & rd(SEEN_IN + (bat_waits[x] >> 4));
    obj.picture[x] = seen ? bat_picture[x] : 0;
    if (--bat_waits[x] != 0) return;
    obj.side[x] = 2;
    obj.state[x]++;
}

/* In each frame it turns a little toward one of four places, taken by chance. */
void great_bat_flutters(u8 x)
{
    enum { PLACES = 0xB523, TURNS = 0xB52B };
    animate(x, HOVERS);
    if ((bat_clock[x] & 0x1F) == 0) play_sound(0x29);
    set_speed_at(x, bat_angle[x], 0x00C0);
    object_moves(x);
    u16 place = PLACES + chance(4) * 2;
    u8 to = angle_to_place(x, rd(place), rd(place + 1));
    bat_angle[x] = turned(bat_angle[x], to, rd(TURNS + chance(8)));
    if (--bat_flutters_for[x] != 0) return;
    bat_flutters_for[x] = FLUTTERS_FOR;
    changes_to(x, BAT_ATTACKS);
}

/* ---- its attacks ---- */

void great_bat_attacks(u8 x)
{
    /* 0 great_bat_chooses; 1 next_step_with_v1_40, 2 great_bat_spits_fire; 3 great_bat_screams, 4 great_bat_folds_wings,
       5 great_bat_rises, 6 great_bat_dives, 7 great_bat_stays_down, 8 great_bat_comes_up, 9 great_bat_opens_wings */
    run_nth(0xB545, obj.step[x], x);
}

/* From a list of eight: the step an attack starts with, or 0 for none. */
void great_bat_chooses(u8 x)
{
    obj.step[x] = rd(0xB570 + (bat_attack[x] & 7));
    if (obj.step[x] == 0) obj.state[x] = BAT_FLUTTERS;
    bat_attack[x]++;
}

/* (With no slot free the wait starts over, and is longer by far.) */
void great_bat_spits_fire(u8 x)
{
    u8 fire;

    animate(x, 0xB5A6);
    if (--bat_waits[x] != 0) return;
    play_sound(0x25);
    if (!free_slot_from_50(&fire)) return;
    object_make(BAT_FIRE, x, fire);
    obj.state[x] = BAT_FLUTTERS;
}

void great_bat_screams(u8 x)
{
    play_sound(0x75);
    animation_starts(x);
    obj.step[x]++;
}

void great_bat_folds_wings(u8 x)
{
    if (!animation_ended(x, 0xB5E5)) return;
    obj.box_w[x] = 8;
    obj.box_h[x] = 0x2C;
    set_speed_y(x, 0);
    obj.step[x]++;
}

void great_bat_rises(u8 x)
{
    enum { TOP = 0x30 };
    animate(x, IS_FOLDED);
    object_moves(x);
    add_speed_y(x, -0x0018);
    if (obj.y_page[x] == 0 && obj.y[x] >= TOP) return;
    set_speed_at(x, angle_to_place(x, obj.x_page[HERO] << 8 | obj.x[HERO], 0x78), 0x0300);
    obj.step[x]++;
}

void great_bat_dives(u8 x)
{
    enum { DEEPEST = 0xB0 };
    animate(x, IS_FOLDED);
    object_moves(x);
    great_bat_dips_into_floor(x);
    great_bat_tears_floor(x);
    add_speed_y(x, 0x0018);
    if (obj.y_page[x] != 0 || obj.y[x] < DEEPEST) return;
    obj.y[x] = DEEPEST;
    bat_waits[x] = 0x20;
    obj.step[x]++;
}

/* So far down its lower end is behind the front of the floor. */
void great_bat_dips_into_floor(u8 x)
{
    if (obj.y_page[x] == 0 && obj.y[x] >= 0x7E) floor_hides_from(0xC0);
    else floor_hides_nothing();
}

/* A splinter in every fourth frame. */
void great_bat_tears_floor(u8 x)
{
    u8 splinter;

    if (obj.y_page[x] != 0 || obj.y[x] < 0xA4 || (bat_clock[x] & 3) != 0) return;
    if (!free_slot_from_30(&splinter, NULL)) return;
    play_sound(0x19);
    object_make(SPLINTER, x, splinter);
    obj.y[splinter] = 0xBE;
    obj.timer[splinter] = chance(16);
}

void great_bat_stays_down(u8 x)
{
    animate(x, IS_FOLDED);
    great_bat_dips_into_floor(x);
    great_bat_tears_floor(x);
    if (--bat_waits[x] != 0) return;
    set_speed_at(x, angle_to_place(x, 0x80, 0x70), 0x0280);
    obj.step[x]++;
}

/* Toward the middle of the screen, faster and faster. */
void great_bat_comes_up(u8 x)
{
    enum { HIGH_ENOUGH = 0x40 };
    animate(x, IS_FOLDED);
    object_moves(x);
    great_bat_dips_into_floor(x);
    great_bat_tears_floor(x);
    add_speed_y(x, -0x0018);
    if (obj.y[x] >= HIGH_ENOUGH) return;
    obj.y[x] = HIGH_ENOUGH;
    animation_starts(x);
    obj.step[x]++;
}

void great_bat_opens_wings(u8 x)
{
    if (!animation_ended(x, 0xB763)) return;
    obj.box_w[x] = 0x1C;
    obj.box_h[x] = 0x10;
    obj.state[x] = BAT_FLUTTERS;
}

/* ---- its end ---- */

void great_bat_dies(u8 x)
{
    /* 0 great_bat_death_starts, 1 great_bat_bursts */
    run_nth(0xB784, obj.step[x], x);
}

void great_bat_death_starts(u8 x)
{
    floor_hides_nothing();
    obj.side[x] = 0;
    animation_starts(x);
    stands_still(x);
    bat_waits[x] = 0x40;
    obj.step[x]++;
}

/* It drops slowly, a frame of four, among the explosions. */
void great_bat_bursts(u8 x)
{
    great_bat_explodes(x);
    if (--bat_waits[x] == 0) {
        great_bat_becomes_small_ones(x);
        object_clear(x);
        return;
    }
    if ((bat_clock[x] & 3) != 0) return;
    animate(x, HOVERS);
    object_moves(x);
    add_speed_y(x, 0x0018);
}

/* Eight explosions around it, at their times. */
void great_bat_explodes(u8 x)
{
    enum { TIMES = 0xB816, PLACES = 0xB81E, EXPLOSIONS = 8 };
    u8 explosion;

    u8 n = 0;
    while (n < EXPLOSIONS && rd(TIMES + n) != (bat_clock[x] & 0x3F)) n++;
    if (n == EXPLOSIONS) return;
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&explosion, NULL)) return;
    object_make(EXPLOSION, x, explosion);
    obj.speed_x[explosion] = rd(PLACES + n * 2);
    obj.speed_y[explosion] = rd(PLACES + 1 + n * 2);
    object_moves(explosion);
}

enum { SMALL_BATS = 0x20, SMALL_BATS_END = 0x2C };           /* slots */

void great_bat_becomes_small_ones(u8 x)
{
    for (u8 slot = SMALL_BATS; slot < SMALL_BATS_END; slot++) make_in(slot, SMALL_BAT, x);
}

/* ---- the ball of fire ---- */

#define fire_angle obj.timer
#define fire_clock obj.v1
#define fire_speed obj.v2
#define fire_speed_part obj.v3

/* Fast at first; when it has slowed down it turns after the hero. Without the bat it goes out. */
void great_bat_fire_works(u8 x)
{
    fire_clock[x]++;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        fire_angle[x] = angle_to_hero(x);
        fire_speed[x] = 4;
        return;
    }
    if (obj.kind[BOSS] != GREAT_BAT || obj.state[BOSS] == BAT_DIES) {
        obj.kind[x] = FLAMES;
        obj.state[x] = 0;
        return;
    }
    animate(x, 0xB8BF);
    set_speed_at(x, fire_angle[x], fire_speed[x] << 8 | fire_speed_part[x]);
    object_moves(x);
    if (fire_speed[x] >= 2 || fire_speed_part[x] >= 0x80) {
        add_pair(&fire_speed[x], &fire_speed_part[x], -0x20);
        return;
    }
    fire_angle[x] = turned(fire_angle[x], angle_to_hero(x), 1);
}

/* ---- the small bats: each has its place, its time and its way by its slot ---- */

#define small_bat_clock obj.timer
#define small_bat_time obj.v1

void small_bat_works(u8 x)
{
    small_bat_clock[x]++;
    /* 0 small_bat_set_up, 1 small_bat_scatters */
    run_nth(0xB8DD, obj.state[x], x);
}

void small_bat_set_up(u8 x)
{
    enum { TIMES = 0xB963, PLACES = 0xB91B, SPEEDS_UP = 0xB935 };
    object_set_up(x, NULL);
    u8 n = x - SMALL_BATS;
    small_bat_time[x] = rd(TIMES + n);
    obj.speed_x[x] = rd(PLACES + (u8)(n * 2));
    obj.speed_y[x] = rd(PLACES + 1 + (u8)(n * 2));
    object_moves(x);
    set_speed_x(x, 0);
    set_speed_y(x, rd16(SPEEDS_UP + (u8)(n * 4)));
}

/* In every other frame, until its time is over or it is at the top; there it goes up in flames, and leaves a heart. */
void small_bat_scatters(u8 x)
{
    enum { ACROSS = 0xB9EF, UPWARD = 0xBA07, TOP = 0x18 };
    u8 heart;

    animate(x, 0xB9EA);
    if (--small_bat_time[x] != 0 && AT_Y(x) >= TOP) {
        if (small_bat_clock[x] & 1) return;
        object_moves(x);
        u8 its = (x - SMALL_BATS) * 2;
        add_speed_x(x, rd16(ACROSS + its));
        add_speed_y(x, -rd(UPWARD + its));
        return;
    }
    obj.kind[x] = FLAMES;
    obj.state[x] = 0;
    if (!free_slot_from_30(&heart, NULL)) return;
    if (obj.y_page[x] != 0 || obj.y[x] < TOP) set_y(x, TOP);
    object_make(SMALL_HEART, x, heart);
}

/* ---- a splinter of the floor, from the bat's dive or the creature's bolt ---- */

/* One of 16 ways up, by its timer; then it falls out of the picture. */
void splinter_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = 0x17;
        u16 its_speeds = 0xB0D0 + (u8)(obj.timer[x] << 2);
        set_speed_x(x, rd16(its_speeds));
        set_speed_y(x, rd16(its_speeds + 2));
        return;
    }
    if ((s8)obj.y_page[x] > 0) {
        object_clear(x);
        return;
    }
    gravity(x);
    object_moves(x);
}
