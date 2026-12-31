/* Two things in the ship's hold that the hero can do something with. The steel beam under a pile of blocks can be
 * pushed to and fro at its ends; pushed far enough to the right it breaks through the floor. The large gray machine
 * deeper down breaks after enough hits and leaves an item. */
#include "objects.h"

/* ---- the beam ----
 *
 * It is three objects in slots one behind the other, the left end, the right end and the middle; what can be seen of it
 * is a picture of the background, one for each place it can be at. A push takes sixteen frames and moves it by 8
 * pixels. How far to the right it can go depends on the wall there, which is in the slot before the left end and can be
 * broken. */

enum { BEAM_END = 0xBB };                                    /* a kind, as in the room's list */
enum { LEFT_END, RIGHT_END };                                /* an end's obj.param */
enum { WAITS = 1, FALLS };                                   /* the middle's states */

#define pushed_for obj.timer                                 /* frames */
#define beam_at obj.v1                                       /* pushes to the right; the left end counts from 1 */
#define first_picture obj.v2

/* The middle. After the third push it is over nothing. */
void beam_middle_works(u8 x)
{
    enum { MIDDLE = 0x12 };                                  /* a picture */

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.picture[x] = MIDDLE;
        u8 left_end = x - 2;
        if (obj.kind[left_end] == BEAM_END) return;
        object_clear(left_end);
        object_make(BEAM_END, x, left_end);
        add_x(left_end, -80);
        return;
    case WAITS:
        if (beam_at[x] == 3) obj.state[x]++;
        return;
    case FALLS:
        gravity_to_limit(x);
        object_moves_y(x);
        if (obj.y_page[x] >= 2) obj.state[x]++;
    }
}

/* By the hero, who walks against it. */
static bool end_is_pushed(u8 x)
{
    enum { WALKS = 1 };                                      /* obj.state[HERO] */

    if ((way_to_hero(x) & 1) != obj.param[x] || distance_y(x) >= 0x10) return false;
    u8 distance = distance_x(x, NULL);
    return distance >= 0x46 && distance < 0x52 && obj.state[HERO] == WALKS;
}

static void pushes_right(u8 left)
{
    enum { FARTHEST = 0xD145, WALL_IS_GONE = 4 };            /* by the hits the wall has had; game.switches */

    u8 right = left + 1, middle = left + 2;
    u8 wall_hits = obj.timer[left - 1];
    if (game.switches & WALL_IS_GONE) wall_hits = 2;
    if (beam_at[left] >= rd(FARTHEST + wall_hits)) return;
    for (u8 part = left; part != (u8)(left + 3); part++) {
        beam_at[part]++;
        obj.speed_x[part] = 8;
    }
    obj.state[left]++;
    obj.state[right]++;
    object_moves_x(left);
    object_moves_x(right);
    object_moves_x(middle);
}

/* Once the middle has fallen the ends are apart, and only this one moves. */
static void pushes_left(u8 right)
{
    u8 left = right - 1, middle = right + 1;
    if (beam_at[right] == 0) return;
    beam_at[right]--;
    beam_at[middle]--;
    obj.speed_x[right] = -8;
    obj.speed_x[left] = -8;
    obj.speed_x[middle] = -8;
    obj.state[right]++;
    obj.state[left]++;
    if (obj.state[middle] >= FALLS) {
        object_moves_x(right);
        return;
    }
    beam_at[left]--;
    object_moves_x(left);
    object_moves_x(right);
    object_moves_x(middle);
}

/* An end: one state in which it can be pushed, and one, for a single frame, to draw the beam where it is then. */
void beam_end_works(u8 x)
{
    enum { FIRST_PICTURES = 0xD148, UNDER_BEAM = 0x0F };     /* for the two ends; a picture */

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        beam_at[x]++;
        first_picture[x] = rd(FIRST_PICTURES + obj.param[x]);
        draw_picture(first_picture[x] + 1, 0);
        return;
    case 1:
        if ((s8)SEEN_PAGE(x) < 0 && (SEEN_PAGE(x) != 0xFF || SEEN_LOW(x) < 0xC0)) return;
        draw_picture(first_picture[x] + beam_at[x], 0);
        if (end_is_pushed(x)) {
            if (++pushed_for[x] != 0x10) return;
            if (obj.param[x] == LEFT_END) pushes_right(x);
            else pushes_left(x);
        }
        pushed_for[x] = 0;
        return;
    default:
        if (obj.param[x] == LEFT_END) draw_picture(UNDER_BEAM, 0);
        draw_picture(first_picture[x] + beam_at[x], 0);
        obj.state[x]--;
    }
}

/* ---- the machine ---- */

#define hits_left obj.timer
#define explodes_for obj.v1                                  /* frames */
#define cannot_be_hit obj.v11                                /* for so many frames */

static void flies_to_pieces(u8 x)
{
    enum { EXPLOSION = 0x9E };                               /* a kind */
    enum { ITEMS = 0xD2B3 };                                 /* the kinds of eight */
    u8 explosion;

    if ((--explodes_for[x] & 0x0F) != 0) return;
    play_sound(0x4E);
    if (!free_slot_from_50(&explosion)) return;
    object_make(EXPLOSION, x, explosion);
    random_next(NULL);
    add_x(explosion, (game.random & 0x1F) - 0x10);
    random_next(NULL);
    add_y(explosion, (game.random & 0x1F) - 0x10);
    if (explodes_for[x] != 0) return;
    /* it is the item now, another one each time this is done in the stage */
    obj.kind[x] = rd(ITEMS + (game.stage_flag & 7));
    game.stage_flag++;
    obj.state[x] = 0;
    set_speed_x(x, 0x0100);
    set_speed_y(x, -0x0500);
    cannot_be_hit[x] = 0x16;
}

/* Every hit shakes chips off somewhere around its middle. The last one opens the way through it. */
static void takes_hits(u8 x)
{
    enum { HIT_BY_WEAPON = 5 };                              /* obj.hit_by, from here on */
    enum { EXPLOSION = 0x9E };                               /* a kind */
    enum { ROOM_PART = 0x62, WITHOUT_MACHINE = 0x13 };       /* level_grid */
    u8 explosion;

    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    play_sound(0x10);
    random_next(NULL);
    obj.speed_x[x] = (game.random & 0x1F) - 0x10;
    random_next(NULL);
    obj.speed_y[x] = (game.random & 0x1F) - 0x10;
    object_moves(x);
    hero_splash_drops(1, x);
    obj.speed_x[x] = -obj.speed_x[x];
    obj.speed_y[x] = -obj.speed_y[x];
    object_moves(x);
    cannot_be_hit[x] = 0x18;
    if (--hits_left[x] != 0) return;
    draw_picture(0, 0);
    level_grid[ROOM_PART] = WITHOUT_MACHINE;
    mark_gone(x);
    play_sound(0x4E);
    if (!free_slot_from_50(&explosion)) return;
    object_make(EXPLOSION, x, explosion);
    explodes_for[x] = 0x50;
    obj.state[x]++;
}

void engine_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        hits_left[x] = 16;
        return;
    case 1: takes_hits(x); return;
    default: flies_to_pieces(x);
    }
}
