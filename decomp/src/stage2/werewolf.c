/* The werewolf, the boss of stage 2. (full_moon.c is how the man on the pillar turns into it.)
 *
 * It walks up to the hero and away again, and every now and then does something else: punches, throws a fireball from
 * a jump, slides along the floor, wraps itself in fire and flies at the hero, jumps, or curls up into a burning ball
 * that bounces about the place. When it gets to the side of the screen or to its top it holds on there, climbs, leaps
 * off again, or dives at the hero. What it does is by chance, with other chances the weaker it is.
 *
 * What belongs to it has the slots behind it: its fist, which is only a box to hit with, and four shadows that trail
 * behind it when it is fast. Its pictures face left; obj.left mirrors them, so here it means that it faces right. */
#include "werewolf.h"

enum { DEAD = 0x80 };                                        /* obj.traits: its life has run out */
enum { BOSS_BAR = 4 };                                       /* game.flags */
enum { WHIP = 5 };                                           /* obj.hit_by: the weapons begin with it */

void werewolf_works(u8 x)
{
    enum { PICTURES = 0x84 };                                /* one is put into video RAM at a time */
    frames_lived[x]++;
    face_hero_in_states(x, 0xADC0);
    werewolf_takes_hit(x);
    werewolf_is_beaten(x);
    werewolf_takes_box(x);
    werewolf_acts(x);
    for (u8 n = TRAIL - 1; n != 0; n--) {
        wr(TRAIL_X + n, rd(TRAIL_X + n - 1));
        wr(TRAIL_Y + n, rd(TRAIL_Y + n - 1));
    }
    wr(TRAIL_X, obj.x[x]);
    wr(TRAIL_Y, obj.y[x]);
    if (keeps_picture[x] == 0) tiles_put(obj.picture[x] + PICTURES, 5);
}

/* In some states a hit throws it back. */
void werewolf_takes_hit(u8 x)
{
    if (rd(0xADF8 + obj.state[x]) == 0 || obj.hit_by[x] < WHIP) return;
    werewolf_trail_stops();
    play_sound(0x54);
    obj.state[x] = THROWN_BACK;
    obj.step[x] = 0;
}

void werewolf_is_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] == CRASHES || obj.state[x] == DIES) return;
    play_sound(0x54);
    werewolf_trail_ends();
    stands_still(x);
    obj.state[x] = CRASHES;
    obj.step[x] = 0;
}

void werewolf_takes_box(u8 x)
{
    u16 box = 0xB8F7 + (u8)((obj.picture[x] - 1) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

void werewolf_acts(u8 x)
{
    /* 0 werewolf_set_up, 1 werewolf_comes_down, 2 werewolf_falls, 3 werewolf_crouches, 4 werewolf_advances,
       5 werewolf_backs_off, 6 werewolf_waits, 7 werewolf_punches, 8 werewolf_throws, 9 werewolf_leaps,
       10 werewolf_clings, 11 werewolf_dives, 12 werewolf_bounces, 13 werewolf_jumps_high, 14 werewolf_slides,
       15 werewolf_charges, 16 werewolf_crashes, 17 werewolf_thrown_back, 18 werewolf_dies */
    run_nth(0xAE73, obj.state[x], x);
}

void werewolf_set_up(u8 x)
{
    object_set_up(x, NULL);
    keeps_picture[x] = 0;
    set_speed_y(x, 0);
    acts_in[x] = 0x30;
    game.flags |= BOSS_BAR;
    for (u8 n = 0; n < TRAIL; n++) {
        wr(TRAIL_X + n, obj.x[x]);
        wr(TRAIL_Y + n, obj.y[x]);
    }
    for (u8 slot = FIST_SLOT; slot < SHADOWS_SLOT_END; slot++) {
        object_clear(slot);
        object_make(rd(0xAEDA + slot - FIST_SLOT), x, slot);
    }
}

/* A step of one of its animations; as animate_step. */
bool werewolf_animates(u8 x, u8 animation, bool *r_over)
{
    SET16(arg[0], rd16(ANIMATIONS + animation));
    return animate_step(x, NULL, r_over);
}

/* ---- it falls and lands ---- */

/* From its pillar, out of the top of the screen: nothing stops it until it is in the picture. */
void werewolf_comes_down(u8 x)
{
    obj.picture[x] = DROPS;
    if (obj.step[x] != 0) {
        werewolf_falls(x);
        return;
    }
    gravity_to_limit(x);
    object_moves(x);
    if (obj.y_page[x] == 0) obj.step[x]++;
}

void werewolf_falls(u8 x)
{
    obj.picture[x] = DROPS;
    crouches_for[x] = 0x10;
    if (!fall_and_probe(4, x, NULL)) return;
    werewolf_trail_stops();
    obj.state[x]++;
    werewolf_thuds();
}

void werewolf_thuds(void)
{
    play_sound(2);
}

void werewolf_crouches(u8 x)
{
    obj.picture[x] = CROUCHING;
    if (--crouches_for[x] != 0) return;
    crouches_for[x] = 0x10;
    obj.state[x]++;
}

/* ---- it walks ---- */

void werewolf_advances(u8 x)
{
    werewolf_walks(x);
    walks_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x6C) obj.state[x] = BACKS_OFF;
    else werewolf_chooses_act(x);
}

void werewolf_backs_off(u8 x)
{
    werewolf_walks(x);
    walks_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0xB0) obj.state[x] = ADVANCES;
    else werewolf_chooses_act(x);
}

