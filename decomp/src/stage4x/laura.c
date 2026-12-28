/* Laura, Carmilla's sister, the second of the two at the end of stage 4'. She sits on a chair until Carmilla
 * (carmilla.c) has been hit once, then gets up and walks about in her long red dress. A hero she touches is embraced
 * and loses a heart every 16 frames until they shake her off by pressing buttons eight times; nothing else hurts them,
 * and nothing hurts her.
 *
 * When Carmilla is dead the next hit makes her throw the dress off, and she fights with what is left of the sisters'
 * life: she hops up to the hero and kicks, or leaps over them in a somersault. In the end she lies there and
 * dissolves, and the stage's orb appears.
 *
 * Also here: her chair and its two halves, her dress, and the hearts.
 *
 * obj.left, for her: she faces right, and goes there. */
#include "carmilla.h"

enum { CHAIR = 0xAD, CHAIR_PIECE, STOLEN_HEART, DRESS, SMALL_HEART = 0x83 };       /* kinds */
enum { CHAIR_SLOT = 0x51, CHAIR_PIECES = 0x52, CHAIR_FLAME = 0x54, DRESS_SLOT = 0x11 };

enum { ACTS = 0xC585 };                                      /* her animations by number (act_s4x_goes_on) */
#define her_act obj.timer                                    /* which of them */
enum {
    ACT_WALKS, ACT_DUCKS, ACT_KICKS, ACT_SOMERSAULT, ACT_THROWN_BACK = 5, ACT_RISES, ACT_LIES, ACT_KICK_LANDS,
    ACT_LEAVES_CHAIR = 0x0A, ACT_RUNS, ACT_TURNS, ACT_PUSHES, ACT_HOPS, ACT_LANDS
};

enum {                                                       /* obj.state */
    WALKING = 3, RUNNING, TURNING, DRAINING, PUSHED_AWAY, EMBRACING,
    LEAPING_BACK, HOPPING, SOMERSAULT, KICKING, IS_HURT, DYING                                 /* without her dress */
};
enum { MAY_BE_HIT = 0xBBB0 };                                /* by state: 1 for those in which weapons hurt her */
enum { FULL_BAR = 0x5C };
enum { ON_LEDGE = 0x9A };                                    /* obj.y[HERO] there: at the left, she can't reach it */

#define pushes_left obj.v2                                   /* buttons to press until she lets go */
#define cannot_be_hit obj.v11

static void act_starts(u8 x, u8 act)
{
    her_act[x] = act;
    act_s4x_starts(x, ACTS);
}

static bool act_ends(u8 x)
{
    bool ended;
    act_s4x_goes_on(x, ACTS, &ended);
    return ended;
}

static void faces_hero(u8 x)
{
    obj.left[x] = way_to_hero(x) & 1;
}

static void speed_ahead(u8 x, int speed)
{
    set_speed_x(x, -speed);
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* ---- her frame ---- */

void laura_works(u8 x)
{
    laura_may_be_beaten(x);
    laura_may_be_hurt(x);
    laura_does_state(x);
    if (rd(MAY_BE_HIT + obj.state[x]) != 0) laura_box_by_picture(x);
}

void laura_does_state(u8 x)
{
    /* 0 laura_set_up, 1 laura_sits, 2 laura_gets_up, 3 laura_walks, 4 laura_runs_to_hero, 5 laura_turns_round,
       6 laura_drains_hearts, 7 laura_is_pushed_away, 8 laura_embraces_hero, 9 laura_leaps_back,
       10 laura_hops, 11 laura_somersaults, 12 laura_kicks, 13 laura_is_hurt, 14 laura_dies */
    run_nth(0xBBD2, obj.state[x], x);
}

/* What she has left is what the bar shows, which is Carmilla's. */
void laura_may_be_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] == DYING) return;
    obj.life[CARMILLA] = obj.life[x];
    obj.side[x] = 0;
    obj.state[x] = DYING;
    obj.step[x] = 0;
}

