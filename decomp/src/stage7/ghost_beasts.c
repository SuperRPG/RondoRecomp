/* The beasts that Shaft's ghost calls (shaft_ghost.c): what is left of the bosses of the first two stages.
 *
 * The wyvern, all bones, comes down from above on the right, flaps on the spot for a second, and then takes turns: it
 * breathes fire, which rains down on the floor and burns there, or dives at the hero; then it flies off. Its head and
 * its claws seize the hero and carry them along. It is eight objects: the body, before it the neck and the head,
 * behind it the two claws.
 *
 * The behemoth is only a horned skull with a red mane: the floor rumbles on the left, and it comes up out of it,
 * passes through the hall in a flat bow and goes down into the floor again. Neither of them minds being hit. */
#include "shaft_ghost.h"
#include "../level/rooms.h"

enum { HEAD = 0x11, NECK_END = 0x15, CLAWS = 0x17 };         /* slots: the head, the neck up to the body, two claws */
enum { WYVERN = 0x23, NECK, CLAW, FIRE };                    /* kinds */

/* ---- the wyvern ---- */

enum { FLAPS = 0xB901, HOLDS_WINGS = 0xB9EA };               /* pictures */

void bone_wyvern_works(u8 x)
{
    /* 0 bone_wyvern_set_up, 1 bone_wyvern_comes_down, 2 bone_wyvern_attacks */
    run_nth(0xB880, obj.state[x], x);
}

void bone_wyvern_set_up(u8 x)
{
    object_set_up(x, NULL);
    ghost_wyverns[GHOST]++;
    set_x(x, 0x00A0);
    set_y(x, -0x0060);
    set_speed_y(x, 0x0260);
    for (u8 slot = HEAD; slot <= NECK_END; slot++) make_in(slot, NECK, x);
    make_in(CLAWS, CLAW, x);
    make_in(CLAWS + 1, CLAW, x);
}

/* Slower and slower, until it stands in the air. */
void bone_wyvern_comes_down(u8 x)
{
    enum { SLOWER = 0x10 };

    bone_wyvern_neck_follows();
    animate(x, FLAPS);
    object_moves_y(x);
    if (obj.y_page[x] != 0) return;
    u16 speed = obj.speed_y[x] << 8 | obj.speed_y_part[x];
    add_speed_y(x, -SLOWER);
    if (speed >= SLOWER) return;
    play_sound(0x8F);
    obj.timer[x] = 0x40;
    obj.state[x]++;
}

void bone_wyvern_attacks(u8 x)
{
    bone_wyvern_neck_follows();
    /* 0 bone_wyvern_hovers, 1 bone_wyvern_dives, 2 bone_wyvern_draws_breath, 3 bone_wyvern_breathes_fire,
     * 4 bone_wyvern_leaves */
    run_nth(0xB97A, obj.step[x], x);
}

/* It aims below the hero, as it is drawn up again on its way. */
void bone_wyvern_hovers(u8 x)
{
    enum { DIVES = 1 };                                      /* a step; the next one is for the fire */

    animate(x, FLAPS);
    if (--obj.timer[x] != 0) return;
    set_speed_at(x, angle_beside_hero(x, 0, 0x40), 0x04C0);
    obj.timer[x] = 0x60;
    obj.step[x] = DIVES + (ghost_wyverns[GHOST] & 1);
}

void bone_wyvern_dives(u8 x)
{
    animate(x, HOLDS_WINGS);
    bone_wyvern_flies_off(x);
}

/* In a bow upwards, until it is above the screen. */
void bone_wyvern_flies_off(u8 x)
{
    object_moves(x);
    add_speed_y(x, -0x0020);
    if (obj.y_page[x] != 0 && (s8)obj.y[x] >= 0) object_clear(x);
}

void bone_wyvern_draws_breath(u8 x)
{
    play_sound(0x2A);
    obj.step[x]++;
}

