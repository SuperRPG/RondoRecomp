/* The water under the ghost ship and what moves in it: specks that drift by, bubbles that rise along the hull and fish
 * that swim by behind it. All of it goes up and down with the ship. Nothing here can be hit or hurts. */
#include "../level/rooms.h"
#include "objects.h"

enum { SPECK = 0xB1, BUBBLE = 0xB3, FISH = 0xB7 };           /* kinds, as in the rooms' lists */
enum { BEHIND_BACKGROUND = 0x80 };                           /* obj.behind */

/* The next picture; true at the end of the animation. */
#define which_animation obj.v2
bool sea_thing_animates(u8 x)
{
    return animation_ended(x, nth(0xDA62, which_animation[x]));
}

/* As far as the level has moved in this frame. */
void moves_up_and_down_with_ship(u8 x)
{
    add_y(x, (s8)layers.moved_y[0]);
}

/* ---- the specks: eight, in the slots from this one's on (objects/scenery.c has what they do) ---- */

void sea_specks_set_up(u8 x)
{
    enum { SPECKS = 8, PLACES = 0xD9D2 };

    u8 param = obj.param[x];
    for (u8 n = 0; n < SPECKS; n++) {
        u8 speck = x + n;
        object_clear(speck);
        obj.kind[speck] = SPECK;
        obj.y[speck] = 0x80;
        set_x(speck, nth(PLACES, n));
        obj.param[speck] = param;
        obj.x[speck] -= layers.x[0] & 0x0F;
    }
    sea_speck_works(x);
}

/* ---- the bubbles ---- */

#define next_in obj.timer                                    /* frames; for the fish too */
#define bubbles_sort obj.v1
#define bubbles_made obj.v2
#define made tmp[0]

/* Where they come from. obj.param: how long until the first, in the high digit, and their sort in the low one. */
void bubbles_come(u8 x)
{
    if (game.phase == PLAY_GOES_ON) return;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        next_in[x] = obj.param[x] & 0xF0;
        bubbles_sort[x] = obj.param[x] & 0x0F;
        return;
    }
    moves_up_and_down_with_ship(x);
    if (next_in[x] != 0) {
        next_in[x]--;
        return;
    }
    made = 0;
    bubble_leaves(x);
    if (made == 0) return;
    random_next(NULL);
    next_in[x] = (game.random & 0x0F) + 0x10;
    bubbles_made[x]++;
}

#define bubble_number obj.v3
#define bubble_sort obj.v4                                   /* odd: in front of the ship; 0: ends where the hull is */
#define sway_angle obj.timer
#define sway_angle_part obj.v1
#define sways_by_part obj.v5                                 /* the angle, in a frame */
#define sways_by obj.v6

void bubble_leaves(u8 x)
{
    u8 bubble;

    if (!free_slot_from_30(&bubble, NULL)) return;
    object_clear(bubble);
    object_make(BUBBLE, x, bubble);
    bubble_number[bubble] = bubbles_made[x];
    bubble_sort[bubble] = bubbles_sort[x];
    made++;
}

/* Eight kinds of them in turn: how large, how far to the side, how they sway. */
static void bubble_set_up(u8 x)
{
    enum { ANIMATIONS = 0xD962, PLACES = 0xD970, SWAYS = 0xD980 };

    object_set_up(x, NULL);
    if (!(bubble_sort[x] & 1)) obj.behind[x] = BEHIND_BACKGROUND;
    u8 n = bubble_number[x] & 7;
    which_animation[x] = rd(ANIMATIONS + n);
    obj.y[x] = 0xDC;
    add_x(x, nth(PLACES, n));
    set_pair(&sways_by[x], &sways_by_part[x], nth(SWAYS, n));
    sea_thing_animates(x);
}

static bool bubble_is_at_hull(u8 x)
{
    enum { SHAPES = 0x971A };

    SET16(tmp[0], obj.x[x]);
    int below = AT_Y(x) + 0x10;
    tmp[2] = below;
    tmp[1] = below >> 8;
    return tmp[1] == 0 && ground_shape_at(SHAPES, NULL) != 0;
}

