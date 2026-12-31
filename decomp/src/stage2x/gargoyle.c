/* The gargoyles on the broken bridge (stage 2'). They sit on pedestals as statues; some of them are only that, the
 * others come alive when the hero is near. Awake, a gargoyle flies about the hero, out of the way of their weapons,
 * and has three attacks: it draws back and dives at them, it flies beside them and breathes a jet of fire down at
 * them, or it flies to the other side of the screen and spits seven fireballs in a fan. Beaten, it falls in small
 * flames.
 *
 * A pedestal under a statue is an object too. Most can be broken, for the food in them, and the statue comes down
 * with it. */
#include "objects.h"

enum { GARGOYLE = 0x2E, BREATH, FIREBALL = 0x36, FOOD = 0x8B, SMALL_FLAMES = 0x9C };                 /* kinds */
enum {                                                       /* its states */
    GARGOYLE_CHOOSES = 3, GARGOYLE_HOVERS, GARGOYLE_COMES_CLOSER = 6, GARGOYLE_ATTACKS, GARGOYLE_DODGES, GARGOYLE_FALLS
};
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it is the hero */
enum { TO_THE_RIGHT = 1, BELOW = 2 };                        /* way_to_hero */
enum { NEAR = 0x60 };
enum { FLAMES = 8 };                                         /* so many times small ones, as it falls */

/* the gargoyle */
#define only_a_statue obj.param
#define gargoyle_frames obj.timer                            /* counts them; nobody asks */
#define glide_angle obj.v1
#define glide_speed obj.v2
#define glide_speed_part obj.v3
#define gargoyle_glides_so_far obj.v4
#define falls_for obj.v5
#define attacks_in obj.v6                                    /* frames */
#define goes_on_for obj.v7                                   /* with what it is doing */
#define weapon_slot obj.v8                                   /* that comes near it: weapon_is_near */
/* a fireball */
#define which_fireball obj.timer                             /* 0 to 6 */
/* the pedestal */
#define pedestal_statue obj.param                            /* the statue's slot, and: */
enum { CANNOT_BREAK = 0x80 };
#define pedestal_falls_for obj.timer
#define cannot_be_hit obj.v11