void bone_wyvern_breathes_fire(u8 x)
{
    u8 fire;

    animate(x, HOLDS_WINGS);
    if ((obj.timer[x] & 7) == 0 && free_slot_from_30(&fire, NULL)) object_make(FIRE, x, fire);
    if (--obj.timer[x] != 0) return;
    set_speed_y(x, 0);
    obj.step[x]++;
}

void bone_wyvern_leaves(u8 x)
{
    animate(x, FLAPS);
    bone_wyvern_flies_off(x);
}

/* ---- its neck ---- */

#define neck_angle obj.timer                                 /* a bone: it swings around the one before it */

/* From the body to the head: each bone is put a little below the one before it, and to a place around that, by its
 * angle; half as far across as up and down. */
void bone_wyvern_neck_follows(void)
{
    enum { BY_PICTURE = 0xB95B, FIRST_PICTURE = 0x0C };      /* how high up on the body it begins */

    for (u8 bone = NECK_END; bone >= HEAD; bone--) {
        copy_place(bone + 1, bone);
        obj.speed_y[bone] = bone == NECK_END ? rd(BY_PICTURE + (u8)(obj.picture[BEAST] - FIRST_PICTURE)) : 8;
        object_moves_y(bone);
        set_speed_at(bone, neck_angle[bone], 0x0600);
        set_speed_x(bone, (s16)(obj.speed_x[bone] << 8 | obj.speed_x_part[bone]) >> 1);
        object_moves(bone);
    }
}

void bone_wyvern_neck_works(u8 x)
{
    if (obj.kind[BEAST] != WYVERN) {
        object_clear(x);
        return;
    }
    /* 0 bone_wyvern_neck_set_up, 1 next_state_after_v1, 2 bone_wyvern_neck_sways */
    run_nth(0xBA58, obj.state[x], x);
}

/* They begin to sway one after another. */
void bone_wyvern_neck_set_up(u8 x)
{
    enum { WAITS = 0xBA73, PICTURES = 0xBA78 };
    u8 bone = x - HEAD;

    object_set_up(x, NULL);
    obj.v1[x] = rd(WAITS + bone);
    obj.picture[x] = rd(PICTURES + bone);
}

void bone_wyvern_neck_sways(u8 x)
{
    neck_angle[x] += 2;
    if (x == HEAD) bone_wyvern_seizes_hero(x);
}

/* ---- its claws ---- */

#define has_hero obj.weapon                                  /* a claw, or the head */
#define hero_is_right obj.hit                                /* so far from it */
#define hero_is_below obj.v10

void bone_wyvern_claw_works(u8 x)
{
    if (obj.kind[BEAST] != WYVERN) {
        object_clear(x);
        return;
    }
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_y[x] = 0x23;                               /* so far below the body */
        return;
    }
    copy_place(BEAST, x);
    obj.speed_x[x] = rd(0xBB69 + (u8)(x - CLAWS));
    object_moves(x);
    bone_wyvern_seizes_hero(x);
}

static u8 a_pixel_nearer(u8 distance)
{
    enum { A_PIXEL = 0xBB6B };                               /* back, or forth */
    return distance == 0 ? 0 : distance + rd(A_PIXEL + (distance >> 7));
}

/* Whoever it touches is drawn to it, a pixel in each frame, and carried along; near the edges of the screen it lets
 * go. */
void bone_wyvern_seizes_hero(u8 x)
{
    enum { TOUCHES = 1, TOUCHES_END = 5 };                   /* obj.hit_by: the hero, not a weapon */
    enum { TOP = 0x20, LEFT_EDGE = 0x30, RIGHT_EDGE = 0xD0 };

    if (game.phase == PLAY_HERO_DIES) return;
    if (!has_hero[x]) {
        obj.side[x] = 2;
        if (obj.hit_by[x] < TOUCHES || obj.hit_by[x] >= TOUCHES_END) return;
        hero_is_right[x] = obj.x[HERO] - obj.x[x];
        hero_is_below[x] = obj.y[HERO] - obj.y[x];
        has_hero[x] = 1;
        return;
    }
    if (obj.y[x] < TOP || obj.x[x] < LEFT_EDGE || obj.x[x] >= RIGHT_EDGE) {
        obj.side[x] = 0;
        has_hero[x] = 0;
        return;
    }
    copy_place(x, HERO);
    obj.speed_x[HERO] = hero_is_right[x];
    obj.speed_y[HERO] = hero_is_below[x];
    object_moves(HERO);
    hero_is_right[x] = a_pixel_nearer(hero_is_right[x]);
    hero_is_below[x] = a_pixel_nearer(hero_is_below[x]);
    obj.speed_x[HERO] = obj.speed_x[BEAST];
    obj.speed_x_part[HERO] = obj.speed_x_part[BEAST];
    set_speed_y(HERO, -0x0100);
    hero_is_led(2, 0);
}