void laura_may_be_hurt(u8 x)
{
    if ((obj.traits[x] & DEAD) || rd(MAY_BE_HIT + obj.state[x]) == 0) return;
    obj.palette[x] = cannot_be_hit[x] != 0 ? BLINKS : 0;
    obj.life[CARMILLA] = obj.life[x];
    if (obj.hit_by[x] < FIRST_WEAPON) return;
    play_sound(0xD6);
    cannot_be_hit[x] <<= 2;                                  /* four times as long as others */
    obj.state[x] = IS_HURT;
    obj.step[x] = 0;
}

void laura_box_by_picture(u8 x)
{
    u16 box = 0xC575 + (u8)(rd(0xC545 + obj.picture[x]) << 2);
    obj.box_w[x] = rd(box);
    obj.box_h[x] = rd(box + 1);
    obj.box_x[x] = rd(box + 2);
    obj.box_y[x] = rd(box + 3);
}

/* ---- walls and falling ---- */

enum { WALL_RIGHT = 0, WALL_LEFT = 2, IN_AIR = 4 };          /* which place to feel, for laura_feels_wall */

/* Is a wall there? */
bool laura_feels_wall(u8 x, u8 place)
{
    SET16(tmp[0], (obj.x_page[x] << 8 | obj.x[x]) + rd16(0xC357 + place));
    SET16(tmp[2], (obj.y_page[x] << 8 | obj.y[x]) + 0x16);
    return (ground_shape_at(0x9A2C, NULL) & WALL) != 0;
}

static u8 place_ahead(u8 x)
{
    return (s8)obj.speed_x[x] < 0 ? WALL_LEFT : WALL_RIGHT;
}

bool laura_at_wall(u8 x)
{
    return laura_feels_wall(x, place_ahead(x));
}

bool laura_at_wall_in_air(u8 x)
{
    return laura_feels_wall(x, IN_AIR + place_ahead(x));
}

static void stops_at_wall(u8 x)
{
    if (laura_at_wall_in_air(x)) set_speed_x(x, 0);
}

/* True when she has come down on the floor. */
bool laura_falls(u8 x)
{
    arg[4] = 4;                                              /* for fall_probes: where to feel for the ground */
    object_moves(x);
    spare[0] = 0;                                              /* no floor found yet */
    add_speed_y(x, 0x20);
    return fall_probes(x, NULL);
}

/* A frame of any of her leaps. True when it is over. */
static bool leap_ends(u8 x)
{
    act_s4x_goes_on(x, ACTS, NULL);
    stops_at_wall(x);
    return laura_falls(x);
}

/* She slides on for a bit, slower and slower. */
static void slides(u8 x, u16 slowing)
{
    object_moves_x(x);
    stops_at_wall(x);
    if ((obj.speed_x_part[x] | obj.speed_x[x]) == 0) return;
    u8 before = obj.speed_x[x];
    add_speed_x(x, nth(slowing, obj.left[x]));
    if ((obj.speed_x[x] ^ before) & 0x80) set_speed_x(x, 0);
}

void laura_turns(u8 x)
{
    obj.left[x] = (obj.left[x] ^ 1) & 1;
}

static void turns_at_once(u8 x)
{
    laura_turns(x);
    turn_speed_x(x);
}

/* ---- in her dress ---- */

void laura_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = 0x24;
    obj.side[x] = 0;
}

void laura_sits(u8 x)
{
    if (obj.state[CARMILLA] < CARMILLA_FIGHTS || obj.life[CARMILLA] == FULL_BAR) return;
    her_act[x] = ACT_LEAVES_CHAIR;
    obj.state[x]++;
}

/* The chair is part of her picture until she is up; then it is an object. */
void laura_gets_up(u8 x)
{
    if (!act_ends(x)) return;
    object_clear(CHAIR_SLOT);
    object_make(CHAIR, x, CHAIR_SLOT);
    obj.side[x] = 2;
    laura_starts_to_walk(x);
}

