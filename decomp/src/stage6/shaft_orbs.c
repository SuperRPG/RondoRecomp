/* Shaft's two orbs, which fight for him (shaft.c). They float about him, from place to place, until he gives them a command:
 *   to burn: they catch fire and chase the hero for about four seconds; a blow drives them back;
 *   to strike: they gather at him, fly above the hero, and each sends lightning straight down three times;
 *   to circle: they fly to the ring he has made and circle in it, while it comes after the hero.
 * They can't be destroyed. When he is beaten they circle once more, high over the hero, fall to the floor and burn out.
 *
 * The two differ in how fast they are and little else. */
#include "shaft.h"

enum { STARTS_TO_BURN = 1 };                                 /* a step of ORB_ATTACKS */
enum { FLOATS_ABOUT = 0xBAF7 };                              /* an animation */
enum { FIRST_BOLT = 0x44, BOLT_END = 0x48 };                 /* its pictures with the lightning: from here to there */
enum { FALLEN_AT = 0xBC };                                   /* its Y */

#define orb_angle obj.timer                                  /* the way it flies, how fast, */
#define orb_speed obj.v1
#define orb_speed_part obj.v2
#define place_at_shaft obj.v3                                /* and where to */
#define burns_for_high obj.v4                                /* frames, together with the next */
#define burns_for obj.v5
#define orb_waits obj.v5                                     /* frames, for this and that */
#define strikes_left obj.v5
#define at_place_for obj.v6                                  /* frames until it goes to another */
#define orb_clock obj.v7
#define orb_command obj.v8

/* How fast it may fly, how much faster it gets in a frame when its way is right, and how much slower when it isn't. */
#define top_speed spare[0]
#define speeds_up_by spare[1]
#define slows_by spare[2]

static void orb_may_fly(u8 at_most, u8 faster, u8 slower)
{
    top_speed = at_most;
    speeds_up_by = faster;
    slows_by = slower;
}

static void orb_flies_on(u8 x)
{
    set_speed_at(x, orb_angle[x], orb_speed[x] << 8 | orb_speed_part[x]);
    object_moves(x);
}

/* `by`: 2, 4 or 8; its angles are multiples of that.
 * takes spare[0], spare[1], spare[2] */
static void orb_turns_to(u8 x, u8 wanted, u8 by)
{
    orb_angle[x] = turned(orb_angle[x], wanted, by) & -by;
    shaft_orb_sets_pace(orb_angle[x], x);
}

/* ---- both, in every frame ---- */

/* Never further than one screen away. */
void shaft_orb_stays_near(u8 x)
{
    enum { TWO_BEFORE = 0xFE, ONE_BEFORE = 0xFF, ONE_BEHIND = 1, TWO_BEHIND = 2 };       /* pages */
    u8 page = SEEN_PAGE(x);
    if (page == TWO_BEFORE) obj.x_page[x] = ONE_BEFORE;
    else if (page == TWO_BEHIND) obj.x_page[x] = ONE_BEHIND;
    else if (obj.y_page[x] == TWO_BEFORE) obj.y_page[x] = ONE_BEFORE;
    else if (obj.y_page[x] == TWO_BEHIND) obj.y_page[x] = ONE_BEHIND;
}

void shaft_orb_sees_him_die(u8 x)
{
    if (obj.state[x] < ORB_DIES && (obj.traits[BOSS] & DEAD)) changes_to(x, ORB_DIES);
}

/* What can be touched is the orb, or the lightning below it. */
void shaft_orb_sets_box(u8 x)
{
    bool strikes = obj.picture[x] >= FIRST_BOLT && obj.picture[x] < BOLT_END;
    obj.box_y[x] = strikes ? 0x50 : 0;
    obj.box_w[x] = strikes ? 0x0C : 8;
    obj.box_h[x] = strikes ? 0x40 : 8;
}

/* ---- flying ---- */

/* After a second or two to another of eight places.
 * takes spare[0], spare[1], spare[2] */
