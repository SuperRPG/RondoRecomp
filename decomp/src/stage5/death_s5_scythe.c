/* Death on the ghost ship's masts in his second form (death_s5.c has the first): a skeleton in rags with a scythe
 * larger than he is. He glides toward the hero, slashes every now and then, and sends small sickles. A hit makes him
 * leap back; when that takes him over the end of the yard he soars up and dives back onto it. At a dagger or a cross
 * that comes near he whirls the scythe and conjures up six red stars, which fly after the hero.
 *
 * Beaten, he drops his head; the scythe flies up, comes down again and falls past him; blood spurts from his neck, and
 * he dissolves. The stage's orb is made of what was he. */
#include "death_s5.h"

#define next_slash obj.v2                                    /* frames */
#define sway_angle obj.v3
#define is_dissolving obj.v8
#define dots_gone obj.v10
#define on_right_half obj.hit                                /* where he is in the arena, the level's page 4: */
#define at_edge obj.weapon
enum { INSIDE, NEAR_EDGE, OUTSIDE };

/* obj.step */
enum { GLIDES = 1, SOARS_UP = 4, WHIRLS = 7, SLASHES };

enum { STANDING = 0x94, SLASHES_FROM = 0xA6, SLASHES_DOWN = 0xA7 };                /* pictures */

void death_s5_second_form(u8 x)
{
    death_s5_box_by_picture(x);
    /* 0 death_s5_lands, 1 death_s5_glides, 2 death_s5_is_hit, 3 death_s5_leaps_back, 4 death_s5_jumps_up,
       5 death_s5_is_up, 6 death_s5_dives, 7 death_s5_conjures_stars, 8 death_s5_lifts_scythe,
       9 death_s5_swings_scythe */
    run_nth(0xB922, obj.step[x], x);
}

/* He leaps back, and slashes sooner. */
void death_s5_is_hit(u8 x)
{
    enum { LEAPS_BACK = 0xBB87 };                            /* speeds, for left and right */

    next_slash[x] >>= 1;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    set_speed_x(x, nth(LEAPS_BACK, obj.left[x]));
    set_speed_y(x, -0x01C0);
    obj.step[x]++;
}