/* A step with each new picture. */
void werewolf_walks(u8 x)
{
    if (!werewolf_animates(x, WALK, NULL)) return;
    obj.speed_x[x] = rd(0xAF63 + walks_right[x]);
    object_moves_x(x);
}

/* At the side of the screen it leaps away. Otherwise one of sixteen things comes next, by chance; which sixteen depends
 * on how much life it has left. */
void werewolf_chooses_act(u8 x)
{
    enum { TIMES = 0xAFE2, ACTS = 0xAFDA, CHOICES = 0xAFE6 };
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) < 0x0E || SEEN_LOW(x) >= 0xF2) {
        obj.state[x] = LEAPS;
        obj.step[x] = 0;
        return;
    }
    if (--acts_in[x] != 0) return;
    animates_anew(x);
    obj.step[x] = 0;
    acts_done[x]++;
    acts_in[x] = rd(TIMES + (acts_done[x] & 3));
    u8 sixteen = (obj.life[x] >> 1) & 0xF0;
    random_next(NULL);
    obj.state[x] = rd(ACTS + rd(CHOICES + (u8)((game.random & 0x0F) + sixteen)));
}

/* ---- it stays where it is ---- */

void werewolf_waits(u8 x)
{
    if (!animation_is_over(x, BREATHE)) return;
    animates_anew(x);
    obj.state[x] = BACKS_OFF;
}

/* A flurry of blows, the last one with fire. It only waits if the hero isn't near. */
void werewolf_punches(u8 x)
{
    if (obj.step[x] == 0) {
        obj.step[x]++;
        if (distance_x(x, NULL) >= 0x50) obj.state[x] = WAITS;
        return;
    }
    if (!animation_is_over(x, PUNCH)) return;
    animates_anew(x);
    obj.state[x] = BACKS_OFF;
}

/* ---- it jumps up and throws a fireball ---- */

void werewolf_throws(u8 x)
{
    /* 0 werewolf_throw_jumps, 1 werewolf_throw_rises, 2 werewolf_throw_lets_go */
    run_nth(0xB07E, obj.step[x], x);
}

void werewolf_throw_jumps(u8 x)
{
    set_speed_x(x, 0);
    obj.speed_y[x] = -3;
    obj.picture[x] = JUMPS_TO_THROW;
    obj.step[x]++;
}

void werewolf_throw_rises(u8 x)
{
    gravity_to_limit(x);
    object_moves(x);
    if ((s8)obj.speed_y[x] < 0) return;
    play_sound(0x9A);
    obj.step[x]++;
}

/* It hangs in the air until the throw is over, or until it finds that there is no slot for the fireball. */
void werewolf_throw_lets_go(u8 x)
{
    bool over;
    u8 fireball;

    bool next_picture = werewolf_animates(x, THROW, &over);
    if (!over) {
        if (!next_picture || obj.picture[x] != LETS_GO) return;
        if (free_slot_from_30(&fireball, NULL)) {
            object_make(FIREBALL, x, fireball);
            return;
        }
    }
    animates_anew(x);
    obj.state[x] = FALLS;
}

/* ---- it leaps ---- */

void werewolf_leaps(u8 x)
{
    if (obj.step[x] != 0) {
        werewolf_animates(x, SPIN, NULL);
        werewolf_flies(x);
        return;
    }
    werewolf_trail_follows();
    werewolf_leap_speeds(x);
    animates_anew(x);
    obj.step[x]++;
}

