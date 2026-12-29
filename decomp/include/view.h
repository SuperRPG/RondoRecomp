/* A picture wider than the game's own 256 pixels. All zero: the game as it was, which is what check.c and
 * lockstep.c compare. */
#pragma once

#include "game.h"

typedef struct {
    bool on;
    bool scene;                      /* not a room but a story scene or a menu: only `left` and `right` count */
    int left, right;                 /* how far past the game's 256 pixels the room is shown now */
    int side_left, side_right;       /* and where the picture itself ends (past the room's walls it is black) */
    int riding;                      /* what goes with layer 1 is drawn this far over: the carriage, coming and going */
    bool arena;                      /* an open arena: the hero can go all over it, and the camera along, as far as: */
    int arena_left, arena_right;
    bool held;                       /* and it stands still in the picture (no longer once the fight is over), */
    int gone;                        /* the camera having gone this far */
    bool near;                       /* things are made where the 4:3 game makes them, not past the picture's edge */
} View;
extern View view;                    /* what the game goes by */
extern View view_drawn;              /* and what its sprites are made for: the same, but while a demo plays, which goes
                                      * as in 4:3, for the buttons pressed in it are from there */

/* The port's (tools/frontend/view.c). view_camera_moved: called when the camera has moved for the frame,
 * before anything is made, moved or drawn for where it is now, and as a room starts; sets `view`.
 * view_cell: the background map's entry at a pixel of the level, from the area's data; what the map in video
 * RAM doesn't hold. */
extern void (*view_camera_moved)(bool room_starts);
extern u16 (*view_cell)(int x, int y);

/* The port's too (smooth scrolling, tools/frontend/subpix.c): the building of the sprite table starts (-1), and
 * each object whose sprites come next. */
extern void (*sprites_come)(int slot);

/* And the port's for a Richter from another game (tools/frontend/symphony_moves.c): what the hero is drawn as, asked for
 * before his pieces, and before those of any object that has a picture of his (some scenes show one in his place).
 * False: as he is. `picture`: a picture of the port's own (runtime/pce/video.h, vdc_set_paint), with
 * its left edge and top so far from his place, and of his pieces only the whip's (or not even that); 0: his own pieces, in the other's colors. */
typedef struct { u16 picture; int x, y; bool without_whip; } HeroLook;
extern bool (*hero_looks)(u8 x, HeroLook *look);
/* what he does in this frame in place of his state's routine (hero/hero.c). False: that, then. */
extern bool (*hero_does)(void);
/* what his whip does in this frame, slot x, in place of whip_works (weapons/whip.c). False: that, then. */
extern bool (*hero_whips)(u8 x);
/* And the port's for the Run control (tools/frontend/game.h, game_apply_run): the hero has done his part of the frame, and
 * is moved next. */
extern void (*hero_did)(void);

/* One of the game's sounds, that the port wants to hear in the next frame. -1: none */
extern int port_sound;

/* Heroes from another game to choose beside Richter and Maria: the port's guests (tools/frontend/symphony.h). For the
 * game each of them is its own Richter, and game.character is 0 for them too; which of them plays is noted beside it. */
enum { GUESTS = 3 };
extern u8 guests_ready;                                /* a bit each: the port has them, and they can be chosen */
enum { PLAYS_RICHTER, PLAYS_MARIA, PLAYS_GUEST, PLAYERS = PLAYS_GUEST + GUESTS };      /* (the first of them) */
static inline bool is_guest(u8 player) { return player >= PLAYS_GUEST; }
#define guest_plays VIEW_RAM[VIEW_GUEST]               /* which of them plays, counted from 1; 0: none */
#define player_wanted VIEW_RAM[VIEW_GUEST + 1]         /* GAME OVER's PLAYER CHANGE: who comes next */
/* The port's own PLAYER CHANGE, from the menu on its pause screen: who plays next, from the stage's start */
enum { NO_PLAYER = 0xFF };
extern u8 player_asked;
u8 who_plays(void);                                    /* scenes/guests.c */
void plays_now(u8 player);
u8 next_player(u8 player, bool maria, int way);
/* Pictures of the port's own as objects have them: these sheets have each guest's, and the last one the plates with
 * their names. obj.picture is the number. `look`: as above. */
enum { GUEST_SHEET = 0x7C, PLATE_SHEET = GUEST_SHEET + GUESTS };
extern bool (*port_picture)(u8 sheet, u8 picture, bool left, HeroLook *look);
/* A plate: straight, and tilted away and towards us as it turns over */
enum { PLATE_STRAIGHT, PLATE_LEAVES, PLATE_COMES, PLATES_OF_EACH };
static inline u8 plate_picture(int guest, int which) { return 1 + guest * PLATES_OF_EACH + which; }
/* What Richter says: these are the sounds, but for the last two, where he is silent. A guest has a voice of their own.
 * guest_says, the port's: false: the guest has nothing to say there, and it is Richter who is heard. */
