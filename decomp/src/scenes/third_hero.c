/* The port's third hero (view.h) among those to choose from: who plays, who comes next, and how he is shown on a file's
 * page, beside Richter and Maria. None of it is the original's, and without him nothing here is asked for anything. */
#include "file_menu.h"

bool third_hero_ready;
u8 (*third_hero_stands)(int frames);
u8 player_asked = NO_PLAYER;

/* ---- who plays ---- */

u8 who_plays(void)
{
    if (game.character != 0) return PLAYS_MARIA;
    return third_hero != 0 && third_hero_ready ? PLAYS_THIRD : PLAYS_RICHTER;
}

void plays_now(u8 player)
{
    game.character = player == PLAYS_MARIA;
    if (third_hero != (player == PLAYS_THIRD)) third_hero = player == PLAYS_THIRD;
}

/* Who can be chosen after `player`, or before (way -1). Richter always can. */
u8 next_player(u8 player, bool maria, int way)
{
    do player = (player + PLAYERS + way) % PLAYERS;
    while ((player == PLAYS_MARIA && !maria) || (player == PLAYS_THIRD && !third_hero_ready));
    return player;
}

/* ---- on a file's page ---- */

/* Richter and Maria are one object there, whose pictures have both; they move up a little for him. He is behind Maria,
 * and in front of her when he is the one chosen. */
enum { PAIR = 0x33, PLATE = 0x34, IN_FRONT = 0x1F, BEHIND = 0x3F };
enum { PAIR_MOVES = 8, HIS_X = 18, HIS_X_FOR_TWO = 14, ABOVE_PLATE = 31 };
#define pair_is_dark obj.v1[PAIR]
#define without_maria obj.v2[PAIR]
#define chosen_for obj.v3[PAIR]                               /* so many frames */
enum { LONG_AGO = 0xFF, SPEAKS_AT = 44, RICHTERS_VOICE = 0x79 };
enum { FIGURES = 4, PALETTE_FOR_ALL = 0x80 };                 /* the menu's sheet; obj.palette */
enum { RICHTER_LIT = 2, RICHTER_DARK, MARIA_LIT, MARIA_DARK, PLATES };       /* the page's palettes */
enum { RICHTER_WAITS = 0x23 };                                /* a picture of the two */

bool file_page_third_is_chosen(void) { return rd(FILE_HERO + game.file) == PLAYS_THIRD; }

bool file_page_has_pair(u8 x)
{
    enum { FILE_MENU = 4 };
    return x == PAIR && game.mode == FILE_MENU && obj.sheet[x] == FIGURES;
}

bool file_page_shows_piece(u8 usual, u8 *palette)
{
    if (without_maria && (usual == MARIA_LIT || usual == MARIA_DARK)) return false;
    bool lit = usual == RICHTER_LIT || usual == MARIA_LIT;
    *palette = usual + (lit && pair_is_dark);
    return true;
}

static void third_stands(void)
{
    bool chosen = file_page_third_is_chosen();
    u8 x = chosen ? IN_FRONT : BEHIND;
    int plate = AT_X(PLATE);
    without_maria = !file_has_maria(file_starts());
    set_x(PAIR, without_maria ? plate : plate - PAIR_MOVES);
    obj.picture[IN_FRONT] = 0;
    obj.picture[BEHIND] = 0;
    set_x(x, plate + (without_maria ? HIS_X_FOR_TWO : HIS_X));
    obj.y[x] = obj.y[PLATE] - ABOVE_PLATE;
    obj.left[x] = 1;                                          /* towards them */
    obj.sheet[x] = PORT_SHEET;
    obj.palette[x] = PALETTE_FOR_ALL | (chosen ? RICHTER_LIT : RICHTER_DARK);
    if (third_hero_stands) obj.picture[x] = third_hero_stands(chosen ? chosen_for : -1);
}

/* ---- the plate with the name, which turns over ---- */

