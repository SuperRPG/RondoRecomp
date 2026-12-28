/* The corridor before the minotaur's hall: a wall at its far left with a roast behind it, and a dead man who still sits
 * at his table. */
#include "../level/rooms.h"

enum { HERO_TOUCHES = 1, HIT_BY_WEAPON = 5, HIT_BY_WHIP = 5 };        /* obj.hit_by */
enum { CHIP = 0x9A, SCORE = 0x9F };                          /* kinds */
enum { HERO_IS_RIGHT = 1 };                                  /* way_to_hero */

/* ---- the wall: three blows of the whip break it, from the top down; what is behind it heals the hero ---- */

enum { WALL_IS_WHOLE = 2, BLOWS = 3 };                       /* draw_picture: and one more for each blow */
enum { WALL_IS_BROKEN = 1 };                                 /* game.stage_flag */

#define blows_taken obj.timer

void meat_wall_works(u8 x)
{
    /* 0 meat_wall_set_up, 1 meat_wall_stands, 2 wall_meat_lies */
    run_nth(0xAD85, obj.state[x], x);
}

void meat_wall_set_up(u8 x)
{
    if (game.stage_flag & WALL_IS_BROKEN) {
        object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    obj.box_y[x] = 0xE8;
    draw_picture(WALL_IS_WHOLE, 0);
}

/* Its box is only the piece that breaks next. No other weapon does anything to it. */
void meat_wall_stands(u8 x)
{
    if (SEEN_PAGE(x) != 0) {
        draw_picture(WALL_IS_WHOLE + blows_taken[x], 0);     /* it may be just scrolling in */
        return;
    }
    if (obj.hit_by[x] != HIT_BY_WHIP) return;
    obj.v11[x] = 0x18;
    draw_picture(WALL_IS_WHOLE + blows_taken[x] + 1, 0);
    play_sound(0x19);
    meat_wall_sheds_chips(x);
    if (++blows_taken[x] < BLOWS) {
        u16 its = 0xAE02 + (blows_taken[x] << 1);
        obj.box_y[x] = rd(its);
        obj.picture[x] = rd(its + 1);
        return;
    }
    game.stage_flag = WALL_IS_BROKEN;
    obj.box_y[x] = 0;
    obj.box_w[x] = 0x10;
    obj.box_h[x] = 0x10;
    obj.picture[x] = 0x17;                                   /* the roast */
    obj.state[x]++;
}

/* From the piece that breaks, to both sides. */
void meat_wall_sheds_chips(u8 x)
{
    enum { CHIPS = 8 };
    u8 chip;

    obj.y[x] += obj.box_y[x];
    for (u8 n = CHIPS; n != 0 && free_slot_from_30(&chip, NULL); n--) {
        object_make(CHIP, x, chip);
        game.self = x;
        obj.speed_x[chip] = rd(0xAE4E + (n & 1));
        object_moves_x(chip);
        obj.timer[chip] = 1;
        obj.v1[chip] = n - 1;
    }
    obj.y[x] -= obj.box_y[x];
}

/* Health to the full; who has that already gets points. */
void wall_meat_lies(u8 x)
{
    enum { FULL_HEALTH = 0x5C, WORTH_FOOD = 3 };             /* which score number */
    if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HIT_BY_WEAPON) return;
    if (game.health != FULL_HEALTH) {
        game.health = FULL_HEALTH;
        object_clear(x);
        return;
    }
    play_sound(0x0B);
    obj.kind[x] = SCORE;
    obj.timer[x] = WORTH_FOOD;
    obj.state[x] = 0;
}

/* ---- nobody places this one, so what it was for isn't seen: it flickers for four frames when another object has put
 * it into that state, and passes that on to the object in the slot it was given ---- */

void passed_on_flicker_works(u8 x)
{
    enum { SET_UP, WAITS, FLICKERS };

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.picture[x] = 0;
        obj.timer[x] = 4;
        return;
    case WAITS:
        return;
    case FLICKERS:
        obj.picture[x] = rd(0xAEB4 + (obj.timer[x] & 1));
        if (--obj.timer[x] == 0) obj.state[x]++;
        return;
    default: {
        u8 next = obj.param[x];
        if (next == 0) return;
        obj.state[next] = FLICKERS;
        object_clear(x);
        return;
    }
    }
}

/* ---- the dead man on his chair: when he is touched or struck, he falls apart and crumbles to dust. A blow from the
 * left pushes him to the right first, chair and all ---- */

#define crumbled_row obj.v1

void seated_dead_works(u8 x)
{
    enum { SET_UP, SITS, FALLS_APART, IS_A_HEAP, CRUMBLES, SLIDES };

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        return;
    case SITS:
        if (obj.hit_by[x] == 0) return;
        if (obj.hit_by[x] >= HIT_BY_WEAPON && !(way_to_hero(x) & HERO_IS_RIGHT)) {
            obj.speed_x[x] = 4;
            obj.timer[x] = 0x10;
            mark_gone(x);
            obj.v2[x]++;                                     /* (nothing here looks at this) */
            obj.state[x] = SLIDES;
            return;
        }
        if (obj.hit_by[x] < HIT_BY_WEAPON) mark_gone(x);     /* (struck from the right, he will sit here again) */
        obj.state[x]++;
        return;
    case FALLS_APART:
        if (!animation_ended(x, 0xAF8A)) return;
        obj.state[x]++;
        obj.timer[x] = 0x10;
        tiles_copy(0, 5);
        return;
    case IS_A_HEAP:
        if (--obj.timer[x] != 0) return;
        obj.state[x]++;
        obj.timer[x] = 0x40;
        obj.picture[x] = 0x0F;
        return;
    case CRUMBLES:
        if (--obj.timer[x] == 0) {
            object_clear(x);
            return;
        }
        if ((obj.timer[x] & 7) != 0) return;
        obj.y[x]++;
        crumbled_row[x] = (obj.timer[x] >> 3) + 0xC8;
        for (int part = 0; part < 4; part++) seated_dead_loses_row(x);
        return;
    default:                                                 /* SLIDES, slower and slower */
        object_moves(x);
        add_speed_x(x, -0x0034);
        if (--obj.timer[x] == 0) obj.state[x] = FALLS_APART;
        return;
    }
}

/* The lowest row of dots that is left is taken out of his picture as he sinks: here in one part of it. */
void seated_dead_loses_row(u8 x)
{
    enum { PICTURE = 0x0F00 };
    vdc_select_write();
    chip_put(PICTURE + crumbled_row[x]);
    crumbled_row[x] += 0x10;
    vdc_select_data();
    chip_put(0);
}
