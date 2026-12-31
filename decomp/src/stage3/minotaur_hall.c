/* What there is in the minotaur's hall besides it: the wall that shuts the hall behind the hero, the splinters of the
 * door, the axe, the breath, the stones from the floor, the hand of the statue that the axe knocks off, and what comes
 * with its end: the light over it as it roars, the bricks that fall out of the walls, its remains. */
#include "minotaur.h"

/* A chip flies up from the floor below it, every fourth frame. */
void floor_chip_flies(u8 clock, u8 x)
{
    u8 chip;
    bool found;

    if ((clock & 3) != 0) return;
    play_sound(0x19);
    free_slot_from_30(&chip, &found);                        /* (which is always true: with no slot free it takes the */
    if (!found) return;                                      /* one behind them) */
    object_make(CHIP, x, chip);
    obj.y[chip] = 0xBE;
    obj.timer[chip] = 1;
    random_next(NULL);
    obj.v1[chip] = (game.random & 7) + obj.left[x];
}

static void hall_shakes(u16 heights, u8 n)
{
    set_pair(&layers.shake_y_high, &layers.shake_y, nth(heights, n & 3));
}

static void hall_stands_still(void)
{
    layers.shake_y = 0;
    layers.shake_y_high = 0;
}

/* ---- the wall behind the hero, which rises in four jerks ---- */

#define jerks obj.timer
#define next_jerk_in obj.v1                                  /* frames */

void closing_wall_works(u8 x)
{
    /* 0 closing_wall_set_up, 1 closing_wall_waits, 2 closing_wall_rises */
    run_nth(0xACEE, obj.state[x], x);
}

void closing_wall_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = 1;
    obj.picture[x] = 0x15;
    obj.speed_y[x] = -16;
}

void closing_wall_waits(u8 x)
{
    if (layers.x_page[0] != HALL_PAGE) return;
    play_sound(0xBA);
    obj.state[x]++;
}

/* The hero stands and waits. In the end the background has the wall. */
void closing_wall_rises(u8 x)
{
    hero.in_scene = 2;
    hero_is_led(3, 0);
    floor_chip_flies(next_jerk_in[x], x);
    if ((s8)--next_jerk_in[x] < 0) {
        next_jerk_in[x] = 0x10;
        play_sound(0x19);
        object_moves_y(x);
        if (++jerks[x] >= 4) {
            draw_picture(HALL_SHUT, 0);
            hall_stands_still();
            mark_gone(x);
            object_clear(x);
            return;
        }
    }
    hall_shakes(0xAD6B, game.frame);
}

/* ---- the splinters of the door ---- */

/* minotaur_makes_splinters has left here how it flies (obj.speed_... has where from) */
#define splinter_look obj.timer
#define flies_x obj.v2
#define flies_x_part obj.v3
#define flies_y obj.v4
#define flies_y_part obj.v5

void door_splinter_works(u8 x)
{
    if (obj.state[x] != 0) {
        gravity(x);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    object_moves(x);
    obj.speed_x[x] = flies_x[x];
    obj.speed_x_part[x] = flies_x_part[x];
    obj.speed_y[x] = flies_y[x];
    obj.speed_y_part[x] = flies_y_part[x];
    obj.picture[x] = splinter_look[x] + 0x12;
}

/* ---- the statue at the right: the axe takes a hand off it, once, when the minotaur leaps there ---- */

static void hand_falls(u8 x)
{
    add_speed_y(x, 0x20);
    object_moves(x);
}

void statue_hand_works(u8 x)
{
    enum { SET_UP, IS_ON, FALLS, BOUNCES_OFF };

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        return;
    case IS_ON: {
        u8 it = MINOTAUR_SLOT;
        while (obj.kind[it] != MINOTAUR) {
            if (++it == 0x2F) return;
        }
        if (obj.picture[it] != AXE_STRIKES || obj.x[it] < 0xB8 || obj.x_page[it] != 0 || obj.x[HERO] < 0xC0) return;
        obj.state[x]++;
        return;
    }
    case FALLS:
        hand_falls(x);
        if (obj.y[x] < 0xBC) return;
        set_speed_y(x, -0x0200);
        play_sound(0x2C);
        obj.state[x]++;
        return;
    case BOUNCES_OFF:
        hand_falls(x);
        if (obj.y_page[x] != 0) obj.state[x]++;
        return;
    }
}

/* ---- what it attacks with ---- */

