/* The miniboss at the end of the way along the river (stage 2'; enemies/swordsman.c has what stage 5' shares): a
 * tall knight in plate armor with a shield as long as itself and a sword longer than that. It goes to and fro over
 * the last 128 pixels of the way, and has three attacks, all with a long warning: a blow from above, a hail of
 * stabs, and a swing from low down that sends a wave of light ahead, up to four of those in a row. Weakened, it
 * drops the shield. Beaten, it burns, dissolves, and leaves an extra life.
 *
 * Shield and sword are objects of their own, before and behind it; the sword's has nothing to be seen, only the
 * box that hurts. (Which of the series' names it has isn't certain.) */
#include "objects.h"

enum { MINIBOSS = 0x38, SHIELD, WAVE = 0x3B, SWORD = 0x41, EXTRA_LIFE = 0x93, FIRE_CLOUD = 0x9E };    /* kinds */
enum { GOES_LEFT = 2, GOES_RIGHT, ATTACKS };                 /* its states */
enum { WALKS_BACK = 2 };                                     /* a step of ATTACKS */
enum { FLOOR = 1, WALLS = 2, STAND_ON_IT = 8 };              /* for probe_level */
enum { ITS_SIZE = 8 };                                       /* which places it feels at */
enum { TURNS_AT_LEFT = 0x0720, TURNS_AT_RIGHT = 0x07A0 };    /* in the room */
enum { SHIELD_HOLDS_UNTIL = 0x17 };                          /* its life */
enum { WAITS = 0xD340 };                                     /* a table: miniboss_backs_off */
enum { LAST_BOX = 0x22 };
enum { STOPS_DAGGER = 1, STOPS_CROSS = 2 };                  /* obj.class */

#define frames_left obj.timer
#define attacks_in obj.v1                                    /* frames */
#define goes_right obj.v2
#define its_frames obj.v5                                    /* counts them; nobody asks */
#define lost_shield obj.v6
#define again obj.v7                                         /* so many more swings in a row */
#define dissolves_at obj.v8                                  /* which dot of each cell goes next */

static void takes_box(u8 x, u16 boxes, u8 which)
{
    u16 box = boxes + (u8)(which << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

static u8 box_for(u8 picture)
{
    u8 box = picture - 1;
    return box < LAST_BOX ? box : LAST_BOX;
}

static u16 place_in_room(u8 x)
{
    return (layers.x_page[0] << 8 | layers.x[0]) + (obj.x_page[x] << 8 | obj.x[x]);
}

/* As animate and animation_ended, but with both answers. */
static bool animate_until(u8 x, u16 pictures, bool *ended)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, ended);
}

void miniboss_s2x_works(u8 x)
{
    u8 shield = x - 1;

    its_frames[x]++;
    face_hero_in_states(x, 0xCFDA);
    miniboss_dies_when_beaten(x);
    miniboss_s2x_box_by_picture(x);
    miniboss_s2x_acts(x);
    if (lost_shield[x]) return;
    if (obj.life[x] < SHIELD_HOLDS_UNTIL) {
        obj.state[shield]++;
        lost_shield[x]++;
        obj.class[x] &= ~(STOPS_DAGGER | STOPS_CROSS);
        return;
    }
    /* the knight holds it in front, where depends on its picture */
    copy_place(x, shield);
    obj.left[shield] = obj.left[x];
    obj.palette[shield] = obj.palette[x];
    u16 hold = 0xD56F + (u8)((obj.picture[x] - 1) << 1);
    obj.speed_x[shield] = rd(hold);
    obj.speed_y[shield] = rd(hold + 1);
    if (obj.left[shield] != 0) turn_speed_x(shield);
    object_moves(shield);
}

void miniboss_s2x_acts(u8 x)
{
    /* 0 miniboss_s2x_set_up, 1 next_state_when_seen, 2 miniboss_s2x_goes_left, 3 miniboss_s2x_goes_right,
       4 miniboss_s2x_attacks, 5 miniboss_s2x_dies */
    run_nth(0xCFBD, obj.state[x], x);
}

