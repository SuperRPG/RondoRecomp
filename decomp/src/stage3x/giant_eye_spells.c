/* What the giant eye (giant_eye.c) has and casts: its pupil, the runes before, during and after the fight, the arrows,
 * the fire, the stones, and the sparkles and flames when it vanishes and dies. */
#include "giant_eye.h"

enum { FLOOR = 1, WALLS = 2, STAND = 8, KEEP_OUT = 0x20 };   /* probe_level */
enum { ON_FLOOR = 1, AT_WALL = 2 };                          /* what it says, in arg[3] */

/* from -16 to 15 */
static u8 any_way(void)
{
    random_next(NULL);
    return (game.random & 0x1F) - 0x10;
}

/* one of eight words */
static u16 one_of(u16 table)
{
    random_next(NULL);
    return nth(table, game.random & 7);
}

/* `away` pixels from the middle of the cave */
static void is_away_from_middle(u8 x, u8 angle, u16 away)
{
    set_x(x, MIDDLE_X);
    set_y(x, MIDDLE_Y);
    SET16(tmp[0], away);
    set_speed_by_angle(angle, x);
    object_moves(x);
}

/* It looks at the hero, when the eye is open. */
void giant_eye_pupil_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    obj.picture[x] = 0;
    if (rd(0xBAAF + obj.picture[EYE_SLOT]) == 0) return;
    obj.palette[x] = obj.palette[EYE_SLOT];
    copy_place(EYE_SLOT, x);
    obj.picture[x] = (angle_to_hero(x) >> 5) + 0x29;
}

/* The rune before its mouth; obj.timer says for which spell. The spell comes when the rune is gone. */
void spell_rune_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        play_sound(rd(0xBB12 + obj.timer[x]));
        obj.speed_x[x] = rd(0xBB10 + obj.left[x]);
        object_moves_x(x);
        obj.left[x] = 0;
        return;
    }
    if (animation_ended(x, nth(0xBB2D, obj.timer[x]))) object_clear(x);
}