static void box_from(u8 x, u16 box)
{
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

void death_s5_box_by_picture(u8 x)
{
    box_from(x, 0xB958 + (u8)(obj.picture[x] - STANDING << 2));
}

/* ---- he comes down ---- */

/* The yard is only looked for once he is near it. */
bool death_s5_falls(u8 x)
{
    if (obj.y_page[x] == 0 && obj.y[x] >= 0x90) return fall_and_probe(4, x, NULL);
    gravity_to_limit(x);
    object_moves(x);
    return false;
}

void death_s5_lands(u8 x)
{
#define armor obj.act                                        /* which weapons hurt him how much (object_harm_by_hit) */
    enum { WORKS_AT_ANY_SPEED = 0x87 };                      /* obj.class: a slowed game doesn't slow him */
    if (!death_s5_falls(x)) return;
    object_clear(BLADE_SLOT);
    object_make(SCYTHE_REACH, x, BLADE_SLOT);
    object_clear(SHIELD_SLOT);
    object_make(SCYTHE_REACH, x, SHIELD_SLOT);
    obj.param[SHIELD_SLOT] = 1;
    armor[x] = 3;
    obj.side[x] = 2;
    obj.harm[x] = 2;
    obj.score[x] = 0x16;
    obj.class[x] = WORKS_AT_ANY_SPEED;
    sway_angle[x] = 0;
    next_slash[x] = 0x80;
    obj.step[x]++;
}

/* ---- he fights ---- */

void death_s5_glides(u8 x)
{
    if (next_slash[x] == 0) {
        next_slash[x] = 0x60;
        obj.step[x] = SLASHES;
        return;
    }
    next_slash[x]--;
    if (death_s5_sees_weapon()) {
        play_sound(0x46);
        animation_restarts(x);
        obj.step[x] = WHIRLS;
        return;
    }
    if (obj.hit_by[x] >= FIRST_WEAPON) {
        obj.step[x]++;
        return;
    }
    death_s5_sends_second_sickles(x);
    obj.left[x] = way_to_hero(x) & 1;
    animate(x, 0xBA6A);
    death_s5_steps(x);
}

/* Three at a time, and only every 48 frames. */
void death_s5_sends_second_sickles(u8 x)
{
    enum { SICKLES_NOW_END = 0x1B };
    if (next_sickle[x] != 0) {
        next_sickle[x]--;
        return;
    }
    next_sickle[x] = 0x30;
    u8 slot = free_among(SICKLES, SICKLES_NOW_END);
    if (slot == SICKLES_NOW_END) return;
    object_clear(slot);
    object_make(SICKLE, x, slot);
    obj.param[slot] = 1;
}

void death_s5_finds_edge(u8 x)
{
    enum { ARENA = 4, NEAR = 0x20 };                         /* a page of the level; pixels */
    u16 place = (obj.x_page[x] << 8 | obj.x[x]) + (layers.x_page[0] << 8 | layers.x[0]);
    u8 page = place >> 8, across = place;
    on_right_half[x] = page > ARENA || page == ARENA && across >= 0x80;
    bool near = page <= ARENA && across >= 0x100 - NEAR || page >= ARENA && across < NEAR;
    at_edge[x] = near ? NEAR_EDGE : page == ARENA ? INSIDE : OUTSIDE;
}

/* Toward the hero, back and forth a bit as he goes; at the arena's edge straight on. */
void death_s5_steps(u8 x)
{
    u16 speed = nth(0xBB48, obj.left[x]);
    if (at_edge[x] == INSIDE) {
        SET16(tmp[0], 0x0050);
        cosine_times(sway_angle[x]);
        sway_angle[x] += 2;
        speed += PTR(arg[4]);
    }
    set_speed_x(x, speed);
    fall_and_probe(4, x, NULL);
}

/* The unseen part of what he reaches has been hit by one of the two weapons that he fears. */
bool death_s5_sees_weapon(void)
{
    enum { AS_DAGGER = 6, AS_CROSS = 9 };                    /* as in weapons/weapons.h */
    return obj.hit_by[SHIELD_SLOT] == AS_DAGGER || obj.hit_by[SHIELD_SLOT] == AS_CROSS;
}

void death_s5_lifts_scythe(u8 x)
{
    play_sound(0x44);
    animation_restarts(x);
    obj.step[x]++;
}

void death_s5_swings_scythe(u8 x)
{
    if (animation_ended(x, 0xBC7C)) obj.step[x] = GLIDES;
}

/* A star each in the six slots, which say where it starts. */
void death_s5_conjures_stars(u8 x)
{
    enum { PENTAGRAM_IS_THERE = 2 };                         /* a place in the animation */
    bool ended;

    SET16(arg[0], 0xBCD6);
    bool next = animate_step(x, NULL, &ended);
    if (ended) {
        game.sprite_order = HE_IS_IN_FRONT;
        obj.step[x] = GLIDES;
        return;
    }
    if (!next || obj.anim_at[x] != PENTAGRAM_IS_THERE) return;
    game.sprite_order = HE_GOES_FIRST;
    for (u8 star = STARS; star < STARS_END; star++) {
        object_clear(star);
        object_make(STAR, x, star);
        obj.left[star] = obj.left[x];
        play_sound(0xE5);
    }
}

/* ---- thrown back, and up into the air when that is over the edge ---- */

void death_s5_leaps_back(u8 x)
{
    death_s5_finds_edge(x);
    if (at_edge[x] == OUTSIDE) {
        obj.step[x] = SOARS_UP;
        return;
    }
    animate(x, 0xBBBD);
    if (!fall_and_probe(4, x, NULL)) return;
    animation_restarts(x);
    obj.step[x] = GLIDES;
}

void death_s5_jumps_up(u8 x)
{
    enum { FLYING = 0x98 };                                  /* a picture */
    play_sound(0xE8);
    colors_animate(0xB0, 8);
    animation_restarts(x);
    set_speed_x(x, 0);
    set_speed_y(x, -0x0800);
    waits_for[x] = 0x20;
    obj.picture[x] = FLYING;
    obj.step[x]++;
}

void death_s5_is_up(u8 x)
{
    gravity_to_limit(x);
    object_moves(x);
    if (--waits_for[x] != 0) return;
    play_sound(0x45);
    set_speed_x(x, nth(0xBC27, on_right_half[x]));           /* back to the middle */
    set_speed_y(x, 0x0200);
    obj.step[x]++;
}

void death_s5_dives(u8 x)
{
    animate(x, 0xBC50);
    if (!death_s5_falls(x)) return;
    colors_animate(0xAF, 8);
    animation_restarts(x);
    obj.step[x] = GLIDES;
}

/* ---- his end ---- */

enum { NECK_BLEEDS = 3 };                                    /* a step */

void death_s5_dies(u8 x)
{
    /* 0 death_s5_is_beaten, 1 death_s5_loses_scythe, 2 death_s5_waits_for_scythe, 3 death_s5_bleeds,
       4 death_s5_dissolves */
    run_nth(0xBCF3, obj.step[x], x);
}

void death_s5_is_beaten(u8 x)
{
    play_sound(0xE6);
    obj.side[x] = 0;
    game.sprite_order = HE_GOES_FIRST;
    waits_for[x] = 0x40;
    obj.step[x]++;
}

/* What was the scythe's reach is his head and the scythe itself from here on. */
void death_s5_loses_scythe(u8 x)
{
    enum { WITHOUT_HEAD = 0x9C };                            /* a picture */
    if (!death_s5_falls(x)) return;
    obj.picture[x] = WITHOUT_HEAD;
    object_clear(BLADE_SLOT);
    object_make(HEAD, x, BLADE_SLOT);
    obj.left[BLADE_SLOT] = obj.left[x];
    object_clear(SHIELD_SLOT);
    object_make(GREAT_SCYTHE, x, SHIELD_SLOT);
    obj.step[x]++;
}

/* Until it has fallen past him. */
void death_s5_waits_for_scythe(u8 x)
{
    if (obj.y_page[SHIELD_SLOT] != 0 || obj.y[SHIELD_SLOT] <= obj.y[x]) return;
    animation_restarts(x);
    obj.step[x]++;
}

void death_s5_bleeds(u8 x)
{
    if (animation_ended(x, 0xBD97)) {
        is_dissolving[x] = 1;
        waits_for[x] = 0xB0;
        obj.step[x]++;
        return;
    }
    if (obj.anim_at[x] != 1 || (frames_seen[x] & 3) != 0) return;
    u8 blood = free_among(STARS, EFFECTS_END);
    if (blood == EFFECTS_END) return;
    object_make(BLOOD, x, blood);
    obj.left[blood] = obj.left[x];
    obj.param[blood] = 1;
}

#define first_cell spare[0]                                    /* of his picture, for death_s5_loses_dots */
#define cells_end spare[1]

void death_s5_dissolves(u8 x)
{
    first_cell = 0;
    cells_end = 14;
    death_s5_loses_dots(x);
    if (--waits_for[x] != 0) return;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.kind[x] = ORB;
    obj.state[x] = 0;
}

/* The same dot of all the cells each time, in an order that looks like chance. */
void death_s5_loses_dots(u8 x)
{
    enum { CELLS = 0xBE15 };                                 /* where they are in video RAM */
    if (frames_seen[x] & 1) return;
    dots_choose(dots_gone[x]);
    u8 cell = first_cell;
    do {
        SET16(bios.cl, nth(CELLS, cell));
        dots_clear();
    } while (++cell < cells_end);
    dots_gone[x] = dots_gone[x] + 0x13 & 0x3F;
}

/* It stays on his neck until the scythe has gone past, then it flies off. */
void death_s5_head_works(u8 x)
{
    if (obj.state[x] == 0) {
        death_s5_head_set_up(x);
        return;
    }
    if (obj.step[DEATH] < NECK_BLEEDS) return;
    obj.picture[x] = 0x12;
    gravity_to_limit(x);
    object_moves(x);
}

void death_s5_head_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = 1;
    set_speed_x(x, nth(0xBE55, obj.left[x]));
    obj.speed_y[x] = -6;
}