void miniboss_s2x_box_by_picture(u8 x)
{
    takes_box(x, 0xD605, box_for(obj.picture[x]));
    obj.box_w[x] += 8;
}

void miniboss_s2x_set_up(u8 x)
{
    object_set_up(x, NULL);
    tiles_put(0x84, 5);                                      /* its pictures */
    attacks_in[x] = 0x50;
    object_clear(x - 1);
    object_make(SHIELD, x, x - 1);
    object_clear(x + 1);
    object_make(SWORD, x, x + 1);
}

/* ---- walking ---- */

void miniboss_s2x_goes_left(u8 x)
{
    miniboss_s2x_walks(x);
    goes_right[x] = 0;
    if (place_in_room(x) < TURNS_AT_LEFT) obj.state[x] = GOES_RIGHT;
    miniboss_s2x_waits_to_attack(x);
}

void miniboss_s2x_goes_right(u8 x)
{
    miniboss_s2x_walks(x);
    goes_right[x] = 1;
    if (place_in_room(x) >= TURNS_AT_RIGHT) obj.state[x] = GOES_LEFT;
    miniboss_s2x_waits_to_attack(x);
}

/* A step with each new picture. */
void miniboss_s2x_walks(u8 x)
{
    if (!animate(x, 0xD137)) return;
    obj.speed_x[x] = rd(0xD135 + goes_right[x]);
    miniboss_s2x_minds_edge(x);
}

static bool moves_right(u8 x)
{
    return (s8)obj.speed_x[x] >= 0;
}

/* A step; at a wall, or where the floor ends, it is taken back. */
void miniboss_s2x_minds_edge(u8 x)
{
    object_moves_x(x);
    arg[4] = ITS_SIZE;
    probe_level(FLOOR | STAND_ON_IT, x);
    if (probes.kind[moves_right(x) ? 2 : 1] & 1) {
        arg[4] = ITS_SIZE;
        probe_level(WALLS, x);
        u8 n = moves_right(x) ? 2 : 0;
        if (((probes.kind[n] | probes.kind[n + 1]) & 2) == 0) return;
    }
    turn_speed_x(x);
    object_moves_x(x);
}

void miniboss_s2x_waits_to_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
}

/* ---- its attacks ---- */

void miniboss_s2x_attacks(u8 x)
{
    /* 0 miniboss_chooses_attack, 1 miniboss_s2x_strikes_down, 2 miniboss_s2x_steps_back, 3 miniboss_s2x_stabs,
       4 miniboss_s2x_swings_sword, 5 miniboss_backs_off */
    run_nth(0xD196, obj.step[x], x);
}

/* The two that are followed by some steps back: it moves forward a little with each picture, and with one of them
 * it cries out. */
static void attacks_with(u8 x, u16 pictures, u16 speeds, u8 cries_at, u8 sound)
{
    enum { ITS_CRY = 0x95 };
    bool ended;
    bool changed = animate_until(x, pictures, &ended);
    if (ended) {
        frames_left[x] = 0x40;
        obj.step[x] = WALKS_BACK;
        return;
    }
    if (!changed) return;
    if (obj.anim_at[x] == cries_at) {
        play_sound(ITS_CRY);
        play_sound(sound);
    }
    obj.speed_x[x] = rd(speeds + obj.left[x]);
    miniboss_s2x_minds_edge(x);
}

void miniboss_s2x_strikes_down(u8 x)
{
    attacks_with(x, 0xD200, 0xD219, 8, 0x1A);
}

void miniboss_s2x_stabs(u8 x)
{
    attacks_with(x, 0xD285, 0xD283, 9, 7);
}

void miniboss_s2x_steps_back(u8 x)
{
    if (animate(x, 0xD23D)) {
        obj.speed_x[x] = rd(0xD24A + obj.left[x]);
        miniboss_s2x_minds_edge(x);
    }
    if (--frames_left[x] == 0) miniboss_backs_off(x, WAITS);
}

