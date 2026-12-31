/* The port's guests, heroes from another game (view.h), among those to choose from: who plays, who comes next, and how
 * they are shown on a file's page, beside Richter and Maria. None of it is the original's, and without any of them nothing
 * here is asked for anything. */
#include "file_menu.h"

u8 guests_ready;
u8 (*guest_stands)(int guest, int frames);
u8 player_asked = NO_PLAYER;
bool (*guest_says)(int guest, u8 what);

static bool is_ready(int guest) { return guest >= 0 && guest < GUESTS && guests_ready >> guest & 1; }

/* ---- who plays ---- */

u8 who_plays(void)
{
    if (game.character != 0) return PLAYS_MARIA;
    return is_ready(guest_plays - 1) ? PLAYS_GUEST + guest_plays - 1 : PLAYS_RICHTER;
}

void plays_now(u8 player)
{
    u8 guest = is_guest(player) ? player - PLAYS_GUEST + 1 : 0;
    game.character = player == PLAYS_MARIA;
    if (guest_plays != guest) guest_plays = guest;
}

/* Who can be chosen after `player`, or before (way -1). Richter always can. */
u8 next_player(u8 player, bool maria, int way)
{
    do player = (player + PLAYERS + way) % PLAYERS;
    while ((player == PLAYS_MARIA && !maria) || (is_guest(player) && !is_ready(player - PLAYS_GUEST)));
    return player;
}

/* ---- what they say ---- */

bool guest_speaks(u8 what)
{
    u8 player = who_plays();
    return is_guest(player) && guest_says && guest_says(player - PLAYS_GUEST, what);
}
void richter_says(u8 what)
{
    if (!guest_speaks(what)) play_sound(what);
}

/* ---- on a file's page ---- */

/* Richter and Maria are one object there, whose pictures have both; they move up a little for the others. Those stand
 * behind the two, and the one who is chosen in front. */
enum { PAIR = 0x33, PLATE = 0x34, IN_FRONT = 0x1F, BEHIND = 0x3F };  /* (and the slots before that one) */
enum { PAIR_MOVES = 8, ABOVE_PLATE = 31 };
#define pair_is_dark obj.v1[PAIR]
#define without_maria obj.v2[PAIR]
#define chosen_for obj.v3[PAIR]                               /* so many frames */
enum { LONG_AGO = 0xFF, SPEAKS_AT = 44 };
enum { FIGURES = 4, PALETTE_FOR_ALL = 0x80 };                 /* the menu's sheet; obj.palette */
enum { RICHTER_LIT = 2, RICHTER_DARK, MARIA_LIT, MARIA_DARK, PLATES };       /* the page's palettes */
enum { RICHTER_WAITS = 0x23 };                                /* a picture of the two */

/* where they stand, from the plate's middle: by how many there are; the first list is for a file without Maria */
static const s8 stands_at[2][GUESTS][GUESTS] = {
    {{14}, {14, -4}, {18, 2, -10}},
    {{18}, {22, -6}, {26, 10, -8}}
};

static int chosen_guest(void) { return (int)rd(FILE_HERO + game.file) - PLAYS_GUEST; }
bool file_page_guest_is_chosen(void) { return chosen_guest() >= 0; }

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

static void guests_stand(void)
{
    int chosen = chosen_guest(), plate = AT_X(PLATE), all = 0, nth = 0;
    without_maria = !file_has_maria(file_starts());
    set_x(PAIR, without_maria ? plate : plate - PAIR_MOVES);
    for (int guest = 0; guest < GUESTS; guest++) all += is_ready(guest);
    obj.picture[IN_FRONT] = 0;
    for (int guest = 0; guest < GUESTS; guest++) {
        u8 x = guest == chosen ? IN_FRONT : BEHIND - guest;
        obj.picture[BEHIND - guest] = 0;
        if (!is_ready(guest)) continue;
        set_x(x, plate + stands_at[!without_maria][all - 1][nth++]);
        obj.y[x] = obj.y[PLATE] - ABOVE_PLATE;
        obj.left[x] = AT_X(x) >= plate;                       /* towards the middle */
        obj.sheet[x] = GUEST_SHEET + guest;
        obj.palette[x] = PALETTE_FOR_ALL | (guest == chosen ? RICHTER_LIT : RICHTER_DARK);
        if (guest_stands) obj.picture[x] = guest_stands(guest, guest == chosen ? chosen_for : -1);
    }
}

/* ---- the plate with the name, which turns over ---- */

/* The game has an animation for each way between its two; so this goes as they do. */
static const u8 plates[PLAYS_GUEST][PLATES_OF_EACH] = {{0x38, 0x39, 0x41}, {0x3F, 0x40, 0x3E}};
enum { OLD = 0x40, NEW = 0x80 };                              /* (with one of those) */
static const struct { u8 frames, picture; } turning[] = {
    {6, OLD | PLATE_STRAIGHT}, {4, OLD | PLATE_LEAVES}, {2, 0x3A}, {1, 0x3B}, {1, 0x3C}, {2, 0x3D}, {4, NEW | PLATE_COMES}, {0, NEW | PLATE_STRAIGHT}
};
#define turn_step obj.v1[PLATE]                               /* 0: it doesn't; else the next one, counted from 1 */
#define turn_from obj.v2[PLATE]
#define turn_to obj.v3[PLATE]

static void plate_shows(u8 player, int which)
{
    bool own = is_guest(player);
    obj.picture[PLATE] = own ? plate_picture((player - PLAYS_GUEST) % GUESTS, which) : plates[player][which];
    obj.sheet[PLATE] = own ? PLATE_SHEET : FIGURES;
    obj.palette[PLATE] = own ? PALETTE_FOR_ALL | PLATES : 0;
}

