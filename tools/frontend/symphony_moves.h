/* What the files that move Symphony's heroes share: symphony_moves.c, for all of them, and symphony_richter.c,
 * symphony_maria.c and symphony_alucard.c. See symphony_moves.c. */
#pragma once
#include "symphony.h"                /* (before the game's names for its RAM, which are common words) */
#include "symphony_acts.h"

#include "pce/state.h"
#include "pce/video.h"

#include "../../decomp/src/weapons/weapons.h"

enum { MINE = 0x80 };
enum { NOTHING };                    /* me.doing; what else there is each file has for itself */
enum { SHADES = 7, SHADE_EVERY = 3, SHADE_LASTS = SHADES * SHADE_EVERY };

/* goes with save states; all 0: nothing */
typedef struct {
    uint8_t doing, act, step;        /* what (each file has its own list; 0: nothing); the pictures, and how far in them the hero is */
    uint8_t fresh, over;             /* the act has just been started; its last picture has been shown for its time */
    uint16_t wait;                   /* frames the picture stays */
    uint8_t picture, like;           /* and the game's own that stands for it */
    uint8_t state;                   /* obj.state while he does it */
    uint8_t raw, taps;               /* the pad itself, and what has just been pressed on it */
    uint8_t fast;                    /* jumped out of a run */
    uint8_t may_flip, no_flight, bumped;     /* a jump: straight up; its height isn't his to choose; the ceiling was hit */
    uint8_t ledge;                   /* frames in which a jump is still possible after the ground has gone */
    uint8_t tap_left, tap_wait;      /* the last way he walked, and frames to tap it again for a run */
    uint8_t run_for;
    uint8_t dash_step, dash_wait, rise_step, rise_wait;      /* how much of a command is in, and time for the next of it */
    uint8_t time;
    uint8_t body, body_rests, body_hit;      /* he strikes with himself; not just now, having hit something; he has */
    int16_t from_y;                  /* where a jump began */
    uint8_t shade_wait, shade_next, last_frame, room;
    struct { int16_t x, y; uint8_t picture, left, age, behind; } shade[SHADES];
} SymphonyMe;
extern SymphonyMe me;

/* a shot that flies */
enum { SY_SHOTS = 3 };
enum { SY_GOES_THROUGH = 1, SY_ENDS_WITH_ACT = 2 };          /* flags: a hit doesn't end it; its last picture does */
typedef struct {
    uint8_t act, step, wait;         /* how it looks (counted from 1; 0: there is none) */
    uint8_t left, lasts, flags, half_w, half_h;
    int32_t x, y;                    /* in the level, in 256ths of a pixel */
    int16_t speed_x, speed_y;
} SymphonyShot;
/* and what only some of them need: each file says what for */
typedef struct {
    uint8_t who;                     /* guest_plays, whose all this is */
    uint8_t room, blade;
    uint8_t jumps;                   /* how many in the air */
    uint8_t held;                    /* frames II has been held */
    uint8_t command[8], command_wait[8];
    uint8_t picture;                 /* of the hero's, in place of the one that stands for the game's; for this frame */
    uint8_t what, time;
    uint8_t charged;                 /* let go of, and not used yet: how strong */
    uint8_t tapped;                  /* frames the Run control has been down */
    uint8_t for_later[8];
    SymphonyShot shot[SY_SHOTS];
} SymphonyMore;
extern SymphonyMore more;

/* what differs from hero to hero */
typedef struct {
    const u8 *stands_for;            /* a picture for each of the game's Richter, by its number; 0: none (sy_looks) */
    int stands_for_n;
    void (*reads_pad)(void);         /* commands */
    bool (*takes_over)(void);        /* the game has just put its Richter into one of the five states: true: it is ours now */
    void (*goes_on)(void);           /* a frame of what the hero does */
    void (*always)(void);            /* a frame, whatever the hero does; NULL: nothing */
    void (*shown)(void);             /* the hero's picture is the one for this frame: what goes with it; NULL: nothing */
    void (*lands)(u8 foot);          /* the feet touch the ground */
    bool (*leaves_shadows)(void);
    bool (*whips)(u8 x);             /* a frame of the whip where the game strikes with it itself (on stairs); NULL: it is one */
    bool without_whip;               /* the whip in the hand isn't drawn */
} SymphonyMoves;
extern const SymphonyMoves RICHTER_MOVES, MARIA_MOVES, ALUCARD_MOVES;
extern int sy_who;                   /* enum SymphonyHero */
extern bool sy_run_held;             /* the Run control */

/* obj.step of the game's own Richter, his pictures by what they show, and acts */
enum { ON_FOOT = 0, STRIKING = 1, SLIDING = 2, GOING_DOWN = 3, GETTING_UP = 4 };
enum { LIKE_STANDING = 0x01, LIKE_WALKING = 0x04, LIKE_CROUCHING = 0x0E, LIKE_JUMPING = 0x12, LIKE_ROLLED_UP = 0x14,
       LIKE_FLIPPING = 0x54, LIKE_LOOKING_UP = 0x47 };
enum { ACT_JUMP = 2, ACT_JUMP_UP = 0x0A };

bool sy_mine(void);
void sy_does(u8 doing, u8 state, u8 step, u8 act, u8 like);
void sy_goes_to_step(u8 step);
void sy_next_picture(void);
void sy_gives_back(void);
bool sy_meets_wall(void);
void sy_body_ends(void);
void sy_body_has_hit(void);
void sy_body_strikes(int ahead, int down, u8 half_w, u8 half_h);
void sy_blade(u8 picture, int ahead, int down, u8 half_w, u8 half_h);
void sy_blade_away(void);
bool sy_can_shoot(void);             /* not all are out */
bool sy_shoots(u8 act, int ahead, int down, int speed, int speed_down, u8 half_w, u8 half_h, u8 lasts, u8 flags);
bool sy_command(int n, const u8 *ways, int count, int time);
void sy_forget_command(int n);
bool sy_on_ground(int slope);
bool sy_comes_down(void);
bool sy_hits_ceiling(int free);
/* symphony_voice.c: the hero says that (enum SymphonyVoice), or, with a blow, a grunt or nothing; and what a guest says
 * where the game's Richter would speak (view.h) */
void sy_says(int what);
void sy_grunts(void);
bool symphony_guest_says(int guest, u8 what);
/* The game counts a jump two frames after it was pressed, they at once. */
static inline bool sy_taps_jump(void) { return me.taps & I; }

/* ---- speed ---- */

static inline int speed_x(void) { return (s16)(obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO]); }
static inline int speed_y(void) { return (s16)(obj.speed_y[HERO] << 8 | obj.speed_y_part[HERO]); }
static inline void forward(int speed) { set_speed_x(HERO, obj.left[HERO] ? -speed : speed); }
static inline void slows(int by)
{
    int v = speed_x();
    set_speed_x(HERO, v > by ? v - by : v < -by ? v + by : 0);
}
static inline int far(int speed) { return speed < 0 ? -speed : speed; }

/* The side he is to go to, and he faces it. False: none. */
static inline bool faces_way(void)
{
    if (!(game.pad & SIDES)) return false;
    obj.left[HERO] = !(game.pad & RIGHT);
    return true;
}
static inline bool holds_back(void) { return game.pad & (obj.left[HERO] ? RIGHT : LEFT); }
static inline bool holds_forward(void) { return game.pad & (obj.left[HERO] ? LEFT : RIGHT); }
