/* The candle holder that hangs in the hall below the burning town and swings to and fro across it: a platform to ride
 * on. Each time the hero lands on it, it dips under their weight and loses a candle; the fourth time it breaks to
 * pieces. */
#include "objects.h"

enum { CANDLE = 0x4C, PIECE = 0x4D };                        /* kinds */
enum { FIRST_PIECE = 0x10, PIECES = 6 };                     /* slots */
enum { CARRIED_ACROSS = 0x10 };                              /* game.hero_flags */
enum { STAYS_ON_SCREEN = 1 };                                /* obj.flags */
enum { SHEET = 6 };

#define holder_angle obj.v1                                  /* a full turn: there and back */
#define holder_angle_part obj.timer
#define holder_home_page obj.v2                              /* where in the level it started */
#define holder_home obj.v3
#define holder_has_hero obj.v5
#define holder_dips_for obj.v6                               /* frames since the landing, from 1 */
#define holder_just_landed obj.v7
#define holder_had_hero obj.v8
#define holder_landings obj.v9

void chandelier_works(u8 x)
{
    enum { LANDINGS_IT_BEARS = 4 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = SHEET;
        obj.picture[x] = 1;
        set_pair(&holder_home_page[x], &holder_home[x], (layers.x_page[0] << 8 | layers.x[0]) + AT_X(x));
        return;
    }
    if (obj.anim_at[x] != 0) animate(x, 0xC64B);
    if (holder_landings[x] < LANDINGS_IT_BEARS) {
        chandelier_swings(x);
        bool level_moves = (layers.speed_x_part[0] | layers.speed_x[0]) != 0;
        if (!(obj.flags[x] & STAYS_ON_SCREEN) || !level_moves) object_moves_x(x);
        holder_just_landed[x] = 0;
        holder_had_hero[x] = holder_has_hero[x];
        chandelier_carries_hero(x);
        holder_just_landed[x] = holder_has_hero[x] & ~holder_had_hero[x];
        chandelier_dips(x);
        return;
    }
    for (u8 piece = FIRST_PIECE; piece < FIRST_PIECE + PIECES; piece++) {    /* (whatever was in these slots is gone) */
        object_clear(piece);
        chandelier_piece_made(PIECE, x, piece);
    }
    play_sound(0x19);
    object_clear(x);
}

/* One and a half steps a frame, and after a full turn exactly back to where it started. */
void chandelier_swings(u8 x)
{
    SET16(tmp[0], 0x00B0);
    cosine_times(holder_angle[x]);
    obj.speed_x[x] = arg[5];
    obj.speed_x_part[x] = arg[4];
    int angle = (holder_angle[x] << 8 | holder_angle_part[x]) + 0x0180;
    set_pair(&holder_angle[x], &holder_angle_part[x], angle);
    if (angle < 0x10000) return;
    holder_angle[x] = 0;
    holder_angle_part[x] = 0;
    obj.x_part[x] = 0;
    obj.speed_x[x] = holder_home[x] - (layers.x[0] + obj.x[x]);
    obj.speed_x_part[x] = 0;
}

/* While the hero stands still on it, it is they who scroll the level, so it has to stay where it is on the screen. */
void chandelier_carries_hero(u8 x)
{
    holder_has_hero[x] = 0;
    tmp[8] = 0x20;
    tmp[9] = 0x10;
    if (hero_lands_on(x)) {
        bool on_floor_too = (hero.ground[0] | hero.ground[1] | hero.ground[2]) != 0;
        if (on_floor_too) holder_had_hero[x] = 1;            /* they walk on, that is no landing */
        holder_has_hero[x] = 1;
        if ((obj.speed_x_part[HERO] | obj.speed_x[HERO]) == 0) {
            game.hero_flags |= CARRIED_ACROSS;
            game.carried_x_part = obj.speed_x_part[x];
            game.carried_x = obj.speed_x[x];
            obj.flags[x] |= STAYS_ON_SCREEN;
            return;
        }
    }
    obj.flags[x] &= ~STAYS_ON_SCREEN;
}

/* Down and up again, at heights of the screen. A landing with no free slot for the candle doesn't count. */
void chandelier_dips(u8 x)
{
    enum { HEIGHTS = 0xC7E6, DIPS_FOR = 0x10 };
    u8 candle;

    if (holder_dips_for[x] == DIPS_FOR) {
        holder_dips_for[x] = 0;
        return;
    }
    if (holder_dips_for[x] != 0) {
        obj.y[x] = rd(HEIGHTS + holder_dips_for[x]);
        holder_dips_for[x]++;
        return;
    }
    if (!holder_just_landed[x]) return;
    holder_dips_for[x]++;
    obj.anim_at[x] = 1;
    if (!free_slot_from_30(&candle, NULL)) return;
    holder_landings[x]++;
    chandelier_piece_made(CANDLE, x, candle);
}

void chandelier_piece_made(u8 kind, u8 x, u8 piece)
{
    obj.kind[piece] = kind;
    obj.y[piece] = obj.y[x];
    obj.x[piece] = obj.x[x];
    obj.x_page[piece] = obj.x_page[x];
}

/* ---- what falls from it ---- */

void chandelier_piece_falls(u8 x)
{
    add_speed_y(x, 0x28);
    object_moves(x);
    if (obj.y_page[x] == 1) object_clear(x);
}

void chandelier_candle_works(u8 x)
{
    if (obj.state[x] != 0) {
        chandelier_piece_falls(x);
        return;
    }
    object_set_up(x, NULL);
    obj.sheet[x] = SHEET;
    obj.picture[x] = 0x37;
}

void chandelier_piece_works(u8 x)
{
    enum { PICTURES = 0xC85E, SPEEDS_X = 0xC864, SPEEDS_Y = 0xC870 };

    if (obj.state[x] != 0) {
        chandelier_piece_falls(x);
        return;
    }
    object_set_up(x, NULL);
    obj.sheet[x] = SHEET;
    u8 piece = x - FIRST_PIECE;
    obj.picture[x] = rd(PICTURES + piece);
    set_speed_x(x, nth(SPEEDS_X, piece));
    set_speed_y(x, nth(SPEEDS_Y, piece));
}