void miniboss_s2x_swings_sword(u8 x)
{
    enum { SWORD_COMES_UP = 0x24 };                          /* a picture */
    enum { NEXT_SWING = 6 };                                 /* where that begins in the animation */
    bool ended;
    u8 wave;

    bool changed = animate_until(x, 0xD30A, &ended);
    if (ended) {
        if (again[x] == 0) {
            miniboss_backs_off(x, WAITS);
            return;
        }
        again[x]--;
        obj.anim_at[x] = NEXT_SWING;
        return;
    }
    if (!changed || obj.picture[x] != SWORD_COMES_UP) return;
    play_sound(0x1B);
    play_sound(0x96);
    if (!free_slot_from_30(&wave, NULL)) return;
    object_make(WAVE, x, wave);
    obj.left[wave] = obj.left[x];
}

/* The wave: it stays where the sword was, and goes out. */
void miniboss_s2x_wave_works(u8 x)
{
    enum { FIRST_PICTURE = 0x2B };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = rd(0xD4DD + obj.left[x]);
        obj.speed_y[x] = 0x1B;
        object_moves(x);
        return;
    }
    if (animation_ended(x, 0xD511)) object_clear(x);
    else takes_box(x, 0xD71D, obj.picture[x] - FIRST_PICTURE);
}

/* ---- beaten ---- */

void miniboss_s2x_dies(u8 x)
{
    /* 0 miniboss_s2x_cries, 1 miniboss_s2x_burns, 2 miniboss_s2x_dissolves */
    run_nth(0xD356, obj.step[x], x);
}

void miniboss_s2x_cries(u8 x)
{
    play_sound(0x97);
    frames_left[x] = 0x40;
    obj.step[x]++;
}

/* It goes down on its knees; eight clouds of fire, each at a time and a place of its own. */
void miniboss_s2x_burns(u8 x)
{
    enum { CLOUDS = 8 };
    u8 cloud;

    if (animation_ended(x, 0xD386)) {
        obj.step[x]++;
        frames_left[x] = 0x80;
        return;
    }
    frames_left[x]--;
    u8 n = 0;
    while (frames_left[x] != rd(0xD3CB + n)) {
        if (++n >= CLOUDS) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&cloud, NULL)) return;
    object_make(FIRE_CLOUD, x, cloud);
    play_sound(0x18);
    obj.speed_x[cloud] = rd(0xD3D3 + 2 * n);
    obj.speed_y[cloud] = rd(0xD3D4 + 2 * n);
    object_moves(cloud);
}

/* A dot less in each cell of its picture every other frame, then it is an extra life that hops up. */
void miniboss_s2x_dissolves(u8 x)
{
    if (--frames_left[x] != 0) {
        if (frames_left[x] & 1) return;
        dissolves_at[x] = (dissolves_at[x] + 0x13) & 0x3F;
        picture_loses_dots(dissolves_at[x], 0xD465);
        return;
    }
    obj.kind[x] = EXTRA_LIFE;
    obj.state[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, -0x0500);
    obj.v11[x] = 0x16;                                       /* frames until it can be taken */
}

/* ---- its shield and its sword ---- */

void miniboss_s2x_shield_works(u8 x)
{
    /* 0 object_set_up, 1 does_nothing, 2 miniboss_s2x_shield_falls */
    run_nth(0xD538, obj.state[x], x);
}

void miniboss_s2x_shield_falls(u8 x)
{
    enum { STAYS_OUTSIDE = 2 };                              /* obj.flags: isn't removed far outside the screen */

    if (obj.step[x] != 0) {
        gravity(x);
        object_moves(x);
        return;
    }
    set_speed_x(x, nth(0xD565, obj.left[x]));
    obj.speed_y[x] = -2;
    obj.flags[x] &= ~STAYS_OUTSIDE;
    obj.step[x]++;
}

void miniboss_s2x_sword_works(u8 x)
{
    u8 knight = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.kind[knight] != MINIBOSS) {
        object_clear(x);
        return;
    }
    copy_place_from(x, knight);
    takes_box(x, 0xD691, box_for(obj.picture[knight]));
    obj.left[x] = obj.left[knight];
    obj.side[x] = obj.side[knight];
}