void laura_starts_to_walk(u8 x)
{
    obj.state[x] = WALKING;
    act_starts(x, ACT_WALKS);
    speed_ahead(x, 0x00A0);
}

/* From one wall to the other, until the hero is near. */
void laura_walks(u8 x)
{
    if (laura_throws_off_dress(x) || laura_catches_hero(x)) return;
    act_s4x_goes_on(x, ACTS, NULL);
    object_moves_x(x);
    if (distance_x(x, NULL) >= 0x40 || obj.y[HERO] == ON_LEDGE) {
        if (laura_at_wall(x)) turns_at_once(x);
        return;
    }
    faces_hero(x);
    act_starts(x, ACT_RUNS);
    obj.state[x] = RUNNING;
    speed_ahead(x, 0x0140);
}

void laura_runs_to_hero(u8 x)
{
    if (laura_throws_off_dress(x) || laura_catches_hero(x)) return;
    act_s4x_goes_on(x, ACTS, NULL);
    object_moves_x(x);
    bool hero_behind = distance_x(x, NULL) >= 0x60 && (way_to_hero(x) & 1) != obj.left[x];
    if (!hero_behind) {
        if (!laura_at_wall(x)) return;
        if (obj.y[HERO] != ON_LEDGE) {
            turns_at_once(x);
            return;
        }
    }
    act_starts(x, ACT_TURNS);
    obj.state[x] = TURNING;
}

/* Then she walks again. */
void laura_turns_round(u8 x)
{
    enum { MIRRORED_FROM_HERE = 0xBD60 };                    /* by how far the animation is */
    bool ended;

    if (laura_throws_off_dress(x) || laura_catches_hero(x)) return;
    bool next = act_s4x_goes_on(x, ACTS, &ended);
    if (ended) laura_starts_to_walk(x);
    else if (next && rd(MIRRORED_FROM_HERE + obj.anim_at[x]) != 0) laura_turns(x);
}

/* ---- the embrace ---- */

/* The hero has touched her: they can only stand there. */
bool laura_catches_hero(u8 x)
{
    enum { HERO_TOUCHES = 1 };
    if (obj.hit_by[x] != HERO_TOUCHES || obj.y[HERO] == ON_LEDGE || obj.state[HERO] >= IN_SHELL) return false;
    obj.hit_by[x] = 0;
    obj.side[x] = 0;
    hero_is_led(0x40, UP);
    act_starts(x, ACT_RUNS);
    obj.state[x] = EMBRACING;
    return true;
}

/* She goes to where she touches them from the front. If a wall is in her way there, the hero turns round. */
void laura_embraces_hero(u8 x)
{
    if (game.health == 0 || obj.y[HERO] == ON_LEDGE && obj.state[HERO] == STANDS) {
        scripted_for[HERO] = 1;
        obj.side[x] = 2;
        laura_turns(x);
        laura_starts_to_walk(x);
        return;
    }
    act_s4x_goes_on(x, ACTS, NULL);
    hero_is_led(0x40, UP);
    bool on_left = obj.left[HERO] != 0;
    u8 before_hero = obj.x[HERO] + (on_left ? -8 : 8);
    if (obj.x[x] == before_hero) {
        if (obj.state[HERO] != STANDS) return;
        obj.left[x] = on_left;
        pushes_left[x] = 8;
        obj.state[x] = DRAINING;
        obj.picture[x] = 3;
        return;
    }
    bool to_right = before_hero > obj.x[x];
    obj.left[x] = to_right;
    if (!laura_feels_wall(x, to_right ? WALL_RIGHT : WALL_LEFT)) {
        obj.x[x] += to_right ? 1 : -1;
        return;
    }
    if (obj.state[HERO] == STANDS) obj.left[HERO] = (obj.left[HERO] ^ 1) & 1;
}