void shaft_orb_flies_around_him(u8 x)
{
    if (at_place_for[x] == 0) {
        at_place_for[x] = chance(64) + 0x50;
        place_at_shaft[x] = chance(8);
    }
    at_place_for[x]--;
    shaft_orb_flies_to_place(x);
}

/* takes spare[0], spare[1], spare[2] */
void shaft_orb_flies_to_place(u8 x)
{
    enum { PLACES = 0xBBBB };                                /* from Shaft: so far to the right and so far down */
    orb_flies_on(x);
    u16 place = PLACES + (u8)(place_at_shaft[x] << 2);
    orb_turns_to(x, angle_to_place(x, AT_X(BOSS) + rd16(place), AT_Y(BOSS) + rd16(place + 2)), 4);
}

/* The angle it has now, and in tmp[2] the one it wants: near that it gets faster, else slower.
 * takes tmp[2], spare[0], spare[1], spare[2] */
void shaft_orb_sets_pace(u8 angle, u8 x)
{
    bool way_is_right = (u8)(angle - tmp[2] + 4) < 8;
    if (!way_is_right) {
        if (orb_speed[x] != 0) add_pair(&orb_speed[x], &orb_speed_part[x], -slows_by);
    } else if (orb_speed[x] >= top_speed) {
        orb_speed[x] = top_speed;
        orb_speed_part[x] = 0;
    } else {
        add_pair(&orb_speed[x], &orb_speed_part[x], speeds_up_by);
    }
}

/* ---- it obeys: the step an attack starts with, by the command ---- */

void shaft_orb_obeys(u8 x)
{
    enum { STARTS = 0xBC1E };
    animation_starts(x);
    obj.step[x] = rd(STARTS + orb_command[x]);
    if (obj.step[x] == STARTS_TO_BURN) play_sound(0x26);
}

/* ---- to burn ---- */

void shaft_orb_catches_fire(u8 x)
{
    if (!animation_ended(x, 0xBC4D)) return;
    obj.side[x] = 2;
    obj.harm[x] = HIT_BURNS | 2;
    orb_speed[x] = 0;
    orb_speed_part[x] = 0;
    burns_for_high[x] = 1;
    burns_for[x] = 0;
    obj.step[x]++;
}

/* To a place so far from the hero. */
static void orb_burns(u8 x, int right, int down, u8 faster, u8 slower)
{
    animate(x, 0xBCE9);
    shaft_orb_is_struck_away(x);
    orb_flies_on(x);
    orb_may_fly(2, faster, slower);
    orb_turns_to(x, angle_beside_hero(x, right, down), 2);
    add_pair(&burns_for_high[x], &burns_for[x], -1);
    if (burns_for_high[x] != 0 || burns_for[x] != 0) return;
    obj.side[x] = 0;
    obj.harm[x] = 2;
    animation_starts(x);
    obj.step[x]++;
}

void shaft_orb_is_struck_away(u8 x)
{
    enum { HALF_ROUND = 0x80 };
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    orb_angle[x] = angle_to_hero(x) + HALF_ROUND;
    orb_speed[x] = 2;
    orb_speed_part[x] = 0x80;
}

void shaft_orb_fire_goes_out(u8 x)
{
    if (animation_ended(x, 0xBD2B)) changes_to(x, ORB_FLOATS);
}

/* ---- to strike ---- */

void shaft_orb_is_to_strike(u8 x)
{
    orb_waits[x] = 0x40;
    obj.step[x]++;
}

void shaft_orb_gets_ready_to_strike(u8 x)
{
    enum { GATHERS_AT = 8, STRIKES = 3 };                    /* a place behind the eight, for this alone */
    animate(x, FLOATS_ABOUT);
    place_at_shaft[x] = GATHERS_AT;
    orb_may_fly(2, 4, 4);
    shaft_orb_flies_to_place(x);
    if (--orb_waits[x] != 0) return;
    floor_hides_from(0xBF);
    obj.side[x] = 2;
    animation_starts(x);
    strikes_left[x] = STRIKES;
    obj.step[x]++;
}

