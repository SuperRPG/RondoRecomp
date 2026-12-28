/* What belongs to the werewolf (werewolf.c): the four shadows that trail behind it, its fist, its fireball, and the
 * fire of its last blow. */
#include "werewolf.h"

/* what the shadows do: their obj.timer */
enum { SHADOWS_HIDE, SHADOWS_FOLLOW, SHADOWS_BURN };
enum { THIN_PALETTE = 0x10 };                                /* obj.palette: to be seen in every other frame only */

/* ---- its shadows: four objects that are where it was some frames ago ---- */

#define shadow_mode obj.timer
#define shadow_number obj.v1

static void shadows_all(u8 mode)
{
    for (u8 slot = SHADOWS_SLOT; slot < SHADOWS_SLOT_END; slot++) shadow_mode[slot] = mode;
}

void werewolf_trail_burns(void)
{
    shadows_all(SHADOWS_BURN);
}

void werewolf_trail_follows(void)
{
    shadows_all(SHADOWS_FOLLOW);
}

void werewolf_trail_stops(void)
{
    shadows_all(SHADOWS_HIDE);
}

void werewolf_trail_ends(void)
{
    for (u8 slot = SHADOWS_SLOT; slot < SHADOWS_SLOT_END; slot++) {
        if (shadow_mode[slot] == SHADOWS_BURN) {
            obj.kind[slot] = SHADOW_FLAMES;
            obj.state[slot] = 0;
        } else {
            object_clear(slot);
        }
    }
}

void werewolf_shadow_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        shadow_number[x] = x - SHADOWS_SLOT;
        return;
    }
    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    if ((obj.x_page[WOLF_SLOT] | obj.y_page[WOLF_SLOT]) != 0) {
        werewolf_shadow_hides(x);
        return;
    }
    /* 0 werewolf_shadow_hides, 1 werewolf_shadow_follows, 2 werewolf_shadow_burns */
    run_nth(0xB6BF, shadow_mode[x], x);
}

/* `frames`: how long ago, for each of the four. */
static void shadow_put(u8 x, u16 frames)
{
    u8 ago = rd(frames + shadow_number[x]);
    obj.x[x] = rd(TRAIL_X + ago);
    obj.y[x] = rd(TRAIL_Y + ago);
    obj.left[x] = obj.left[WOLF_SLOT];
}

void werewolf_shadow_hides(u8 x)
{
    obj.picture[x] = 0;
}

void werewolf_shadow_follows(u8 x)
{
    shadow_put(x, 0xB736);
    obj.sheet[x] = obj.sheet[WOLF_SLOT];
    obj.picture[x] = obj.picture[WOLF_SLOT];
    obj.palette[x] = THIN_PALETTE;
}

/* Rings of fire, smaller and smaller. */
void werewolf_shadow_burns(u8 x)
{
    shadow_put(x, 0xB73A);
    obj.sheet[x] = 7;
    animate(x, nth(0xB73E, shadow_number[x]));
}

/* ---- its fist, or whatever it strikes with: not to be seen, and only there in some of its pictures ---- */

void werewolf_fist_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place(WOLF_SLOT, x);
    u16 box = 0xB9DF + (u8)((obj.picture[WOLF_SLOT] - 1) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    obj.left[x] = obj.left[WOLF_SLOT];
    obj.side[x] = (obj.box_w[x] | obj.box_h[x]) != 0 ? obj.side[WOLF_SLOT] : 0;
    if (obj.kind[WOLF_SLOT] != WEREWOLF) object_clear(x);
}

/* ---- its fireball ---- */

/* At where the hero is now; there is a picture for each of 32 angles. */
void werewolf_fireball_works(u8 x)
{
    if (obj.state[x] != 0) {
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    u8 angle = angle_to_hero(x);
    obj.picture[x] = (angle >> 3) + 1;
    SET16(tmp[0], 0x0600);
    set_speed_by_angle(angle, x);
    play_sound(0x2E);
}

/* ---- the fire of its crash: three pillars, one after another ---- */

#define fire_number obj.timer
#define fire_angle obj.v1
#define fire_wait obj.v2                                     /* frames, until it comes and then until it is over */

void werewolf_fire_works(u8 x)
{
    /* 0 werewolf_fire_starts, 1 werewolf_fire_waits, 2 werewolf_fire_shoots_up */
    run_nth(0xB811, obj.state[x], x);
}

void werewolf_fire_starts(u8 x)
{
    enum { PLACES = 0xB82F };                                /* how far to the side, and how late */
    object_set_up(x, NULL);
    u16 its = PLACES + (u8)(fire_number[x] << 1);
    obj.speed_x[x] = rd(its);
    fire_wait[x] = rd(its + 1);
    object_moves_x(x);
}

void werewolf_fire_waits(u8 x)
{
    if (--fire_wait[x] != 0) return;
    fire_wait[x] = 0x20;
    obj.state[x]++;
}

/* Up and down so fast that it flickers. */
void werewolf_fire_shoots_up(u8 x)
{
    SET16(tmp[0], 0x2000);
    cosine_times(fire_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    fire_angle[x] += 0x20;
    if (--fire_wait[x] == 0) object_clear(x);
}

/* ---- and the sixteen embers that fly off ---- */

void werewolf_ember_works(u8 x)
{
    enum { SPEEDS = 0xB8A8 };
    if (obj.state[x] != 0) {
        animate(x, 0xB8E8);
        falls_freely(x);
        return;
    }
    object_set_up(x, NULL);
    u16 speeds = SPEEDS + (u8)(obj.timer[x] << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
}