static bool bubble_is_outside(u8 x)
{
    if ((s8)obj.y_page[x] < 0) return true;
    return SEEN_PAGE(x) != 0 && SEEN_LOW(x) >= 0x30 && SEEN_LOW(x) < 0xD0;
}

void bubble_works(u8 x)
{
    if (obj.state[x] == 0) {
        bubble_set_up(x);
        return;
    }
    if (bubble_sort[x] == 0 && bubble_is_at_hull(x)) {
        object_clear(x);
        return;
    }
    if ((bubble_sort[x] & 1) && obj.y_page[x] == 0 && obj.y[x] < 0x58) {               /* up at the hull */
        bubble_sort[x] = 0;
        obj.behind[x] = BEHIND_BACKGROUND;
    }
    if (bubble_is_outside(x)) {
        object_clear(x);
        return;
    }
    sea_thing_animates(x);
    set_speed_x(x, -0x0140);                                 /* the ship sails on */
    object_moves_x(x);
    moves_up_and_down_with_ship(x);
    SET16(tmp[0], 0x0020);
    sine_times(sway_angle[x]);
    set_speed_x(x, PTR(arg[4]));
    set_speed_y(x, -0x01C0);
    object_moves(x);
    add_pair(&sway_angle[x], &sway_angle_part[x], sways_by[x] << 8 | sways_by_part[x]);
}

/* ---- the fish: up to three at a time, in the slots behind the one that sends them ---- */

enum { NEXT_FISH_IN = 0xC0 };

void fish_s5_come(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        next_in[x] = NEXT_FISH_IN;
        return;
    }
    if (next_in[x] != 0) {
        next_in[x]--;
        return;
    }
    made = 0;
    fish_s5_joins(x);
    if (made != 0) next_in[x] = NEXT_FISH_IN;
}

void fish_s5_joins(u8 x)
{
    enum { FISHES = 3 };

    for (u8 n = 1; n <= FISHES; n++) {
        u8 fish = x + n;
        if (obj.kind[fish] != 0) continue;
        object_clear(fish);
        object_make(FISH, x, fish);
        made++;
        return;
    }
}

/* Half of them turn around once, after a few seconds. */
#define fish_way obj.step
enum { TO_THE_RIGHT = 1, WILL_TURN = 2 };
#define turns_in obj.timer                                   /* times through its animation */
enum { SWIMS, TURNS };                                       /* which_animation */

static void fish_set_up(u8 x)
{
    enum { SPEEDS = 0xD7F3, EDGES = 0xD7F7, FISH_SHEET = 6 };

    object_set_up(x, NULL);
    obj.behind[x] = BEHIND_BACKGROUND;
    random_next(NULL);
    turns_in[x] = (game.random & 3) + 0x10;
    random_next(NULL);
    fish_way[x] = game.random & 3;
    random_next(NULL);
    obj.y[x] = (game.random & 0x3F) + 0x99;
    u8 way = fish_way[x] & TO_THE_RIGHT;
    obj.left[x] = way;
    set_x(x, nth(EDGES, way));
    from_the_edge(x);
    set_speed_x(x, nth(SPEEDS, way));
    obj.sheet[x] = FISH_SHEET;
    sea_thing_animates(x);
}

static void fish_goes_on(u8 x)
{
    object_moves_x(x);
    moves_up_and_down_with_ship(x);
}

void fish_s5_works(u8 x)
{
    enum { TURNS_BY = 0xD7FB };                              /* what is added to the speed */

    switch (obj.state[x]) {
    case 0:
        fish_set_up(x);
        return;
    case 1:
        if (sea_thing_animates(x) && (fish_way[x] & WILL_TURN) && --turns_in[x] == 0) {
            which_animation[x]++;                            /* TURNS */
            obj.state[x]++;
        }
        fish_goes_on(x);
        return;
    default:
        if (sea_thing_animates(x)) {
            fish_way[x] = (fish_way[x] ^ TO_THE_RIGHT) & TO_THE_RIGHT;                 /* and won't turn again */
            obj.left[x] ^= 1;
            which_animation[x] = SWIMS;
            obj.state[x]--;
            return;
        }
        add_speed_x(x, nth(TURNS_BY, fish_way[x] & TO_THE_RIGHT));
        fish_goes_on(x);
    }
}