static void plate_turns(void)
{
    if (turn_step == 0 || turn_step > sizeof turning / sizeof *turning || (obj.wait[PLATE] != 0 && --obj.wait[PLATE] != 0)) return;
    u8 step = turn_step - 1, picture = turning[step].picture;
    if (picture & (OLD | NEW)) {
        plate_shows(picture & OLD ? turn_from : turn_to, picture & 3);
    } else {
        plate_shows(PLAYS_RICHTER, PLATE_STRAIGHT);
        obj.picture[PLATE] = picture;                         /* (its edge has no name) */
    }
    obj.wait[PLATE] = turning[step].frames;
    turn_step = turning[step].frames != 0 ? turn_step + 1 : 0;
}

/* ---- for the page ---- */

/* The frame around PLAYER SELECT is one with STAGE SELECT's below. As long as a file has no STAGE SELECT it isn't shown,
 * for then Maria isn't free either, and there is no PLAYER SELECT. With guests there is: in one like GAME START's. */
enum { LOWER_SIGN = 0x2B, SIGN = 0x11, PLAYER_SELECT_Y = 0x70 };

static void clears_places(void)
{
    object_clear(IN_FRONT);
    for (int guest = 0; guest < GUESTS; guest++) object_clear(BEHIND - guest);
}

/* The light is on one of them: the two are dark, Richter in front. */
static void pair_gets_dark(void)
{
    pair_is_dark = true;
    obj.picture[PAIR] = RICHTER_WAITS;
}

/* It has just been put together. */
void file_page_guests_come(void)
{
    clears_places();
    if (obj.picture[LOWER_SIGN] == 0) {
        obj.picture[LOWER_SIGN] = SIGN;
        obj.y[LOWER_SIGN] = PLAYER_SELECT_Y;
    }
    turn_step = 0;
    pair_is_dark = false;
    if (file_page_guest_is_chosen()) {
        pair_gets_dark();
        obj.param[PAIR] = PLAYS_RICHTER;
        obj.timer[PAIR] = PLAYS_RICHTER;
        chosen_for = LONG_AGO;
        plate_shows(rd(FILE_HERO + game.file), PLATE_STRAIGHT);
    }
    guests_stand();
}

/* Another page, which they aren't on. */
void file_page_guests_leave(void) { clears_places(); }

/* In every frame of it. */
void file_page_guests_move(void)
{
    if (file_page_guest_is_chosen() && chosen_for != LONG_AGO && ++chosen_for == SPEAKS_AT &&
        !(guest_says && guest_says(chosen_guest(), SAYS_HERE)) && chosen_guest() == 0)
        play_sound(SAYS_HERE);                                /* (the first of them is a Richter too) */
    plate_turns();
    guests_stand();
}

/* PLAYER SELECT: the light goes over to a guest or away from one. (Between the other two the page does it itself.) */
void file_page_changes_hero(u8 before, u8 player)
{
    pair_is_dark = is_guest(player);
    turn_step = 0;
    if (!is_guest(player) && !is_guest(before)) {
        obj.sheet[PLATE] = FIGURES;
        obj.palette[PLATE] = 0;
        return;
    }
    turn_from = before;
    turn_to = player;
    turn_step = 1;
    obj.wait[PLATE] = 0;
    obj.timer[PLATE] = 0;                                     /* (the page's own turning is over) */
    if (is_guest(player)) {
        pair_gets_dark();
        chosen_for = 0;
    } else {
        obj.timer[PAIR] = player ^ 1;                         /* as if the light came from the other of the two */
    }
}

/* ---- */

/* Between frames the menu's memory may not be the one at hand: this is where it is. Those who are left stand as they are
 * put in the next frame; where none is left, nobody does that. */
void file_page_guests_go(void)
{
    enum { FILE_MENU = 4, MENU_BANK = 0x6A, FILES_N = 3 };
    if (game.mode != FILE_MENU || G->page[MENU_BANK] == NULL) return;
    bool here = obj.sheet[PLATE] == PLATE_SHEET || obj.sheet[IN_FRONT] >= GUEST_SHEET;
    for (int guest = 0; guest < GUESTS; guest++) here |= obj.sheet[BEHIND - guest] >= GUEST_SHEET;
    if (!here) return;
    u8 *heroes = G->page[MENU_BANK] + (FILE_HERO & 0x1FFF);
    bool gone = false;
    for (int file = 0; file < FILES_N; file++) {
        if (!is_guest(heroes[file]) || is_ready(heroes[file] - PLAYS_GUEST)) continue;
        heroes[file] = PLAYS_RICHTER;
        gone |= file == game.file;
    }
    if (gone) {                                               /* Richter is the chosen one */
        pair_is_dark = false;
        obj.picture[PAIR] = RICHTER_WAITS;
        obj.param[PAIR] = obj.timer[PAIR] = PLAYS_RICHTER;
        obj.anim_wait[PAIR] = obj.anim_at[PAIR] = 0;
        turn_step = 0;
        plate_shows(PLAYS_RICHTER, PLATE_STRAIGHT);
    }
    if (guests_ready != 0) return;
    obj.sheet[IN_FRONT] = obj.picture[IN_FRONT] = 0;
    for (int guest = 0; guest < GUESTS; guest++) obj.sheet[BEHIND - guest] = obj.picture[BEHIND - guest] = 0;
    set_x(PAIR, AT_X(PLATE));
    if (obj.sheet[PLATE] == PLATE_SHEET) plate_shows(PLAYS_RICHTER, PLATE_STRAIGHT);
}