/* The game has an animation for each way between its two; so this goes as they do. */
enum { NAME, LEAVES, COMES, OF_EACH };                        /* straight, tilted away, tilted towards us */
static const u8 plates[PLAYERS][OF_EACH] = {{0x38, 0x39, 0x41}, {0x3F, 0x40, 0x3E}, {THIRD_PLATE, THIRD_PLATE_LEAVES, THIRD_PLATE_COMES}};
enum { OLD = 0x40, NEW = 0x80 };                              /* (with one of those) */
static const struct { u8 frames, picture; } turning[] = {
    {6, OLD | NAME}, {4, OLD | LEAVES}, {2, 0x3A}, {1, 0x3B}, {1, 0x3C}, {2, 0x3D}, {4, NEW | COMES}, {0, NEW | NAME}
};
#define turn_step obj.v1[PLATE]                               /* 0: it doesn't; else the next one, counted from 1 */
#define turn_from obj.v2[PLATE]
#define turn_to obj.v3[PLATE]

static void plate_shows(u8 picture)
{
    bool his = picture >= THIRD_PLATE;
    obj.picture[PLATE] = picture;
    obj.sheet[PLATE] = his ? PORT_SHEET : FIGURES;
    obj.palette[PLATE] = his ? PALETTE_FOR_ALL | PLATES : 0;
}

static void plate_turns(void)
{
    if (turn_step == 0 || turn_step > sizeof turning / sizeof *turning || (obj.wait[PLATE] != 0 && --obj.wait[PLATE] != 0)) return;
    u8 step = turn_step - 1, picture = turning[step].picture;
    plate_shows(picture & OLD ? plates[turn_from % PLAYERS][picture & 3] : picture & NEW ? plates[turn_to % PLAYERS][picture & 3] : picture);
    obj.wait[PLATE] = turning[step].frames;
    turn_step = turning[step].frames != 0 ? turn_step + 1 : 0;
}

/* ---- for the page ---- */

/* The frame around PLAYER SELECT is one with STAGE SELECT's below. As long as a file has no STAGE SELECT it isn't shown,
 * for then Maria isn't free either, and there is no PLAYER SELECT. With him there is: in one like GAME START's. */
enum { LOWER_SIGN = 0x2B, SIGN = 0x11, PLAYER_SELECT_Y = 0x70 };

/* It has just been put together. */
void file_page_third_starts(void)
{
    object_clear(IN_FRONT);
    object_clear(BEHIND);
    if (obj.picture[LOWER_SIGN] == 0) {
        obj.picture[LOWER_SIGN] = SIGN;
        obj.y[LOWER_SIGN] = PLAYER_SELECT_Y;
    }
    turn_step = 0;
    pair_is_dark = file_page_third_is_chosen();
    if (pair_is_dark) {
        obj.param[PAIR] = PLAYS_RICHTER;
        obj.timer[PAIR] = PLAYS_RICHTER;
        obj.picture[PAIR] = RICHTER_WAITS;
        chosen_for = LONG_AGO;
        plate_shows(THIRD_PLATE);
    }
    third_stands();
}

/* Another page, which he isn't on. */
void file_page_third_leaves(void)
{
    object_clear(IN_FRONT);
    object_clear(BEHIND);
}

/* In every frame of it. */
void file_page_third_moves(void)
{
    if (file_page_third_is_chosen() && chosen_for != LONG_AGO && ++chosen_for == SPEAKS_AT) play_sound(RICHTERS_VOICE);
    plate_turns();
    third_stands();
}

/* PLAYER SELECT: the light goes over to him or away from him. (Between the other two the page does it itself.) */
void file_page_changes_hero(u8 before, u8 player)
{
    pair_is_dark = player == PLAYS_THIRD;
    turn_step = 0;
    if (player != PLAYS_THIRD && before != PLAYS_THIRD) {
        obj.sheet[PLATE] = FIGURES;
        obj.palette[PLATE] = 0;
        return;
    }
    turn_from = before;
    turn_to = player;
    turn_step = 1;
    obj.wait[PLATE] = 0;
    obj.timer[PLATE] = 0;                                     /* (the page's own turning is over) */
    if (player == PLAYS_THIRD) {
        obj.picture[PAIR] = RICHTER_WAITS;
        chosen_for = 0;
    } else {
        obj.timer[PAIR] = player ^ 1;                         /* as if the light came from the other of the two */
    }
}