/* (A mistake: when she is shaken off, the number of that animation goes into the hero's slot, not hers.) */
void laura_drains_hearts(u8 x)
{
    u8 heart;

    if ((pads_pressed[0] & (u8)~UP) != 0 && --pushes_left[x] == 0) {
        scripted_for[HERO] = 1;
        her_act[HERO] = ACT_PUSHES;
        act_s4x_starts(x, ACTS);
        obj.state[x] = PUSHED_AWAY;
        speed_ahead(x, -0x0180);
        return;
    }
    hero_is_led(0x40, UP);
    if ((game.frame & 15) != 0 || game.hearts == 0 || !free_slot_from_20(&heart)) return;
    play_sound(0x0E);
    object_make(STOLEN_HEART, x, heart);
    game.hearts = bcd_sub(game.hearts, 1, 1);
}

/* ---- without it ---- */

/* If Carmilla is dead and a weapon hits her. True then. */
bool laura_throws_off_dress(u8 x)
{
    if (carmilla_is_dead[x] == 0 || obj.hit_by[x] < FIRST_WEAPON) return false;
    object_clear(DRESS_SLOT);
    object_make(DRESS, x, DRESS_SLOT);
    obj.speed_y[x] = -8;
    object_moves_y(x);
    obj.hit_by[x] = 0;
    obj.side[x] = 0;
    act_starts(x, ACT_HOPS);
    set_speed_y(x, -0x0380);
    speed_ahead(x, -0x0140);
    obj.state[x] = LEAPING_BACK;
    return true;
}

/* As she lands her fight begins, with what Carmilla has left her. */
/* Shaken off: she slides back, slower and slower, and turns round. */
void laura_is_pushed_away(u8 x)
{
    enum { SLOWING = 0xBE61 };

    object_moves_x(x);
    if (!act_ends(x) && !laura_at_wall(x)) {
        u8 before = obj.speed_x[x];
        add_speed_x(x, nth(SLOWING, obj.left[x]));
        if (!((obj.speed_x[x] ^ before) & 0x80)) return;
    }
    set_speed_x(x, 0);
    obj.side[x] = 2;
    act_starts(x, ACT_TURNS);
    obj.state[x] = TURNING;
}

void laura_leaps_back(u8 x)
{
    if (!leap_ends(x)) return;
    obj.side[x] = 0x32;
    obj.harm[x] = 2;
    obj.life[x] = obj.life[CARMILLA];
    obj.score[x] = 0x0C;
    laura_hops_at_hero(x);
}

#define hops obj.step                                        /* while she hops: how many there have been */

void laura_hops_at_hero(u8 x)
{
    faces_hero(x);
    hops[x] = 0;
    laura_hop_starts(x);
}

void laura_hop_starts(u8 x)
{
    set_speed_y(x, -0x0280);
    laura_hop_speed(x);
    act_starts(x, ACT_HOPS);
    obj.state[x] = HOPPING;
}