/* One of the three green arrows: up, straight, down, by obj.timer. */
void spell_arrow_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, nth(0xBBAC, obj.timer[x]));
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xBB89 + obj.left[x]);
    object_moves_x(x);
    u16 speeds = 0xBB8B + (u8)(obj.timer[x] << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* A sparkle where it has vanished, or will appear. */
void giant_eye_star_works(u8 x)
{
    if (obj.state[x] != 0) {
        if (animation_ended(x, 0xBC6F)) {
            object_clear(x);
        } else {
            object_moves(x);
        }
        return;
    }
    object_set_up(x, NULL);
    set_speed_x(x, one_of(0xBC1C));                          /* where from, as one step */
    set_speed_y(x, one_of(0xBC1C));
    object_moves(x);
    set_speed_x(x, one_of(0xBC2C));
    set_speed_y(x, one_of(0xBC3C));
}

/* ---- the fire: it falls, off the walls at half the speed, and burns on the floor for a while ---- */

void spell_fire_works(u8 x)
{
    /* 0 spell_fire_set_up, 1 spell_fire_falls, 2 spell_fire_burns */
    run_nth(0xBC8C, obj.state[x], x);
}

/* obj.param: which of eight ways it flies. */
void spell_fire_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.side[x] |= 0x80;
    obj.speed_x[x] = rd(0xBCD1 + obj.left[x]);
    obj.speed_y[x] = 0x18;
    object_moves(x);
    SET16(tmp[0], one_of(0xBCD3));
    set_speed_by_angle(rd(0xBCE3 + obj.param[x]), x);
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* It is as high as its picture. */
static void fits_box(u8 x)
{
    obj.box_h[x] = rd(0xBD78 + (u8)(obj.picture[x] - 0x17));
}

void spell_fire_falls(u8 x)
{
    animate(x, 0xBD51);
    if (obj.y_page[x] != 0) {
        object_clear(x);
        return;
    }
    fits_box(x);
    object_moves(x);
    add_speed_y(x, 8);
    arg[4] = 4;
    probe_level(WALLS | KEEP_OUT, x);
    if (arg[3] & AT_WALL) {
        set_speed_x(x, (s16)(obj.speed_x[x] << 8 | obj.speed_x_part[x]) >> 1);
        turn_speed_x(x);
        return;
    }
    probe_level(FLOOR | STAND, x);
    if (!(arg[3] & ON_FLOOR)) return;
    set_speed_x(x, 0);
    obj.timer[x] = 0x40;
    obj.state[x]++;
}

void spell_fire_burns(u8 x)
{
    animate(x, 0xBD51);
    if (--obj.timer[x] == 0) {
        object_clear(x);
    } else {
        fits_box(x);
    }
}

/* ---- the stones: out of the ground, to the eye, around it, then at the hero ---- */

#define stone_angle obj.v1                                   /* where in the circle its place is */
#define stone_speed obj.v3
#define is_in_circle obj.v4

void spell_stone_works(u8 x)
{
    /* 0 spell_stone_set_up, 1 spell_stone_circles, 2 object_moves */
    run_nth(0xBDAF, obj.state[x], x);
}

void spell_stone_set_up(u8 x)
{
    object_set_up(x, NULL);
    random_next(NULL);
    stone_angle[x] = game.random;
    random_next(NULL);
    stone_speed[x] = rd(0xBDE1 + (game.random & 3));
    random_next(NULL);
    set_x(x, game.random);
    set_y(x, 0x0100);
    obj.timer[x] = 0xC0;
}

void spell_stone_circles(u8 x)
{
    spell_stone_follows_eye(x);
    stone_angle[x] += stone_speed[x];
    if (--obj.timer[x] != 0) return;
    u8 to_hero = angle_to_hero(x);
    tmp[1] = 0;                                              /* (meant for tmp[0], which is as angle_to_hero left it) */
    tmp[1] = stone_speed[x];
    set_speed_by_angle(to_hero, x);
    obj.state[x]++;
}

static bool is_near(u8 page, u8 at, u8 to_page, u8 to)
{
    enum { NEAR = 8 };
    return (u16)((page << 8 | at) - (to_page << 8 | to) + NEAR) < 2 * NEAR;
}

/* Its place around the eye is worked out in a slot that no object has. It flies there, and from then on stays there. */
void spell_stone_follows_eye(u8 x)
{
    enum { AWAY = 0x3000 };                                  /* 48 pixels */
    enum { POINT = POINT_SLOT };

    copy_place(EYE_SLOT, POINT);
    SET16(tmp[0], AWAY);
    set_speed_by_angle(stone_angle[x], POINT);
    object_moves(POINT);
    bool is_there = is_in_circle[x] != 0
        || (is_near(obj.x_page[x], obj.x[x], obj.x_page[POINT], obj.x[POINT])
            && is_near(obj.y_page[x], obj.y[x], obj.y_page[POINT], obj.y[POINT]));
    if (!is_there) {
        tmp[9] = obj.x_page[POINT];
        tmp[8] = obj.x[POINT];
        tmp[0xB] = obj.y_page[POINT];
        tmp[0xA] = obj.y[POINT];
        u8 there = angle_to_point(x);
        SET16(tmp[0], stone_speed[x] << 8);
        set_speed_by_angle(there, x);
        object_moves(x);
        return;
    }
    obj.harm[x] = 2;
    obj.score[x] = 0x12;
    obj.act[x] = 1;
    is_in_circle[x] = 1;
    copy_place(EYE_SLOT, x);
    SET16(tmp[0], AWAY);
    set_speed_by_angle(stone_angle[x], x);
    object_moves(x);
}

/* ---- the runes with which the fight begins: they circle the middle, wider and wider, then fly through it ---- */

#define rune_away obj.timer                                  /* pixels from the middle, */
#define rune_away_part obj.v1                                /* and 256ths */
#define rune_angle obj.v2
#define rune_waits obj.v3

void first_rune_works(u8 x)
{
    /* 0 first_rune_set_up, 1 first_rune_waits, 2 first_rune_circles, 3 object_moves */
    run_nth(0xBED5, obj.state[x], x);
}

void first_rune_set_up(u8 x)
{
    object_set_up(x, NULL);
    rune_waits[x] = 0x80;
    rune_angle[x] = rd(0xBEF2 + obj.param[x]) - 0xA0;
}

void first_rune_waits(u8 x)
{
    if (--rune_waits[x] == 0) obj.state[x]++;
}

void first_rune_circles(u8 x)
{
    animate(x, nth(0xBF66, obj.param[x]));
    is_away_from_middle(x, rune_angle[x], rune_away[x] << 8 | rune_away_part[x]);
    add_pair(&rune_away[x], &rune_away_part[x], 0x0080);
    rune_angle[x]++;
    if (rune_away[x] < 0x50) return;
    SET16(tmp[0], 0x0400);
    set_speed_by_angle(rune_angle[x] + 0x80, x);
    obj.state[x]++;
}

/* ---- those it leaves in its last circle: they stand there until it is in the middle, then close in on it ---- */

#define last_rune_angle obj.v1
#define last_rune_away obj.v3

void last_rune_works(u8 x)
{
    /* 0 last_rune_set_up, 1 last_rune_stands, 2 last_rune_closes_in */
    run_nth(0xBFD0, obj.state[x], x);
}

void last_rune_set_up(u8 x)
{
    object_set_up(x, NULL);
    last_rune_angle[x] = rd(0xC005 + obj.timer[x]);
    last_rune_away[x] = 0x50;
    is_away_from_middle(x, last_rune_angle[x], 0x5000);
}

void last_rune_stands(u8 x)
{
    animate(x, nth(0xC02A, obj.timer[x]));
    if (obj.step[EYE_SLOT] == AWAITS_RUNES) obj.state[x]++;
}

void last_rune_closes_in(u8 x)
{
    is_away_from_middle(x, last_rune_angle[x], last_rune_away[x] << 8);
    last_rune_angle[x]++;
    if (--last_rune_away[x] == 0) object_clear(x);
}

/* A flame from it as it falls; the flame rises. */
void giant_eye_flame_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = any_way();
        obj.speed_y[x] = any_way();
        object_moves(x);
        set_speed_y(x, -0x0200);
        return;
    }
    if (animation_ended(x, 0xC0A3)) {
        object_clear(x);
    } else {
        object_moves_y(x);
    }
}