/* All the time it flies above the hero, for 128 frames on their one side and for 128 on the other. */
void shaft_orb_strikes_down(u8 x)
{
    enum { FLASHES = 0x43, SIDES_OF_HERO = 0xBE18 };         /* a picture, before the lightning; a table */
    if (animation_ended(x, 0xBE1C) && --strikes_left[x] == 0) {
        floor_hides_nothing();
        obj.side[x] = 0;
        animation_starts(x);
        changes_to(x, ORB_FLOATS);
        return;
    }
    if (obj.picture[x] == FLASHES) play_sound(0x49);
    orb_flies_on(x);
    orb_may_fly(3, 0x0C, 0x0E);
    orb_turns_to(x, angle_to_place(x, AT_X(HERO) + nth(SIDES_OF_HERO, orb_clock[x] >> 7), 0x48), 8);
}

/* ---- to circle ---- */

void shaft_orb_is_to_circle(u8 x)
{
    orb_waits[x] = 0xF0;
    obj.step[x]++;
}

/* Until it is there, but no longer than those frames. */
void shaft_orb_goes_to_ring(u8 x)
{
    enum { NEAR = 3 };                                       /* pixels */
    animate(x, FLOATS_ABOUT);
    orb_flies_on(x);
    orb_may_fly(2, 8, 8);
    orb_turns_to(x, angle_to_place(x, AT_X(RING_SLOT), AT_Y(RING_SLOT)), 8);
    if (--orb_waits[x] != 0) {
        if ((u16)(AT_X(x) - AT_X(RING_SLOT) + NEAR) > 2 * NEAR) return;
        if ((u16)(AT_Y(x) - AT_Y(RING_SLOT) + NEAR) > 2 * NEAR) return;
    }
    obj.side[x] = 2;
    animation_starts(x);
    obj.step[x]++;
}

/* The way from the ring's middle to this orb, as a speed. */
static void orb_is_in_ring(u8 x)
{
    enum { ANGLES = 0xBF6E };                                /* of the first and of the second */
    copy_place(RING_SLOT, x);
    u8 angle = ring_orbs_angle[RING_SLOT] + rd(ANGLES + obj.param[x]);
    set_speed_at(x, angle, ring_radius[RING_SLOT] << 8 | ring_radius_part[RING_SLOT]);
}

/* The circle is half as wide as it is high. */
void shaft_orb_circles(u8 x)
{
    animate(x, 0xBF70);
    if (obj.kind[RING_SLOT] == 0) {
        obj.side[x] = 0;
        animation_starts(x);
        changes_to(x, ORB_FLOATS);
        return;
    }
    orb_is_in_ring(x);
    set_speed_x(x, (s16)(obj.speed_x[x] << 8 | obj.speed_x_part[x]) >> 1);
    object_moves(x);
}

/* ---- their end ---- */

void shaft_orb_dies(u8 x)
{
    /* 0 shaft_orb_death_starts, 1 shaft_orb_goes_to_ring, 2 shaft_orb_falls_with_ring, 3 shaft_orb_flickers */
    run_nth(0xBF8B, obj.step[x], x);
}

void shaft_orb_death_starts(u8 x)
{
    obj.side[x] = 0;
    animation_starts(x);
    orb_waits[x] = 0xC0;
    obj.step[x]++;
}

/* The ring is seen from the side: the orb only goes to and fro in it. */
void shaft_orb_falls_with_ring(u8 x)
{
    enum { LAST_COLORS = 0x10 };                             /* obj.palette */
    animate(x, nth(0xC0B1, obj.param[x]));
    if (obj.kind[RING_SLOT] != 0) {
        orb_is_in_ring(x);
        object_moves_x(x);
        return;
    }
    obj.side[x] = 0;
    obj.y[x] = FALLEN_AT;
    animation_starts(x);
    obj.palette[x] |= LAST_COLORS;
    orb_waits[x] = 0x60;
    obj.step[x]++;
}

void shaft_orb_flickers(u8 x)
{
    animate(x, FLOATS_ABOUT);
    shaft_orb_smokes(x);
    if (--orb_waits[x] == 0) object_clear(x);
}

