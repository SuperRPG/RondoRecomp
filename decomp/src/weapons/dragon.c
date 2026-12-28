/* Maria's dragon. A small one rears up beside her and then flies off forward, bending as it goes.
 * In the item crash the head of a huge one comes in from the left, rises in an arc over the hero, and lunges; then its
 * scaly body rushes slantwise over the whole screen again and again, faster each time, with flashes of lightning. */
#include "crashes.h"

/* ---- the dragon ---- */

enum { DRAGON_REARS = 8, DRAGON_FLIES };                     /* acts */
enum { DRAGON_COURSES = 0xCF8D, DRAGON_TURNS = 0xCFC6, DRAGON_BENDS = 0xCFC8 };  /* facing right, facing left */

#define dragon_pace obj.v2
#define dragon_pace_part obj.v1

u8 dragon_works(void)
{
    /* 0 dragon_starts, 1 dragon_winds_up, 2 dragon_flies */
    return run_state(0xCF41);
}

void dragon_starts(void)
{
    u8 x = game.self;
    maria_weapon_faces(x);
    put_at_hero(x, -0x10, -0x10);
    set_box_middle(x, 5, 4);
    set_box(x, 0x10, 0x20);
    strikes_as(x, AS_ANIMAL);
    course[x] = rd(DRAGON_COURSES + obj.left[x]);
    set_pair(&dragon_pace[x], &dragon_pace_part[x], 0x0200);
    maria_weapon_starts(DRAGON_REARS, x);
}

void dragon_winds_up(void)
{
    u8 x = game.self;
    maria_weapon_moves(x);
    if (!weapon_act_ended(x, MARIA_WEAPON_ACTS)) {
        course[x] += rd(DRAGON_TURNS + obj.left[x]);
        dragon_heads(x);
        return;
    }
    obj.weapon[x] = AS_CRASH;
    weapon_act_start(obj.act[x] + 1, x, MARIA_WEAPON_ACTS);
    object_next_state(x);
}

void dragon_flies(void)
{
    u8 x = game.self;
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    add_pair(&dragon_pace[x], &dragon_pace_part[x], 0x0030);
    if ((game.frame & 7) == 0) course[x] += rd(DRAGON_BENDS + obj.left[x]);
    dragon_heads(x);
    maria_weapon_moves(x);
    if (outside_by(x, 0x30)) object_clear(x);
}

void dragon_heads(u8 x)
{
    set_speed_at(x, course[x], dragon_pace[x] << 8 | dragon_pace_part[x]);
}

/* ---- the item crash ---- */

enum { DRAGON_BODY = 0x16 };                                 /* the kind of what is in the next slot */
enum { BIG_DRAGON = 0x28, BIG_DRAGON_BODY = 0x29 };          /* pictures */
enum { DIVE_Y = 0x0D, DIVE_X = 0x0E };                       /* speeds */

u8 dragon_crash_works(void)
{
    /* 0 dragon_crash_starts, 1 dragon_crash_rises, 2 dragon_crash_waits, 3 dragon_crash_dives,
       4 dragon_crash_thunders */
    return run_state(0xD603);
}

u8 dragon_crash_starts(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return x;
    }
    if (obj.picture[HERO] != MARIA_HAND_UP) return x;
    set_box(x, 0x40, 0x40);
    strikes_as(x, AS_STRONG_CRASH);
    obj.y[x] = 0xA3;
    set_x(x, -0x3C);
    obj.sheet[x] = 1;
    obj.picture[x] = BIG_DRAGON;
    maria_weapon_flickers(x);
    set_pace(x, 0x0300);
    course[x] = 0x24;
    obj.wait[x] = 0x44;
    object_next_state(x);
    return x;
}

u8 dragon_crash_rises(void)
{
    u8 x = game.self;
    crash_circles(x);
    course[x] -= 2;
    if (--obj.wait[x] != 0) return x;
    obj.wait[x] = 0x10;
    weapon_stops(x);
    object_next_state(x);
    return x;
}

u8 dragon_crash_waits(void)
{
    u8 x = game.self;
    if (--obj.wait[x] != 0) return x;
    speed_y_nth(DIVE_Y, x, MARIA_SPEEDS_Y);
    speed_x_nth(DIVE_X, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    obj.wait[x] = 8;
    object_next_state(x);
    return x;
}

u8 dragon_crash_dives(void)
{
    u8 x = game.self;
    object_moves_yx(x);
    if (--obj.wait[x] != 0) return x;
    obj.kind[SUBWEAPONS + 1] = DRAGON_BODY;
    obj.wait[x] = 0xD0;
    crash_circles_next(x);
    return x;
}

/* The head hangs in the air, and goes off in a wide circle at the end. */
u8 dragon_crash_thunders(void)
{
    u8 x = game.self;
    crash_circles(x);
    if (obj.wait[x] == 0x30) {
        set_pace(x, 0x0340);
        course[x] = 0x38;
    }
    course[x] += 2;
    obj.wait[x]--;
    if ((obj.wait[x] & 0x1F) == 1) maria_crash_flashes(2);
    if (obj.wait[x] != 0) return x;
    object_clear(x + 1);
    object_clear(x);
    return x;
}

u8 dragon_body_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        set_box(x, 0x60, 0x60);
        strikes_as(x, AS_CRASH);
        obj.sheet[x] = 1;
        obj.picture[x] = BIG_DRAGON_BODY;
        maria_weapon_flickers(x);
        speed_y_nth(DIVE_Y, x, MARIA_SPEEDS_Y);
        speed_x_nth(DIVE_X, x, MARIA_SPEEDS_X);
        turn_speed_x_if_left(x);
        object_next_state(x);
        return x;
    }
    object_moves_yx(x);
    add_speed_y(x, 0x0018);
    obj.speed_x[x] = obj.speed_y[x];
    obj.speed_x_part[x] = obj.speed_y_part[x];
    if (SEEN_PAGE(x) == 0) return x;
    play_sound(0x37);
    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    return x;
}

/* ---- moving in circles, for the turtles' crash as well ---- */

/* The next state is a slow one. */
void crash_circles_next(u8 x)
{
    weapon_stops(x);
    set_pace(x, 0x0040);
    course[x] = 0;
    object_next_state(x);
}

void crash_circles(u8 x)
{
    set_speed_on_course(x);
    object_moves_yx(x);
}