static void starts_over(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void goes_over_to(u8 x, u8 state)
{
    starts_over(x);
    obj.state[x] = state;
    obj.step[x] = 0;
}

static void flies_at(u8 x, u8 angle, u16 speed)
{
    SET16(tmp[0], speed);
    set_speed_by_angle(angle, x);
}

static void takes_box(u8 x, u16 boxes, u8 which)
{
    u16 box = boxes + (u8)(which << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* ---- the gargoyle ---- */

void gargoyle_works(u8 x)
{
    gargoyle_frames[x]++;
    face_hero_in_states(x, 0xC80D);
    gargoyle_minds_weapons(x);
    gargoyle_dies_when_beaten(x);
    gargoyle_box_by_picture(x);
    /* 0 gargoyle_set_up, 1 gargoyle_is_stone, 2 gargoyle_wakes, 3 gargoyle_chooses, 4 gargoyle_hovers,
       5 gargoyle_glides, 6 gargoyle_comes_closer, 7 gargoyle_attacks, 8 gargoyle_dodges, 9 gargoyle_falls,
       10 breakable_breaks, 11 does_nothing; it never gets to the last two */
    run_nth(0xC7E8, obj.state[x], x);
}

/* It dodges what comes near, in some states only; but always when it has been hit. */
void gargoyle_minds_weapons(u8 x)
{
    if (obj.hit_by[x] < HIT_BY_WEAPON) {
        if (rd(0xC842 + obj.state[x]) == 0 || (SEEN_PAGE(x) | obj.y_page[x]) != 0) return;
    }
    if (weapon_is_near(x)) goes_over_to(x, GARGOYLE_DODGES);
}

void gargoyle_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= GARGOYLE_FALLS || !(obj.traits[x] & DEAD)) return;
    obj.side[x] = 0;
    goes_over_to(x, GARGOYLE_FALLS);
}

void gargoyle_box_by_picture(u8 x)
{
    enum { FIRST_IN_FLIGHT = 0x59 };                         /* the pictures before it are of stone */

    if (obj.picture[x] < FIRST_IN_FLIGHT) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    takes_box(x, 0xCF61, rd(0xCF4A + (u8)(obj.picture[x] - FIRST_IN_FLIGHT)));
}

void gargoyle_set_up(u8 x)
{
    enum { STONE = 0x8D };

    object_set_up(x, NULL);
    obj.palette[x] = STONE;
}

void gargoyle_is_stone(u8 x)
{
    enum { DIES_WITH_OTHERS = 0x60 };                        /* obj.flags: with the boss, and of the rosary */

    if (only_a_statue[x] || distance_x(x, NULL) >= 0x74) return;
    obj.palette[x] = 0;
    obj.flags[x] |= DIES_WITH_OTHERS;
    obj.side[x] = 2;
    obj.state[x]++;
}

void gargoyle_wakes(u8 x)
{
    if (!animation_ended(x, 0xC92A)) return;
    attacks_in[x] = 0x20;
    obj.state[x]++;
}

/* Near the hero it hovers or glides, by chance. */
void gargoyle_chooses(u8 x)
{
    starts_over(x);
    obj.step[x] = 0;
    if (distance_x(x, NULL) < NEAR && distance_y(x) < NEAR) {
        random_next(NULL);
        obj.state[x] = rd(0xC977 + rd(0xC967 + (game.random & 15)));
        return;
    }
    obj.state[x] = GARGOYLE_COMES_CLOSER;
}

void gargoyle_hovers(u8 x)
{
    if (obj.step[x] == 0) {
        random_next(NULL);
        goes_on_for[x] = rd(0xC994 + (game.random & 3));
        starts_over(x);
        obj.step[x]++;
        return;
    }
    animate(x, 0xC9CE);
    gargoyle_waits_to_attack(x);
}

/* It has only so long for it, and then chooses again. */
void gargoyle_waits_to_attack(u8 x)
{
    if (--goes_on_for[x] == 0) {
        obj.state[x] = GARGOYLE_CHOOSES;
        return;
    }
    if (--attacks_in[x] != 0) return;
    random_next(NULL);
    attacks_in[x] = rd(0xC9D5 + (game.random & 3));
    goes_over_to(x, GARGOYLE_ATTACKS);
}

/* Past the hero, above or below, ever slower. There are eight ways, one after another. */
void gargoyle_glides(u8 x)
{
    if (obj.step[x] == 0) {
        u8 way = gargoyle_glides_so_far[x] & 7;
        glide_angle[x] = angle_to_hero(x) + rd(0xCA09 + way);
        goes_on_for[x] = rd(0xCA11 + way);
        set_pair(&glide_speed[x], &glide_speed_part[x], 0x0200);
        gargoyle_glides_so_far[x]++;
        obj.step[x]++;
        return;
    }
    animate(x, 0xCA53);
    flies_at(x, glide_angle[x], glide_speed[x] << 8 | glide_speed_part[x]);
    object_moves(x);
    if ((glide_speed[x] | glide_speed_part[x]) != 0) add_pair(&glide_speed[x], &glide_speed_part[x], -8);
    gargoyle_waits_to_attack(x);
}

void gargoyle_comes_closer(u8 x)
{
    enum { SPEEDS = 0xCAA7 };                                /* to the left or up; to the right or down */

    if (obj.step[x] == 0) {
        set_speed_x(x, 0);
        set_speed_y(x, 0);
        if (distance_x(x, NULL) >= NEAR) set_speed_x(x, nth(SPEEDS, way_to_hero(x) & TO_THE_RIGHT));
        if (distance_y(x) >= NEAR) set_speed_y(x, nth(SPEEDS, (way_to_hero(x) & BELOW) >> 1));
        goes_on_for[x] = 0x20;
        obj.step[x]++;
        return;
    }
    animate(x, 0xCA53);
    object_moves(x);
    if (--goes_on_for[x] == 0) obj.state[x] = GARGOYLE_CHOOSES;
}

/* ---- its attacks ---- */

enum { DIVES = 1, BREATHES = 4, SPITS = 7 };                 /* the steps they begin with */
enum { MOUTH_OPEN = 0x6C };                                  /* a picture */

void gargoyle_attacks(u8 x)
{
    /* 0 gargoyle_chooses_attack,
       1 gargoyle_starts_back, 2 gargoyle_draws_back, 3 gargoyle_dives,
       4 gargoyle_aims_beside_hero, 5 gargoyle_flies_beside_hero, 6 gargoyle_breathes_fire,
       7 gargoyle_starts_aside, 8 gargoyle_flies_aside, 9 gargoyle_spits_fireballs */
    run_nth(0xCAF1, obj.step[x], x);
}

/* At the hero's height it dives, above them it breathes fire; fireballs are for the rest, and one time in four. */
void gargoyle_chooses_attack(u8 x)
{
    random_next(NULL);
    if ((game.random & 3) != 0) {
        if (distance_y(x) < 0x18) {
            obj.step[x] = DIVES;
            return;
        }
        if (way_to_hero(x) & BELOW) {
            obj.step[x] = BREATHES;
            return;
        }
    }
    obj.step[x] = SPITS;
}

void gargoyle_has_attacked(u8 x)
{
    goes_over_to(x, GARGOYLE_CHOOSES);
}

void gargoyle_starts_back(u8 x)
{
    set_speed_x(x, nth(0xCB51, obj.left[x]));
    obj.step[x]++;
}

void gargoyle_draws_back(u8 x)
{
    object_moves_x(x);
    if (!animation_ended(x, 0xCB8C)) return;
    flies_at(x, angle_to_hero(x), 0x0300);
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
    starts_over(x);
    goes_on_for[x] = 0x38;
    obj.step[x]++;
}

void gargoyle_dives(u8 x)
{
    animate(x, 0xCBC7);
    object_moves(x);
    if (--goes_on_for[x] == 0) goes_over_to(x, GARGOYLE_HOVERS);
}

void gargoyle_aims_beside_hero(u8 x)
{
    SET16(tmp[8], nth(0xCC02, obj.left[x]));
    SET16(tmp[0xA], 0);
    flies_at(x, angle_to_hero_offset(x), 0x0140);
    goes_on_for[x] = 0x30;
    obj.step[x]++;
}

/* Until the hero is 32 to 47 pixels below it. */
void gargoyle_flies_beside_hero(u8 x)
{
    animate(x, 0xCC3D);
    object_moves(x);
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
    if (--goes_on_for[x] == 0) {
        gargoyle_has_attacked(x);
        return;
    }
    if (!(way_to_hero(x) & BELOW) || (distance_y(x) & 0xF0) != 0x20) return;
    starts_over(x);
    obj.step[x]++;
}

void gargoyle_breathes_fire(u8 x)
{
    bool ended;
    u8 breath;

    SET16(arg[0], 0xCC7A);
    bool changed = animate_step(x, NULL, &ended);
    if (ended) {
        gargoyle_has_attacked(x);
        return;
    }
    if (!changed || obj.picture[x] != MOUTH_OPEN) return;
    if (!free_slot_from_50(&breath)) {
        gargoyle_has_attacked(x);
        return;
    }
    object_make(BREATH, x, breath);
    obj.left[breath] = obj.left[x];
}

/* To a place at the screen's edge that it has its back to. */
void gargoyle_starts_aside(u8 x)
{
    SET16(tmp[8], rd(0xCCBD + obj.left[x]));
    SET16(tmp[0xA], 0x50);
    flies_at(x, angle_to_point(x), 0x0140);
    obj.step[x]++;
}

void gargoyle_flies_aside(u8 x)
{
    object_moves(x);
    if (!animation_ended(x, 0xCCE4) && obj.x[x] >= 0x10 && obj.x[x] < 0xF0) return;
    starts_over(x);
    obj.step[x]++;
}

void gargoyle_spits_fireballs(u8 x)
{
    enum { FIREBALLS = 7 };
    bool ended;
    u8 ball;

    SET16(arg[0], 0xCD25);
    bool changed = animate_step(x, NULL, &ended);
    if (ended) {
        goes_over_to(x, GARGOYLE_CHOOSES);
        return;
    }
    if (!changed || obj.picture[x] != MOUTH_OPEN) return;
    play_sound(0x25);
    for (u8 n = 0; n < FIREBALLS; n++) {
        if (!free_slot_from_30(&ball, NULL)) return;
        object_make(FIREBALL, x, ball);
        obj.left[ball] = obj.left[x];
        which_fireball[ball] = n;
    }
}

/* ---- out of a weapon's way ---- */

void gargoyle_dodges(u8 x)
{
    /* 0 gargoyle_leaves_weapon, 1 gargoyle_flies_off, 2 gargoyle_dodged */
    run_nth(0xCD7D, obj.step[x], x);
}

/* Away from it, up or down a little. (The middle of a weapon's box counts as 256 pixels too far to the right where
 * it is to the left of the weapon's place.) */
void gargoyle_leaves_weapon(u8 x)
{
    u8 weapon = weapon_slot[x];
    tmp[0] = obj.left[weapon] != 0 ? -obj.box_x[weapon] : obj.box_x[weapon];
    SET16(tmp[8], (obj.x_page[weapon] << 8 | obj.x[weapon]) + tmp[0]);
    SET16(tmp[0xA], obj.y_page[weapon] << 8 | obj.y[weapon]);
    u8 to_weapon = angle_to_point(x);
    random_next(NULL);
    flies_at(x, to_weapon + rd(0xCDD5 + (game.random & 1)), 0x0400);
    goes_on_for[x] = 0x14;
    obj.step[x]++;
}

void gargoyle_flies_off(u8 x)
{
    animate(x, 0xCDF3);
    object_moves(x);
    if (--goes_on_for[x] != 0) return;
    goes_on_for[x] = 0x14;
    obj.step[x]++;
}

void gargoyle_dodged(u8 x)
{
    if (--goes_on_for[x] != 0) return;
    starts_over(x);
    obj.state[x] = GARGOYLE_CHOOSES;
}

/* ---- its end, and the pedestal's ---- */

/* Eight times on the way down there are small flames, each time at another place. */
static void burns(u8 x, u8 frames_left, u16 times)
{
    for (u8 n = 0; n < FLAMES; n++) {
        if (frames_left == rd(times + n)) {
            gargoyle_small_flames(x, n);
            return;
        }
    }
}

void gargoyle_falls(u8 x)
{
    if (obj.step[x] == 0) {
        obj.picture[x] = 0x43;
        falls_for[x] = 0x40;
        obj.step[x]++;
        return;
    }
    gravity(x);
    object_moves_y(x);
    if (--falls_for[x] == 0) {
        object_clear(x);
        return;
    }
    burns(x, falls_for[x], 0xCE68);
}

/* (The table has how far up or down as well, but nobody looks.) */
void gargoyle_small_flames(u8 x, u8 y)
{
    u8 flames;

    game.self = x;
    game.other = y;
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    play_sound(0x18);
    obj.speed_x[flames] = rd(0xCE70 + (u8)(game.other << 1));
    object_moves(flames);
}

void pedestal_works(u8 x)
{
    /* 0 object_set_up, 1 pedestal_waits, 2 pedestal_falls */
    run_nth(0xB3E9, obj.state[x], x);
}

void pedestal_waits(u8 x)
{
    u8 food;

    pedestal_holds_statue(x);
    if (pedestal_statue[x] & CANNOT_BREAK || obj.hit_by[x] < HIT_BY_WEAPON) return;
    if (!free_slot_from_30(&food, NULL)) return;
    object_make(FOOD, x, food);
    obj.speed_y[food] = -5;
    cannot_be_hit[food] = 0x16;
    mark_gone(x);
    play_sound(0x91);
    pedestal_falls_for[x] = 0x40;
    obj.state[x]++;
}

/* As long as that is still of stone. */
void pedestal_holds_statue(u8 x)
{
    u8 statue = pedestal_statue[x] & ~CANNOT_BREAK;
    if (obj.kind[statue] != GARGOYLE || obj.state[statue] >= GARGOYLE_CHOOSES) return;
    copy_place(x, statue);
    if (obj.y_page[statue] != 0) {
        object_clear(statue);
        return;
    }
    obj.speed_y[statue] = -26;
    object_moves_y(statue);
}

void pedestal_falls(u8 x)
{
    pedestal_holds_statue(x);
    gravity(x);
    object_moves_y(x);
    if (--pedestal_falls_for[x] == 0) {
        object_clear(x);
        return;
    }
    burns(x, pedestal_falls_for[x], 0xB470);
}

/* ---- its fire ---- */

/* A jet that goes down at a slant and out again. */
void gargoyle_breath_works(u8 x)
{
    enum { FIRST_PICTURE = 0x70, LAST_BOX = 5 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        play_sound(0x26);
        return;
    }
    if (animation_ended(x, 0xCED6)) {
        object_clear(x);
        return;
    }
    u8 box = obj.picture[x] - FIRST_PICTURE;
    takes_box(x, 0xCF81, box < LAST_BOX ? box : LAST_BOX);
}

/* One of the seven, from the mouth on. */
void gargoyle_fireball_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        u8 side = obj.left[x];
        obj.speed_x[x] = rd(0xCF1D + side);
        obj.speed_y[x] = -24;
        object_moves(x);
        flies_at(x, rd(0xCF1F + side) + rd(0xCF21 + which_fireball[x]), 0x0140);
        return;
    }
    animate(x, 0xCF41);
    if ((SEEN_PAGE(x) | obj.y_page[x]) == 0) object_moves(x);
    else object_clear(x);
}