/* The further away, the faster. */
void laura_hop_speed(u8 x)
{
    u8 far = distance_x(x, NULL);
    set_speed_x(x, nth(0xBFC2, (far >= 0x48) + (far >= 0x58) + (far >= 0x68)));
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* She kicks if that has brought her near enough, else she leaps over the hero. (It was to be up to three hops, but for
 * the ones that end at a wall. That is told by her speed, and landing has just taken that away, so there is only ever
 * one.) */
void laura_hops(u8 x)
{
    enum { KICKS_FROM = 0x58, KICKS_AFTER_HOPS_FROM = 0x68 };
    if (!leap_ends(x)) return;
    if (distance_x(x, NULL) < KICKS_FROM) {
        laura_ducks_to_kick(x);
        return;
    }
    if (obj.speed_x[x] != 0) {
        if (++hops[x] < 3) {
            laura_hop_starts(x);
            return;
        }
        if (distance_x(x, NULL) < KICKS_AFTER_HOPS_FROM) {
            laura_ducks_to_kick(x);
            return;
        }
    }
    faces_hero(x);
    speed_ahead(x, 0x0230);
    set_speed_y(x, -0x0580);
    act_starts(x, ACT_SOMERSAULT);
    obj.state[x] = SOMERSAULT;
    obj.step[x] = 0;
}

void laura_ducks_to_kick(u8 x)
{
    faces_hero(x);
    act_starts(x, ACT_DUCKS);
    obj.state[x] = KICKING;
    obj.step[x] = 0;
}

/* From here the kick comes without the moment in which she ducks. */
static void kicks_again_or_hops(u8 x)
{
    if (distance_x(x, NULL) >= 0x50) {
        laura_hops_at_hero(x);
        return;
    }
    laura_ducks_to_kick(x);
    laura_kick_starts(x);
}

void laura_somersaults(u8 x)
{
    if (obj.step[x] != 0) {
        if (act_ends(x)) kicks_again_or_hops(x);
        return;
    }
    if (!leap_ends(x)) return;
    act_starts(x, ACT_LANDS);
    obj.step[x]++;
}

void laura_kick_starts(u8 x)
{
    play_sound(0xD4);
    obj.speed_y[x] = -4;
    object_moves_y(x);
    speed_ahead(x, 0x02C0);
    set_speed_y(x, -0x0200);
    act_starts(x, ACT_KICKS);
    obj.step[x]++;
}

void laura_kicks(u8 x)
{
    switch (obj.step[x]) {
    case 0:                                                  /* she ducks */
        if (act_ends(x)) laura_kick_starts(x);
        break;
    case 1:                                                  /* she flies, feet first */
        if (obj.anim_wait[x] == 1 && obj.anim_at[x] == 5) play_sound(7);
        if (!leap_ends(x)) return;
        act_starts(x, ACT_KICK_LANDS);
        speed_ahead(x, 0x0180);
        obj.step[x]++;
        break;
    default:
        if (act_ends(x)) kicks_again_or_hops(x);
        else slides(x, 0xC160);
    }
}

void laura_is_thrown_back(u8 x)
{
    obj.palette[x] = BLINKS;
    faces_hero(x);
    act_starts(x, ACT_THROWN_BACK);
    set_speed_y(x, -0x0240);
    speed_ahead(x, -0x0140);
    obj.step[x]++;
}

void laura_is_hurt(u8 x)
{
    switch (obj.step[x]) {
    case 0:
        laura_is_thrown_back(x);
        break;
    case 1:
        if (!leap_ends(x)) return;
        act_starts(x, ACT_RISES);
        speed_ahead(x, -0x0140);
        obj.step[x]++;
        break;
    default:
        if (!act_ends(x)) {
            slides(x, 0xC222);
            return;
        }
        obj.palette[x] = 0;
        cannot_be_hit[x] = 0x60;
        laura_hops_at_hero(x);
    }
}

/* ---- her end ---- */

#define dissolves_for obj.hit
#define dots_gone obj.v10

static void burns_and_loses_hearts(u8 x)
{
    u8 flame, heart;

    if ((game.frame & 3) != 0 || !free_slot_from_20(&flame)) return;
    object_make(FLAME, x, flame);
    object_goes_astray(flame, 16, 7, 0);
    if (free_slot_from_30(&heart, NULL)) object_make(STOLEN_HEART, x, heart);
}

/* Dot by dot, in video RAM, three parts of her picture each frame. Then there is the orb. */
static void dissolves(u8 x)
{
    enum { PICTURE = 0x3C00, PARTS = 3, ORB = 0x22, ORB_SLOT = 0x16 };
    u8 heart;
    bool last;

    if (dissolves_for[LAURA] >= 0x10 && (game.frame & 15) == 0 && free_slot_from_20(&heart))
        object_make(STOLEN_HEART, x, heart);
    SET16(tmp[8], PICTURE);
    u8 part = PARTS;
    do {
        tmp[0xF] = dots_gone[LAURA];
        part = maria_dissolves_part(part, &last);
    } while (!last);
    dots_gone[LAURA] = tmp[0xF];
    if (--dissolves_for[LAURA] != 0) return;
    object_clear(ORB_SLOT);
    object_make(ORB, x, ORB_SLOT);
    object_clear(x);
}

void laura_dies(u8 x)
{
    switch (obj.step[x]) {
    case 0:
        laura_is_thrown_back(x);
        break;
    case 1:
        if (!leap_ends(x)) return;
        act_starts(x, ACT_LIES);
        obj.step[x]++;
        play_sound(0xD5);
        break;
    case 2:
        if (!act_ends(x)) {
            burns_and_loses_hearts(x);
            return;
        }
        dots_gone[LAURA] = 0;
        dissolves_for[LAURA] = 0x40;
        obj.step[x]++;
        break;
    default:
        dissolves(x);
    }
}

/* ---- what is hers ---- */

/* Her dress whirls down to the ground and is gone. */
void laura_dress_works(u8 x)
{
    enum { SET_UP, FALLS };                                  /* states */
    enum { FLOOR = 0xC4 };
#define dress_angle obj.v8
#define dress_angle_part obj.v9
#define blinks_for obj.v1
    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.sheet[x] = 8;
        obj.picture[x] = 4;
        break;
    case FALLS:
        if (obj.y[x] >= FLOOR) {
            obj.y[x] = FLOOR;
            obj.palette[x] = BLINKS;
            blinks_for[x] = 0x10;
            obj.state[x]++;
            return;
        }
        SET16(tmp[0], 0x0100);
        cosine_times(dress_angle[x]);
        set_speed_x(x, PTR(arg[4]));
        set_speed_y(x, 0x0080);
        add_pair(&dress_angle[x], &dress_angle_part[x], 0x0280);
        object_moves_x(x);
        object_moves_y(x);
        break;
    default:
        if (--blinks_for[x] == 0) object_clear(x);
    }
}