/* ---- its fire ---- */

void bone_wyvern_fire_works(u8 x)
{
    /* 0 bone_wyvern_fire_set_up, 1 bone_wyvern_fire_falls, 2 bone_wyvern_fire_goes_out */
    run_nth(0xBB7F, obj.state[x], x);
}

/* Out of its mouth, down, and mostly to the left. */
void bone_wyvern_fire_set_up(u8 x)
{
    object_set_up(x, NULL);
    copy_place(HEAD, x);
    obj.speed_x[x] = chance(4) - 3;
    random_next(NULL);
    obj.speed_x_part[x] = game.random;
    set_speed_y(x, 0x02C0);
}

void bone_wyvern_fire_falls(u8 x)
{
    enum { ON_FLOOR = 0xB8 };

    animate(x, 0xBBD7);
    object_moves(x);
    if (obj.y[x] < ON_FLOOR) return;
    obj.y[x] = ON_FLOOR;
    random_next(NULL);                                       /* (for nothing) */
    obj.timer[x] = 0x20;
    obj.palette[x] = 0x10;
    obj.side[x] = 0;
    obj.state[x]++;
}

void bone_wyvern_fire_goes_out(u8 x)
{
    animate(x, 0xBBD7);
    if (--obj.timer[x] == 0) object_clear(x);
}

/* ---- the behemoth ---- */

void ghost_behemoth_works(u8 x)
{
    /* 0 ghost_behemoth_set_up, 1 ghost_behemoth_rumbles, 2 ghost_behemoth_leaps */
    run_nth(0xB77C, obj.state[x], x);
}

/* Below the floor on the left. */
void ghost_behemoth_set_up(u8 x)
{
    object_set_up(x, NULL);
    floor_hides_from(FLOOR_FRONT);
    set_x(x, 0x0010);
    set_y(x, 0x00F6);
    obj.timer[x] = 0x40;
}

/* One in every fourth frame, with a sound (meant for fewer of them, perhaps: it asks for every sixteenth frame, too
 * late to matter). */
void ghost_behemoth_drop_flies_up(u8 x)
{
    enum { DROP = 0x9A };                                    /* a kind */
    u8 drop;
    bool found;

    if (obj.timer[x] & 3) return;
    play_sound(0x19);
    free_slot_from_30(&drop, &found);
    if (!found) return;
    object_make(DROP, x, drop);
    obj.y[drop] = 0xC2;
    obj.timer[drop] = 1;
    random_next(NULL);
    obj.v1[drop] = game.random & 7;
    random_next(NULL);
    obj.speed_x[drop] = (game.random & 0x1F) - 8;            /* so far to the side it begins */
    object_moves_x(drop);
    obj.speed_x[drop] = 0;
}

/* For a second drops fly up from the floor there. */
void ghost_behemoth_rumbles(u8 x)
{
    ghost_behemoth_drop_flies_up(x);
    if (--obj.timer[x] != 0) return;
    set_speed_x(x, 0x0200);
    set_speed_y(x, -0x0240);
    obj.state[x]++;
}

void ghost_behemoth_leaps(u8 x)
{
    if (animate(x, 0xB7FD) && obj.anim_at[x] == 3) play_sound(0x8E);
    object_moves(x);
    add_speed_y(x, 9);
    if (obj.y_page[x] == 0) return;
    floor_hides_nothing();
    object_clear(x);
}
