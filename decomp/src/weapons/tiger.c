/* The item crash of Maria's cat: a white tiger. It runs in from behind, she jumps on its back, and they race through
 * the screen, back again on another height, and in once more, where she gets off as they pass the place she was. */
#include "crashes.h"

enum { TIGER = 0x25, TIGER_AS_SHE_MOUNTS = 0x24 };           /* pictures */
enum { TIGER_WITH_MARIA = 0xD3D1, MARIA_ON_TIGER = 0x53 };   /* pictures of both, by hers from this one on */
enum { MIDDLE_Y = 0x68 };

u8 tiger_works(void)
{
    /* 0 tiger_starts, 1 tiger_comes, 2 and 3 tiger_charges, 4 tiger_brings_back */
    return run_state(0xD279);
}

u8 tiger_starts(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT || obj.y_page[HERO] == 1) {
        object_clear(x);
        return x;
    }
    if (obj.picture[HERO] != MARIA_HAS_CALLED) return x;
    maria_crash_flashes(0);
    set_box(x, 0x10, 0x20);
    set_box_middle(x, 0, 0);
    strikes_as(x, AS_CRASH);
    maria_weapon_faces(x);
    obj.y[x] = obj.y[HERO];
    obj.timer[x] = obj.y[HERO];                              /* (nobody reads where she was) */
    obj.v1[x] = obj.x[HERO];
    obj.sheet[x] = 1;
    obj.picture[x] = TIGER;
    tiger_runs_in(x);
    return x;
}

/* From the side it doesn't face; its next state begins. */
void tiger_runs_in(u8 x)
{
    set_x(x, nth(0xD3CD, obj.left[x]));
    from_the_edge(x);
    object_next_state(x);
    speed_x_nth(8, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    play_sound(rd(0xD305 + (obj.speed_x[x] >> 7)));
}

static bool tiger_at_maria(u8 x)
{
    return obj.x_page[x] == 0 && (u8)(obj.x[x] - obj.x[HERO] + 0x10) < 0x20;
}

u8 tiger_comes(void)
{
    u8 x = game.self;
    maria_weapon_moves(x);
    if (obj.state[HERO] != HURT && obj.y_page[HERO] != 1) {
        if (hero.crash_sign == SHE_IS_ON) {
            obj.picture[x] = TIGER_AS_SHE_MOUNTS;
            hero.crash_sign = 0;
            object_next_state(x);
            return x;
        }
        if (tiger_at_maria(x)) {
            hero.crash_sign = HERE_I_AM;
            return x;
        }
    }
    if (!tiger_on_screen(x)) object_clear(x);
    return x;
}

bool tiger_on_screen(u8 x)
{
    if (SEEN_PAGE(x) == 0) return true;
    return SEEN_PAGE(x) == 0xFF ? SEEN_LOW(x) >= 0xD0 : SEEN_LOW(x) < 0x30;
}

/* Through the screen; then from the other side, as far above the middle as it was below. */
u8 tiger_charges(void)
{
    u8 x = game.self;
    tiger_with_maria(x);
    maria_weapon_moves(x);
    if (tiger_on_screen(x)) return x;
    obj.y[x] = MIDDLE_Y - obj.y[x] + MIDDLE_Y;
    obj.left[x] = (obj.left[x] ^ 1) & 1;
    tiger_runs_in(x);
    return x;
}

u8 tiger_brings_back(void)
{
    u8 x = game.self;
    maria_weapon_moves(x);
    tiger_alone(x);
    if (hero.crash_sign == 0) {
        tiger_with_maria(x);
        if (tiger_at_maria(x)) {
            hero.crash_sign = HERE_I_AM;
            tiger_alone(x);
            return x;
        }
    }
    if (!tiger_on_screen(x)) object_clear(x);
    return x;
}

void tiger_with_maria(u8 x)
{
    obj.picture[x] = rd(TIGER_WITH_MARIA + (u8)(obj.picture[HERO] - MARIA_ON_TIGER));
}

void tiger_alone(u8 x)
{
    obj.picture[x] = TIGER;
}