/* The yellow cloud before its mouth; it grows, and so does its box. */
void minotaur_breath_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    animate(x, 0xBF4C);
    copy_place(MINOTAUR_SLOT, x);
    obj.speed_x[x] = rd(0xBF4A + obj.left[x]);
    obj.speed_y[x] = 8;
    object_moves(x);
    u8 size = (obj.picture[x] - 1) << 1;
    obj.box_w[x] = rd(0xBF51 + size);
    obj.box_h[x] = rd(0xBF52 + size);
}

/* One of the five that fly up where the axe has struck the floor; obj.timer says which. */
void floor_stone_works(u8 x)
{
    if (obj.state[x] != 0) {
        gravity(x);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xBF9B + obj.left[x]);
    obj.speed_y[x] = -32;
    object_moves(x);
    u8 its = obj.timer[x] << 2;
    set_speed_x(x, rd16(0xBF9D + its));
    set_speed_y(x, rd16(0xBF9F + its));
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* The axe is part of the minotaur's pictures; this is only where it hurts, by the picture. */
void minotaur_axe_works(u8 x)
{
    obj.timer[x]++;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (minotaur_is_seen[MINOTAUR_SLOT] == 0) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    copy_place(MINOTAUR_SLOT, x);
    u16 box = 0xC33B + (u8)((obj.picture[MINOTAUR_SLOT] - 1) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    obj.left[x] = obj.left[MINOTAUR_SLOT];
    if (obj.kind[MINOTAUR_SLOT] != MINOTAUR) object_clear(x);
}

/* ---- its end ---- */

/* The axe as it falls out of its hands. */
void dropped_axe_works(u8 x)
{
    if (obj.state[x] != 0) {
        gravity(x);
        object_moves_y(x);
        return;
    }
    object_set_up(x, NULL);
    obj.picture[x] = 4;
}

/* A column of light over it while it roars, and the hall shakes. */
void minotaur_light_works(u8 x)
{
    /* 0 object_set_up, 1 minotaur_light_waits, 2 minotaur_light_shines */
    run_nth(0xC025, obj.state[x], x);
}

void minotaur_light_waits(u8 x)
{
    if (obj.picture[MINOTAUR_SLOT] != ROARS) return;
    obj.timer[x] = 0x2E;
    obj.state[x]++;
}

void minotaur_light_shines(u8 x)
{
    copy_place(MINOTAUR_SLOT, x);
    add_y(x, -128);
    obj.left[x] = obj.left[MINOTAUR_SLOT];
    obj.picture[x] = rd(0xC085 + (obj.timer[x] & 1));
    hall_shakes(0xC087, obj.timer[x]);
    if (--obj.timer[x] != 0) return;
    hall_stands_still();
    object_clear(x);
}

/* A brick of the wall that falls out while it dies; the background has a hole there from then on. */
void loose_brick_works(u8 x)
{
    /* 0 object_set_up, 1 loose_brick_waits, 2 loose_brick_comes_off, 3 loose_brick_falls */
    run_nth(0xC0A1, obj.state[x], x);
}

void loose_brick_waits(u8 x)
{
    if (obj.state[MINOTAUR_SLOT] != DIES) return;
    mark_gone(x);
    obj.timer[x] = rd(0xC0C0 + obj.param[x]);
    obj.state[x]++;
}

void loose_brick_comes_off(u8 x)
{
    if (--obj.timer[x] != 0) return;
    obj.picture[x] = 5;
    draw_picture(WITHOUT_BRICKS + obj.param[x], 0);
    obj.state[x]++;
}

void loose_brick_falls(u8 x)
{
    animate(x, 0xC0F6);
    gravity(x);
    object_moves(x);
}

/* Its bones lie there and vanish dot by dot; then the orb comes. */
#define next_dot obj.v1

void minotaur_remains_works(u8 x)
{
    /* 0 minotaur_remains_set_up, 1 minotaur_remains_vanish */
    run_nth(0xC111, obj.state[x], x);
}

void minotaur_remains_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = 0x4D;
    obj.timer[x] = 0xC0;
}

void minotaur_remains_vanish(u8 x)
{
    if (--obj.timer[x] == 0) {
        object_make(ORB, x, LIGHT_SLOT);
        object_clear(x);
        return;
    }
    if (obj.timer[x] & 1) return;
    next_dot[x] = (next_dot[x] + 0x13) & 0x3F;               /* all 64 of a cell, in a mixed order */
    minotaur_remains_lose_dots(next_dot[x]);
}

/* One dot of each cell of its picture. */
void minotaur_remains_lose_dots(u8 dot)
{
    enum { CELLS = 7 };
    dots_choose(dot);
    for (u8 cell = 0; cell < CELLS; cell++) dots_clear_by_number(cell, 0xC1AF);
}