/* Weapons break it in two. */
void laura_chair_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (!(obj.traits[x] & DEAD)) return;
    play_sound(0x16);
    for (u8 n = 0; n < 2; n++) {
        object_clear(CHAIR_PIECES + n);
        object_make(CHAIR_PIECE, x, CHAIR_PIECES + n);
    }
    obj.param[CHAIR_PIECES + 1] = 1;
    object_clear(CHAIR_FLAME);
    object_make(SMALL_FLAME, x, CHAIR_FLAME);
    object_clear(x);
}

/* It flies away from the hero, and burns where it falls. */
void chair_piece_works(u8 x)
{
    enum { SET_UP, FALLS };                                  /* states */
    enum { FLOORS = 0xC4B4 };                                /* where each of the two is on the ground */
    u8 flame;

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.side[x] = 0;
        obj.picture[x] = rd(0xC4AA + obj.param[x]);
        set_speed_x(x, nth(0xC4AC, obj.param[x]));
        set_speed_y(x, nth(0xC4B0, obj.param[x]));
        if (way_to_hero(x) & 1) turn_speed_x(x);
        break;
    case FALLS:
        object_moves_x(x);
        object_moves_y(x);
        gravity_to_limit(x);
        u8 floor = rd(FLOORS + obj.param[x]);
        if ((s8)obj.speed_y[x] < 0 || obj.y[x] < floor) return;
        obj.y[x] = floor;
        obj.timer[x] = 0x10;
        obj.palette[x] = BLINKS;
        obj.state[x]++;
        free_slot_from_20(&flame);                           /* (whether there is one isn't asked) */
        object_make(FLAME, x, flame);
        break;
    default:
        if (--obj.timer[x] == 0) object_clear(x);
    }
}

/* A heart leaps out of the hero, or out of her when she dies. As it begins to fall it is one that can be picked up. */
void stolen_heart_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_y[x] = -16;
        object_moves_y(x);
        u8 n = chance_of(4);
        set_speed_y(x, nth(0xC513, n));
        set_speed_x(x, nth(0xC51B, n));
        obj.picture[x] = 4;
        return;
    }
    object_moves_x(x);
    object_moves_y(x);
    gravity_to_limit(x);
    if ((s8)obj.speed_y[x] <= 0) return;
    obj.kind[x] = SMALL_HEART;
    obj.state[x] = 0;
    obj.step[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
}