/* High up into the air, turning, and down again. */
void death_s5_scythe_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_y[x] = -10;
        return;
    }
    animate(x, 0xBE8C);
    gravity_to_limit(x);
    object_moves_y(x);
}

/* ---- the scythe's reach: two invisible objects where he is ---- */

/* The first is the blade, which hurts and moves with his pictures. The second is wide and hurts nobody: weapons hit
 * it, and so he knows of them (death_s5_sees_weapon). */
void death_s5_reach_works(u8 x)
{
#define is_shield obj.param
    enum { PICTURES = 8 };                                   /* from SLASHES_FROM on */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.side[x] = 0x82;
        if (is_shield[x] == 0) return;
        obj.side[x] = 1;
        obj.harm[x] = 0;
        obj.score[x] = 0;
        obj.box_w[x] = 0x30;
        obj.box_h[x] = 0x18;
        return;
    }
    copy_place(DEATH, x);
    obj.left[x] = obj.left[DEATH];
    if (is_shield[x] != 0) return;
    u8 n = obj.picture[DEATH] - SLASHES_FROM;
    if (n >= PICTURES) {
        obj.box_x[x] = 0;
        obj.box_y[x] = -0x34;
        obj.box_w[x] = 0x10;
        obj.box_h[x] = 0x0A;
        return;
    }
    box_from(x, 0xBF2F + (n << 2));
    obj.harm[x] = obj.picture[DEATH] == SLASHES_DOWN ? 3 : 2;
}

/* ---- the red stars ---- */

/* It flies out of the pentagram, then after the hero, as long as it is there. */
void death_s5_star_works(u8 x)
{
#define star_angle obj.timer
#define star_speed obj.v1
#define star_speed_part obj.v2
    u8 off;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        u16 start = 0xC275 + (u8)(x - STARS << 2);
        obj.speed_x[x] = rd(start);
        obj.speed_y[x] = rd(start + 1);
        star_angle[x] = rd(start + 2);
        if (obj.left[x] != 0) turn_speed_x(x);
        object_moves(x);
        star_speed[x] = 3;
        star_speed_part[x] = 0;
        return;
    }
    animate(x, 0xC314);
    u16 speed = star_speed[x] << 8 | star_speed_part[x];
    speed_by_angle(x, star_angle[x], speed);
    object_moves(x);
    star_angle[x] = angle_turns(star_angle[x], angle_to_hero(x), &off);
    bool aimed = (u8)(off + 8) < 16;
    set_pair(&star_speed[x], &star_speed_part[x], speed_by_aim(speed, aimed, 0x50, 0x03C0));
}