/* Small flames where it lies, in one frame of eight. */
void shaft_orb_smokes(u8 x)
{
    u8 flames;

    if (chance(8) != 0 || !free_slot_from_20(&flames)) return;
    play_sound(0x13);
    object_make(FLAMES, x, flames);
    obj.y[flames] = 0xB0;
}

/* ---- what the two do each in their own way ---- */

static void orb_works(u8 x, u16 states)
{
    orb_clock[x]++;
    shaft_orb_stays_near(x);
    shaft_orb_sees_him_die(x);
    shaft_orb_sets_box(x);
    run_nth(states, obj.state[x], x);
}

/* Out of Shaft's hands. */
static void orb_starts(u8 x, u8 beside_him)
{
    obj.speed_x[x] = beside_him;
    object_moves_x(x);
    set_speed_y(x, -0x0180);
}

static void orb_rises(u8 x, u16 pictures, u8 until)
{
    animate(x, pictures);
    object_moves_y(x);
    if (obj.y[x] >= until) return;
    animation_starts(x);
    obj.state[x]++;
}

static void orb_floats(u8 x)
{
    shaft_orb_flies_around_him(x);
    if (shaft_command[BOSS] == 0) return;
    orb_command[x] = shaft_command[BOSS];
    changes_to(x, ORB_ATTACKS);
}

/* ---- the first ---- */

void shaft_orb_1_works(u8 x)
{
    /* 0 shaft_orb_1_set_up, 1 shaft_orb_1_rises, 2 shaft_orb_1_floats, 3 shaft_orb_1_attacks, 4 shaft_orb_dies */
    orb_works(x, 0xB9E0);
}

/* (Its clock is to be half round from the other's, so that they strike from two sides; but that one isn't there yet.) */
void shaft_orb_1_set_up(u8 x)
{
    object_set_up(x, NULL);
    orb_clock[x] = orb_clock[x + 1] + 0x80;
    orb_starts(x, -12);
}

void shaft_orb_1_rises(u8 x)
{
    orb_rises(x, 0xBA94, 0x20);
}

void shaft_orb_1_floats(u8 x)
{
    animate(x, FLOATS_ABOUT);
    orb_may_fly(6, 0x20, 0x20);
    orb_floats(x);
}

void shaft_orb_1_attacks(u8 x)
{
    /* 0 shaft_orb_obeys; 1 shaft_orb_catches_fire, 2 shaft_orb_1_burns, 3 shaft_orb_fire_goes_out; 4 shaft_orb_is_to_strike,
       5 shaft_orb_gets_ready_to_strike, 6 shaft_orb_strikes_down; 7 shaft_orb_is_to_circle, 8 shaft_orb_goes_to_ring,
       9 shaft_orb_circles */
    run_nth(0xBBF1, obj.step[x], x);
}

void shaft_orb_1_burns(u8 x)
{
    orb_burns(x, 0x10, -0x20, 0x0C, 4);
}

/* ---- the second ---- */

void shaft_orb_2_works(u8 x)
{
    /* 0 shaft_orb_2_set_up, 1 shaft_orb_2_rises, 2 shaft_orb_2_floats, 3 shaft_orb_2_attacks, 4 shaft_orb_dies */
    orb_works(x, 0xC13A);
}

void shaft_orb_2_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.param[x] = 1;
    orb_starts(x, 12);
}

void shaft_orb_2_rises(u8 x)
{
    orb_rises(x, 0xC17E, 0x40);
}

void shaft_orb_2_floats(u8 x)
{
    animate(x, FLOATS_ABOUT);
    orb_may_fly(4, 0x40, 0x20);
    orb_floats(x);
}

void shaft_orb_2_attacks(u8 x)
{
    /* (the first one's, but for 2: shaft_orb_2_burns) */
    run_nth(0xC1F4, obj.step[x], x);
}

void shaft_orb_2_burns(u8 x)
{
    orb_burns(x, -0x10, 0x20, 0x0A, 2);
}
