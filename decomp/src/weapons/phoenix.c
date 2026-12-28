/* The item crash of Maria's red birds: a phoenix. It comes down behind her, she gets on, and it carries her up a
 * little; from there it rains balls of fire all over the screen, for two seconds. Then she jumps off, and it shoots up
 * and away. */
#include "crashes.h"

enum { FIRE_BALL = 0x15 };                                   /* the kind */
enum { PHOENIX = 0x23, PHOENIX_WITH_MARIA = 0x22, FIRST_FIRE_PICTURE = 0x31 };
enum { FIRES = SUBWEAPONS + 1, FIRE_SLOTS = 9 };
enum { FIRE_PLACES = 0xD580, FIRE_PICTURES = 0xD57C };       /* 16 places, y and x each; 4 pictures */

#define phoenix_wait obj.anim_wait
#define fire_next_slot obj.timer
#define fire_next_place obj.v1

u8 phoenix_works(void)
{
    /* 0 phoenix_starts, 1 phoenix_comes, 2 phoenix_carries_off, 3 phoenix_rains_fire, 4 phoenix_leaves */
    return run_state(0xD3D9);
}

u8 phoenix_starts(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT || obj.y_page[HERO] == 1) {
        object_clear(x);
        return x;
    }
    if (obj.picture[HERO] != MARIA_HAS_CALLED) return x;
    maria_crash_flashes(3);
    hero.kept_sprite_order = game.sprite_order;
    game.sprite_order = 2;
    set_box(x, 0x20, 0x20);
    set_box_middle(x, 0x20, 0x0C);
    strikes_as(x, AS_CRASH);
    maria_weapon_faces(x);
    obj.x[x] = obj.x[HERO];
    obj.sheet[x] = 1;
    obj.picture[x] = PHOENIX;
    speed_y_nth(8, x, MARIA_SPEEDS_Y);
    object_next_state(x);
    return x;
}

u8 phoenix_comes(void)
{
    u8 x = game.self;
    object_moves_yx(x);
    if (obj.state[HERO] != HURT && obj.y_page[HERO] != 1) {
        if (hero.crash_sign == SHE_IS_ON) {
            obj.picture[x] = PHOENIX_WITH_MARIA;
            hero.crash_sign = 0;
            speed_y_nth(9, x, MARIA_SPEEDS_Y);
            phoenix_wait[x] = 0x20;
            object_next_state(x);
            return x;
        }
        if (obj.y_page[x] == 0 && (u8)(obj.y[x] - obj.y[HERO] + 8) < 0x10) {
            hero.crash_sign = HERE_I_AM;
            return x;
        }
    }
    if (obj.y_page[x] == 1 && obj.y[x] < 0xC0) object_clear(x);
    return x;
}

u8 phoenix_carries_off(void)
{
    u8 x = game.self;
    object_moves_yx(x);
    if (obj.y_page[x] == 0xFF) set_y(x, 0);
    if (--phoenix_wait[x] != 0) return x;
    weapon_stops(x);
    phoenix_wait[x] = 0x80;
    play_sound(0x34);
    object_next_state(x);
    return x;
}

/* A ball every other frame, as long as there is a slot. */
u8 phoenix_rains_fire(void)
{
    u8 x = game.self;
    object_moves_yx(x);
    if (--phoenix_wait[x] == 0) {
        speed_y_nth(0x0A, x, MARIA_SPEEDS_Y);
        hero.crash_sign = HERE_I_AM;
        obj.picture[x] = PHOENIX;
        object_next_state(x);
        return x;
    }
    if ((phoenix_wait[x] & 0x1F) == 0x1F) maria_crash_flashes(3);
    u8 fire = FIRES + fire_next_slot[x];
    if (game.frame & 1 || obj.kind[fire] != 0) return x;
    obj.kind[fire] = FIRE_BALL;
    u16 place = FIRE_PLACES + (u8)(fire_next_place[x] << 2);
    set_y(fire, rd16(place));
    SET16(tmp[2], rd16(place + 2));
    set_x(fire, PTR(tmp[2]) + (game.frame & 7));
    obj.sheet[fire] = 1;
    obj.picture[fire] = FIRST_FIRE_PICTURE;
    speed_x_nth(4, fire, MARIA_SPEEDS_X);
    turn_speed_x_if_left(fire);
    speed_y_nth(0x0B, fire, MARIA_SPEEDS_Y);
    obj.weapon[fire] = AS_RAIN;
    fire_next_place[x] = (fire_next_place[x] + 1) & 0x0F;
    if (++fire_next_slot[x] >= FIRE_SLOTS) fire_next_slot[x] = 0;
    return x;
}

u8 phoenix_leaves(void)
{
    u8 x = game.self;
    maria_weapon_moves(x);
    if (obj.y_page[x] != 0xFF) return x;
    game.sprite_order = hero.kept_sprite_order;
    object_clear(x);
    return x;
}

/* Its box is far bigger than the ball, a good part of the screen; it can hit again every eighth frame. */
u8 phoenix_fire_works(void)
{
    u8 x = game.self;
    set_box(x, 0x70, 0x60);
    set_box_middle(x, 0x70, 0x0C);
    obj.picture[x] = rd(FIRE_PICTURES + (((x & 1) ^ game.frame) & 3));
    maria_weapon_moves(x);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return x;
    }
    obj.side[x] = (game.frame & 7) == 0;
    return x;
}
