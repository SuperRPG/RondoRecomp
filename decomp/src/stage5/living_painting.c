/* The haunted portrait at the end of the ship's hold. When the hero comes to it the way back closes and it comes off
 * the wall. From then on it circles around the place where it hung, wider and wider, and turns all the time, now its
 * face and now its back to the screen. A hit throws it back; it comes again at once. If it gets over the hero, it has
 * caught them, however much life they have: the one in the portrait holds up a card with the hero on it and tears it to
 * pieces. Beaten, it breaks into squares. The thorns on the door behind it (ship_scenery.c) wait for that. */
#include "../hero/hero.h"
#include "objects.h"

enum { CARD_SHARD = 0xBE, PAINTING_PIECE = 0xBF, CENTER = 0xC0 };                      /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { TEARS_HERO_UP = 4, FALLS_TO_PIECES };                 /* its last states */
enum { FIRST_SHARD = 0x10, SHARDS_END = 0x19, CENTER_SLOT = 0x1F, FIRST_PIECE = 0x20, PIECES_END = 0x32 }; /* slots */

#define angle obj.timer
#define radius obj.v1
#define radius_part obj.v2
#define frames_left obj.v3
#define hero_was_right obj.v4                                /* of it, when it was hit */

static void animation_from_start(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void acts(u8 x, u8 state)
{
    obj.state[x] = state;
    obj.step[x] = 0;
}

void painting_works(u8 x)
{
    painting_catches_hero(x);
    painting_dies_when_beaten(x);
    /* 0 painting_set_up, 1 painting_wakes, 2 painting_circles, 3 painting_recoils, 4 painting_tears_hero_up,
     * 5 painting_falls_to_pieces */
    run_nth(0xC403, obj.state[x], x);
}

void painting_catches_hero(u8 x)
{
    if (obj.state[x] >= TEARS_HERO_UP || distance_x(x, NULL) >= 8 || distance_y(x) >= 0x20) return;
    play_sound(0xD7);
    animation_from_start(x);
    acts(x, TEARS_HERO_UP);
}

void painting_dies_when_beaten(u8 x)
{
    enum { FACE = 1 };                                       /* a picture */

    if (obj.state[x] >= FALLS_TO_PIECES || !(obj.traits[x] & DEAD)) return;
    obj.side[x] = 0;
    frames_left[x] = 0x60;
    obj.picture[x] = FACE;
    acts(x, FALLS_TO_PIECES);
}

void painting_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(CENTER_SLOT);
    object_make(CENTER, x, CENTER_SLOT);
}

/* ---- it wakes ---- */

void painting_wakes(u8 x)
{
    /* 0 painting_locks_room, 1 painting_comes_alive */
    run_nth(0xC47C, obj.step[x], x);
}

/* The hero is there. Maria's card has pictures of its own. */
void painting_locks_room(u8 x)
{
    enum { ROOM_PAGE = 7 };

    if (layers.x_page[0] != ROOM_PAGE) return;
    layers.first_page[0] = ROOM_PAGE;
    tiles_put(0x86, 5);
    if (game.character != 0) tiles_put(0x87, 4);
    colors_animate(0x8A, 5);
    game.doors_locked = 1;
    obj.step[x]++;
}

void painting_comes_alive(u8 x)
{
    if (!animation_ended(x, 0xC4C9)) return;
    obj.side[x] = 2;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- it circles ---- */

/* Half as high as wide. */
void painting_circles(u8 x)
{
    enum { WIDEST = 0x78, HIT_BY_WEAPON = 5 };               /* obj.hit_by, from here on */

    if (radius[x] < WIDEST) add_pair(&radius[x], &radius_part[x], 0x40);
    animate(x, 0xC54D);
    copy_place(CENTER_SLOT, x);
    tmp[0] = radius_part[x];
    tmp[1] = radius[x];
    set_speed_by_angle(angle[x], x);
    set_speed_y(x, (s16)(obj.speed_y[x] << 8 | obj.speed_y_part[x]) >> 1);
    object_moves(x);
    angle[x]--;
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    obj.side[x] = 0;
    animation_from_start(x);
    obj.state[x]++;
    obj.step[x] = 0;
}

/* Away from the hero, slower and slower, and back. */
void painting_recoils(u8 x)
{
    enum { SPEEDS = 0xC5B9, BRAKES = 0xC5EC };               /* for the hero on the left and on the right */

    animate(x, 0xC5F0);
    if (obj.step[x] == 0) {
        hero_was_right[x] = way_to_hero(x) & 1;
        set_speed_x(x, nth(SPEEDS, hero_was_right[x]));
        frames_left[x] = 0x40;
        obj.step[x]++;
        return;
    }
    object_moves_x(x);
    add_speed_x(x, nth(BRAKES, hero_was_right[x]));
    if (--frames_left[x] != 0) return;
    obj.side[x] = 2;
    animation_from_start(x);
    obj.state[x]--;
}

/* ---- it has the hero ---- */

/* They can't be seen or do anything. As the card is torn they are put far below the floor, and die of having fallen. */
void painting_tears_hero_up(u8 x)
{
    enum { CARD_IS_TORN = 0x13 };                            /* where the animation is then */
    bool ended;

    if (obj.step[x] != 0) return;
    obj.picture[HERO] = 0;
    hero.in_scene = 2;
    scripted_for[HERO] = 3;
    scripted_pad[HERO] = 0;
    copy_place(x, HERO);
    SET16(arg[0], 0xC695);
    bool next_picture = animate_step(x, NULL, &ended);
    if (ended) {
        obj.step[x]++;
        return;
    }
    if (!next_picture || obj.anim_at[x] != CARD_IS_TORN) return;
    for (u8 shard = FIRST_SHARD; shard < SHARDS_END; shard++) {
        object_clear(shard);
        object_make(CARD_SHARD, x, shard);
    }
    set_y(HERO, 0x0180);
}

/* A shard of the card: they fly off to all sides and fall. */
void card_shard_works(u8 x)
{
    enum { PLACES = 0xC739, SPEEDS = 0xC75D };               /* across and down for each: from the middle; then */

    if (obj.state[x] != 0) {
        animate(x, 0xC792);
        gravity_to_limit(x);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    u8 its = (u8)(x - FIRST_SHARD) << 2;
    set_speed_x(x, rd16(PLACES + its));
    set_speed_y(x, rd16(PLACES + 2 + its));
    object_moves(x);
    set_speed_x(x, rd16(SPEEDS + its));
    set_speed_y(x, rd16(SPEEDS + 2 + its));
}

/* ---- it is beaten ---- */

void painting_falls_to_pieces(u8 x)
{
    if (--frames_left[x] != 0) return;
    for (u8 piece = FIRST_PIECE; piece < PIECES_END; piece++) {
        object_clear(piece);
        object_make(PAINTING_PIECE, x, piece);
    }
    object_clear(x);
    object_clear(x + 1);
}

/* A piece of it. They drop one after another. */
void painting_piece_works(u8 x)
{
    enum { FIRST_PICTURE = 0x29 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        u8 n = x - FIRST_PIECE;
        obj.timer[x] = (n << 3) + 0x10;
        obj.picture[x] = n + FIRST_PICTURE;
    } else if (obj.timer[x] != 0) {
        obj.timer[x]--;
    } else {
        gravity_to_limit(x);
        object_moves_y(x);
    }
}

/* ---- what it circles around: it can't be seen, and is only a place that moves with the ship ---- */

void painting_center_works(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
}
