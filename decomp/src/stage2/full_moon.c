/* The full moon (stage 2): the hero leaves the ruined hall by a landing high up on its outside. As soon as they are
 * out, the landing breaks off behind them piece by piece. In front of the moon stands a pillar, and on the pillar a
 * man. He turns into a wolf there, howls, and leaps out of the picture while the pillar goes to pieces; then he comes
 * down as the boss (werewolf.c). Whoever has seen that once in this stage gets it much shorter. */
#include "../level/rooms.h"

enum { WEREWOLF = 0x20, LANDING_PIECE = 0x25, PILLAR_PIECE = 0x28 };     /* kinds */
enum { WOLF_SLOT = 0x10, PIECES_SLOT = 0x16, PILLAR_SLOT = 0x3E };
enum { RUINED_HALL = 0 };                                    /* game.room */
enum { SEEN_BEFORE = 1 };                                    /* game.stage_flag */
#define hero_is_out layers.y_high[0]                 /* the pillar sets it, the others wait for it */

/* ---- the moon ---- */

/* Its picture is obj.param. With 4 it is another thing, which no room seems to have: at the hero's place, and to be
 * seen only while they are in the middle of the screen. */
void night_moon_works(u8 x)
{
    enum { AT_HERO = 4 };
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = obj.param[x];
    }
    bool ends = game.room != RUINED_HALL;
    if (obj.param[x] == AT_HERO) {
        if (game.wiped_out == 1) {
            ends = true;
        } else {
            obj.y[x] = obj.y[HERO];
            obj.x[x] = obj.x[HERO];
            obj.picture[x] = obj.x[x] >= 0x70 && obj.x[x] < 0x90 ? AT_HERO : 0;
        }
    }
    if (ends) object_clear(x);
}

/* ---- the pillar ---- */

/* Seen from the hall it is part of what goes by behind; once the hero is outside it stands before the moon. */
void night_pillar_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = 2;
        obj.sheet[x] = 6;
        return;
    }
    if (obj.state[x] != 1 || game.room == RUINED_HALL) return;
    hero_is_out = 1;
    obj.picture[x] = 0x46;
    obj.sheet[x] = 7;
    obj.x[x] = 0x80;
    obj.y[x] = 0x58;
    obj.state[x]++;
}

#define piece_number obj.timer
#define piece_falls_for obj.v1                               /* frames */
enum { PIECE_PICTURES = 0x47 };

void night_pillar_breaks(void)
{
    for (u8 n = 0; n < 3; n++) {
        u8 piece = PIECES_SLOT + n;
        object_clear(piece);
        object_make(PILLAR_PIECE, PILLAR_SLOT, piece);
        obj.sheet[piece] = 7;
        piece_number[piece] = n;
        obj.picture[piece] = n + PIECE_PICTURES;
    }
    object_clear(PILLAR_SLOT);
}

void night_pillar_piece_works(u8 x)
{
    /* 0 night_pillar_piece_set_up, 1 next_state_with_v1_30, 2 night_pillar_piece_falls */
    run_nth(0xACF6, obj.state[x], x);
}

void night_pillar_piece_set_up(u8 x)
{
    object_set_up(x, NULL);
    set_speed_x(x, nth(0xAD21, piece_number[x]));
    piece_falls_for[x] = rd(0xAD29 + piece_number[x]);
    obj.picture[x] = piece_number[x] + PIECE_PICTURES;
}

/* Every other frame it isn't drawn. */
void night_pillar_piece_falls(u8 x)
{
    add_speed_y(x, 8);
    object_moves(x);
    obj.picture[x] = game.frame & 1 ? piece_number[x] + PIECE_PICTURES : 0;
    if (--piece_falls_for[x] == 0) object_clear(x);
}

/* ---- the landing ---- */

#define landing_pieces obj.param                             /* so many are gone */

void night_landing_works(u8 x)
{
    /* 0 night_landing_set_up, 1 night_landing_waits, 2 night_landing_crumbles */
    run_nth(0xAB16, obj.state[x], x);
}

void night_landing_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = -16;
}

void night_landing_waits(u8 x)
{
    if (hero_is_out) obj.state[x]++;
}

/* Four pieces, from right to left, twice a second. */
void night_landing_crumbles(u8 x)
{
    u8 piece;
    if ((game.frame & 0x1F) != 0) return;
    draw_picture(landing_pieces[x], 0);
    if (free_slot_from_30(&piece, NULL)) object_make(LANDING_PIECE, x, piece);
    object_moves(x);
    if (++landing_pieces[x] >= 4) object_clear(x);
}

void night_landing_piece_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    animate(x, 0xAB72);
    gravity(x);
    object_moves(x);
}

/* ---- the man ---- */

#define howls_in obj.timer                                   /* every other frame */
#define has_howled obj.v1

void night_man_works(u8 x)
{
    /* 0 object_set_up, 1 night_man_stands, 2 night_man_changes, 3 night_man_jumps_off, 4 night_man_is_werewolf */
    run_nth(0xAB91, obj.state[x], x);
}

void night_man_stands(u8 x)
{
    obj.picture[x] = obj.x[x] < 0xC0 ? 0x25 : 0;
    if (!hero_is_out) return;
    howls_in[x] = 0xC0;
    obj.state[x]++;
}

void night_man_changes(u8 x)
{
    enum { CHANGES = 0xAC31, CHANGES_QUICKLY = 0xACAE };
    if (!(game.frame & 1) && !has_howled[x] && --howls_in[x] == 0) {
        has_howled[x] = 1;
        play_sound(0x99);
    }
    if (!animation_ended(x, game.stage_flag ? CHANGES_QUICKLY : CHANGES)) return;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    game.stage_flag = SEEN_BEFORE;
    night_pillar_breaks();
    obj.speed_y[x] = -4;
    obj.state[x]++;
}

/* Up, out of the picture. */
void night_man_jumps_off(u8 x)
{
    animate(x, 0xACB2);
    object_moves_y(x);
    if (obj.y_page[x] != 0 && obj.y[x] < 0xC0) obj.state[x]++;
}

void night_man_is_werewolf(u8 x)
{
    tiles_put(0x83, 4);
    object_make(WEREWOLF, x, WOLF_SLOT);
    object_clear(x);
}

/* ---- and what gives the place other colors when the hero comes from the other way, stage 2' ---- */

void night_colors_by_way(u8 x)
{
    enum { FROM_STAGE_2X = 5 };
    object_set_up(x, NULL);
    if (game.stage_asked == FROM_STAGE_2X) colors_animate(0x92, 5);
    object_clear(x);
}