enum { SAYS_HURT = 0x62, SAYS_THROWN, SAYS_DEAD, SAYS_CRASH, SAYS_HERE = 0x79,       /* SAYS_HERE: chosen, on a file's page */
       SAYS_NOTHING = 0, SAYS_CURSED };                                              /* (he strikes) */
extern bool (*guest_says)(int guest, u8 what);
void richter_says(u8 what);
bool guest_speaks(u8 what);                            /* only a guest does */
/* What a guest looks like on a file's page, so many frames after they have been chosen; -1: they aren't. */
extern u8 (*guest_stands)(int guest, int frames);
/* That page has Richter and Maria as one object, which a guest takes the light from: is it that object, and the palette
 * one of its pieces has then. False: it isn't shown (Maria hasn't been freed). */
bool file_page_has_pair(u8 x);
bool file_page_shows_piece(u8 usual, u8 *palette);
/* Before a frame, from the port: whoever is on such a page and can't be chosen any more goes. */
void file_page_guests_go(void);

/* What the wide picture has to remember goes with the save states: work RAM the game leaves alone. */
#define VIEW_RAM (&ram[0x0600])
enum {                                                 /* whose they are */
    VIEW_REACH = 0,                                    /* objects/spawn.c */
    VIEW_HITS = 0x10,                                  /* objects/hits.c */
    VIEW_GUEST = 0x2C,                                 /* who plays: above */
    VIEW_ROOM = 0x30,                                  /* tools/frontend/widescreen.c */
    VIEW_LAYERS = 0x50,                                /* level/layers.c */
    VIEW_WAITING = 0x70,                               /* objects/spawn.c */
    VIEW_RAM_SIZE = 0x90
};
#define LAYERS_AHEAD ((int *)&VIEW_RAM[VIEW_LAYERS])   /* the eight layers', in 256ths of a pixel */

/* The slots an object needs beside its own, and where it can go when that is taken (objects/parts.c). BY_SIXTEENS: to one
 * with the same low four bits. */
enum Goes { ANYWHERE, NOWHERE, BY_SIXTEENS, WITH_ITS_PARTNER };
typedef struct { u8 before, after, goes; } Parts;
Parts parts_of(u8 kind, u8 param);
bool slot_is_kept(u8 slot);

/* What the game moves round from one side of its screen to the other, every so many pixels (objects/scenery.c): the
 * next ones round are shown too, up to a place in the level. */
typedef struct { u8 kind; int every, end; } Round;
extern Round rounds[0x58];           /* by slot; one that isn't of that kind any more is no longer meant */
void goes_round_until(u8 x, int every, int level_end);
#define goes_round(x, every) goes_round_until(x, every, 0x7FFF)

/* an object's place on the game's screen, which starts at 0, 0 */
#define AT_X(i) ((s16)(obj.x_page[i] << 8 | obj.x[i]))
#define AT_Y(x) ((s16)(obj.y_page[x] << 8 | obj.y[x]))

/* An object's X as the picture shows it, for code that asks whether it is on the screen (config/wide.tsv): what
 * is beside the game's 256 pixels but in the picture counts as at their nearer edge, what is outside the
 * picture as that far past them. */
QUICK s16 seen_at(int x)
{
    if (x < 0) return x >= -view.left ? 0 : x + view.left;
    if (x >= 256) return x < 256 + view.right ? 255 : x - view.right;
    return x;
}
#define SEEN_PAGE(x) ((u8)(seen_at(AT_X(x)) >> 8))
#define SEEN_LOW(x) ((u8)seen_at(AT_X(x)))

/* The object was put just past the screen's edge, to come in from there (config/wide.tsv): past the picture's. */
#define from_the_edge(i) from_the_edge_(&obj.x_page[i], &obj.x[i])
QUICK void from_the_edge_(u8 *page, u8 *low)
{
    int at = (s16)(*page << 8 | *low);
    if (at >= -64 && at < 0) at -= view.left;
    else if (at >= 256 && at < 256 + 64) at += view.right;
    else return;
    *page = at >> 8;
    *low = at;
}

/* The game works on things up to 64 pixels past its screen. Those further out, there for the wide picture only, take
 * no time from it (game.h, accesses): put it back to what it was before them. */
#define is_beyond_the_game(x) (AT_X(x) < -64 || AT_X(x) >= 256 + 64)
#define beyond_the_game(x) (view.on && is_beyond_the_game(x))

/* Is it past the picture's sides? In 4:3: is its X outside the 256 pixels, as the game asks with X's high byte. */
QUICK bool out_of_sight(int x) { return x < -view.left || x >= 256 + view.right; }