/* One of eight ways to go. */
void werewolf_leap_speeds(u8 x)
{
    enum { SPEEDS = 0xB109 };
    random_next(NULL);
    u16 speeds = SPEEDS + ((game.random & 7) << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
}

void werewolf_jumps_high(u8 x)
{
    if (obj.step[x] != 0) {
        werewolf_flies(x);
        return;
    }
    werewolf_trail_follows();
    werewolf_leap_speeds(x);
    obj.speed_y[x] = -10;
    obj.picture[x] = FLIES_UP;
    obj.step[x]++;
}

void werewolf_thrown_back(u8 x)
{
    if (obj.step[x] != 0) {
        werewolf_flies(x);
        return;
    }
    play_sound(0x9B);
    set_speed_x(x, rd16(0xB5B5 + ((way_to_hero(x) & 1) << 1)));
    set_speed_y(x, -0x0200);
    obj.picture[x] = FLIES_BACK;
    obj.step[x]++;
}

/* Until there is floor, or a wall to hold on to. */
void werewolf_flies(u8 x)
{
    if (!fall_and_probe(4, x, NULL)) {
        werewolf_reaches_wall(x);
        return;
    }
    werewolf_trail_stops();
    obj.state[x] = CROUCHES;
    werewolf_thuds();
}

/* ---- on the wall, or on the ceiling: the sides and the top of the screen ---- */

void werewolf_reaches_wall(u8 x)
{
    bool inside = SEEN_LOW(x) >= LEFT_SIDE && SEEN_LOW(x) < RIGHT_SIDE && obj.y[x] >= TOP;
    if ((SEEN_PAGE(x) | obj.y_page[x]) == 0 && inside) return;
    play_sound(0x54);
    play_sound(2);
    werewolf_trail_stops();
    animates_anew(x);
    clings_for[x] = 0x10;
    obj.state[x] = CLINGS;
}

void werewolf_clings(u8 x)
{
    enum { WAYS_ON = 0xB203, CHOICES = 0xB20D, LOW_DOWN = 0x88 };

    if (obj.y_page[x] != 0 || obj.y[x] < TOP) {
        set_y(x, TOP);
        obj.picture[x] = ON_CEILING;
        return;
    }
    u8 page = SEEN_PAGE(x), at = SEEN_LOW(x);
    if (page == 0xFF || (page != 1 && at < LEFT_SIDE)) {
        obj.picture[x] = ON_WALL;
        obj.left[x] = 1;
        set_x(x, LEFT_SIDE);
        return;
    }
    if (page == 1 || at >= RIGHT_SIDE) {
        obj.picture[x] = ON_WALL;
        obj.left[x] = 0;
        set_x(x, RIGHT_SIDE - 2);
        return;
    }
    if (--clings_for[x] != 0) return;
    clings_for[x] = 0x10;
    animates_anew(x);
    obj.step[x] = 0;
    if (obj.y[x] >= LOW_DOWN) {
        set_speed_y(x, -0x0800);
        werewolf_climbs(x);
        return;
    }
    random_next(NULL);
    /* 0 werewolf_leaves_wall, 1 werewolf_leaves_ceiling, 2 werewolf_leaves_corner, 3 werewolf_dives_or_climbs,
       4 werewolf_climbs */
    run_nth(WAYS_ON, rd(CHOICES + (game.random & 0x0F)), x);
}

/* (These three turn its speed round for nothing: the leap takes a new one.) */
void werewolf_leaves_wall(u8 x)
{
    obj.state[x] = LEAPS;
    turn_speed_x(x);
}

void werewolf_leaves_ceiling(u8 x)
{
    obj.state[x] = LEAPS;
    turn_speed_y(x);
}

void werewolf_leaves_corner(u8 x)
{
    obj.state[x] = LEAPS;
    turn_speed_x(x);
    turn_speed_y(x);
}

/* A little further the way it was going, up or down, and against the wall. */
void werewolf_climbs(u8 x)
{
    clings_for[x] = 2;
    set_speed_x(x, rd(0xB259 + (obj.x[x] >> 7)) << 8);
    object_moves(x);
}

void werewolf_dives_or_climbs(u8 x)
{
    if (distance_x(x, NULL) < 0x60 && distance_y(x) < 0xA0) werewolf_climbs(x);
    else obj.state[x] = DIVES;
}

/* ---- it dives at the hero, a burning ball ---- */

void werewolf_dives(u8 x)
{
    /* 0 werewolf_dive_aims, 1 werewolf_dive_flies */
    run_nth(0xB281, obj.step[x], x);
}

void werewolf_dive_aims(u8 x)
{
    play_sound(0x2B);
    u8 angle = angle_to_hero(x);
    random_next(NULL);
    SET16(tmp[0], nth(0xB2A7, game.random & 3));
    set_speed_by_angle(angle, x);
    obj.step[x]++;
}

void werewolf_dive_flies(u8 x)
{
    enum { FLOOR_AND_STAND = 9, ON_FLOOR = 1 };              /* probe_level */
    werewolf_animates(x, SPIN_IN_FIRE, NULL);
    object_moves(x);
    arg[4] = 4;
    probe_level(FLOOR_AND_STAND, x);
    if (!(arg[3] & ON_FLOOR)) {
        werewolf_reaches_wall(x);
        return;
    }
    play_sound(0x54);
    werewolf_thuds();
    stands_still(x);
    obj.state[x] = CROUCHES;
}

/* ---- it bounces from all four sides, a burning ball with a trail of fire ---- */

void werewolf_bounces(u8 x)
{
    if (obj.step[x] == 0) {
        play_sound(0x2B);
        werewolf_trail_burns();
        werewolf_leap_speeds(x);
        random_next(NULL);
        bounces_for[x] = (game.random & 0x7F) + 0x40;
        animates_anew(x);
        obj.step[x]++;
        return;
    }
    werewolf_animates(x, SPIN_IN_FIRE, NULL);
    /* it ends, and counts how long, only high up */
    if (!(frames_lived[x] & 1) && obj.y_page[x] == 0 && obj.y[x] < 0x90) {
        if (bounces_for[x] == 0) {
            werewolf_trail_follows();
            play_sound(0x54);
            stands_still(x);
            obj.state[x] = FALLS;
            return;
        }
        bounces_for[x]--;
    }
    object_moves(x);
    if (obj.x[x] < LEFT_SIDE) {
        obj.x[x] = LEFT_SIDE;
        turn_speed_x(x);
    } else if (obj.x[x] >= RIGHT_SIDE) {
        obj.x[x] = RIGHT_SIDE - 1;
        turn_speed_x(x);
    } else if (obj.y[x] < TOP) {
        obj.y[x] = TOP;
        turn_speed_y(x);
    } else if (obj.y[x] >= BOTTOM) {
        obj.y[x] = BOTTOM - 2;
        turn_speed_y(x);
    }
}

/* ---- it slides along the floor, feet first, slower and slower ---- */

void werewolf_slides(u8 x)
{
    if (obj.step[x] == 0) {
        u8 right = way_to_hero(x) & 1;
        obj.left[x] = right;
        set_speed_x(x, rd16(0xB3B5 + (right << 1)));
        obj.step[x]++;
        return;
    }
    werewolf_animates(x, SLIDE, NULL);
    if (obj.picture[x] == CROUCHING) return;
    object_moves_x(x);
    add_speed_x(x, rd16(0xB3EE + (u8)(obj.left[x] << 1)));
    if ((obj.speed_x[x] | obj.speed_x_part[x]) == 0) obj.state[x] = CROUCHES;
    else werewolf_reaches_wall(x);
}

/* ---- it gathers fire about it, and flies at the hero ---- */

/* Never down, and up no steeper than halfway: left and right are 0x80 and 0, straight up is 0xC0. */
static u8 angle_to_charge(u8 angle)
{
    if (angle < 0x40) return 0;
    if (angle < 0x80) return 0x80;
    if (angle >= 0xA0 && angle < 0xC0) return 0xA0;
    if (angle >= 0xC0 && angle < 0xE0) return 0xE0;
    return angle;
}

/* (The original gives the angle back. The tools take that for a leftover, so the C has it from angle_to_charge.) */
void werewolf_charge_angle(u8 angle)
{
    angle_to_charge(angle);
}

void werewolf_charges(u8 x)
{
    if (obj.step[x] != 0) {
        werewolf_animates(x, CHARGE, NULL);
        object_moves(x);
        werewolf_reaches_wall(x);
        return;
    }
    if (!animation_is_over(x, CATCH_FIRE)) return;
    SET16(tmp[0], AT_X(HERO) - AT_X(x));
    SET16(tmp[2], AT_Y(HERO) - AT_Y(x) - 0x24);
    u8 angle = angle_to_charge(angle_of_way());
    SET16(tmp[0], 0x0700);
    set_speed_by_angle(angle, x);
    obj.left[x] = way_to_hero(x) & 1;
    play_sound(0x2D);
    obj.step[x]++;
}
