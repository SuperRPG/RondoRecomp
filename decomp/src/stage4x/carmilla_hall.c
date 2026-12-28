/* The room of Carmilla and Laura (the end of stage 4'; carmilla.c, laura.c): the pillars of its arcade, which the hero
 * walks behind, more pillars far away in the arches, and tall candelabra that weapons knock over. */
#include "objects.h"

enum { CANDLE_PIECE = 0xA4, FAR_PILLAR = 0xA6 };             /* kinds */
enum { FLAME = 0x9B };

/* ---- the pillars ---- */

enum { BEHIND_BACKGROUND = 0xC0 };

/* As the room starts: it puts the hero behind the background's pillars, and one of the far pillars at every half
 * screen, in the slots after its own. */
void far_pillars_set_up(u8 x)
{
    enum { PILLARS = 4 };
    obj.behind[HERO] = BEHIND_BACKGROUND;
    object_set_up(x, NULL);
    mark_gone(x);
    for (u8 n = 0; n < PILLARS; n++) {
        u8 pillar = x + 1 + n;
        object_make(FAR_PILLAR, x, pillar);
        obj.x_page[pillar] += n >> 1;
        if (n & 1) obj.x[pillar] |= 0x80;
    }
    object_clear(x);
}

/* It goes by at 7/8 of the level's speed. */
void far_pillar_works(u8 x)
{
#define pillar_x obj.timer                                   /* its place when the camera is at the room's start, */
#define pillar_page obj.v1                                   /* and the page */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        pillar_x[x] = obj.x[x];
        pillar_page[x] = obj.x_page[x];
        return;
    }
    int camera = layers.x_page[0] << 8 | layers.x[0];
    set_x(x, (pillar_page[x] << 8 | pillar_x[x]) + ((camera & 0x1FF) >> 3) - camera);
}

/* An invisible object at the door: once the hero is through, they are in front of everything again. */
void arcade_end_works(u8 x)
{
    enum { THROUGH_A_DOOR = 3 };                             /* game.leaving */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (game.leaving != THROUGH_A_DOOR) return;
    obj.behind[HERO] = 0;
    object_clear(x);
}

/* ---- a candelabrum as tall as the hero ---- */

/* A weapon breaks it: its foot turns into the item that was in it (obj.param), its head flies off in four pieces. */
void tall_candle_works(u8 x)
{
#define item_inside obj.param
#define cannot_be_hit obj.v11
    enum { FIRST_WEAPON = 5, PIECES = 4 };
    u8 flame;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.hit_by[x] < FIRST_WEAPON) return;
    mark_gone(x);
    play_sound(0x12);
    obj.kind[x] = item_inside[x];
    cannot_be_hit[x] = 0x10;
    obj.state[x] = 0;
    obj.y[x] -= 0x28;
    obj.picture[x] = 0;
    if (!free_slot_from_50(&flame)) return;
    object_make(FLAME, x, flame);
    for (u8 n = 0; n < PIECES; n++) {
        tmp[0] = n;
        tall_candle_sheds_piece(x);
    }
}

/* Piece tmp[0], each with a picture and a speed of its own. (Its height makes up for what the candelabrum has just
 * been moved by.) */
void tall_candle_sheds_piece(u8 x)
{
    enum { FIRST_PICTURE = 3 };
    u8 piece;

    if (!free_slot_from_20(&piece)) return;
    object_make(CANDLE_PIECE, x, piece);
    obj.y[piece] += 0x28;
    obj.param[piece] = FIRST_PICTURE + tmp[0];
    set_speed_x(piece, nth(0xB18A, tmp[0]));
    set_speed_y(piece, nth(0xB192, tmp[0]));
}

/* It falls, away from the hero. */
void tall_candle_piece_works(u8 x)
{
    if (obj.state[x] != 0) {
        gravity_to_limit(x);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.picture[x] = obj.param[x];
    if (!(way_to_hero(x) & 1)) return;                       /* they are to the left */
    obj.left[x] = 1;
    obj.speed_x_part[x] ^= 0xFF;
    obj.speed_x[x] ^= 0xFF;
}
