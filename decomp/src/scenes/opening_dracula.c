/* More of the opening's objects (opening_pictures.c has the others, and the list of them): Dracula rises from the
 * coffin and flies up as a bat; a bat comes out of the castle, close by, and there are two; the camera climbs the
 * hill to the castle in front of the moon, where two bats arrive.
 *
 * Up to three pictures lie in the background's map: two beside each other (layers.x_high) and one below
 * (layers.y_high). */
#include "../system/system.h"

enum { ANIMATIONS = 0x8EED };                                /* by number: animate_nth */
enum { TURNS_INTO_BAT = 3, COMES_OUT, COMES_NEAR, FLIES_UP, FLIES_LOW,
       ARRIVES = 0x0A, TURNS_FROM_LEFT, TURNS_FROM_RIGHT, SMALL_BAT };
enum { FIGURES = 3 };                                        /* obj.sheet */
enum { SECOND_BAT = 0x1E, SECOND_BAT_KIND = 0x0B };

static bool figure_animation_ends(u8 animation, u8 x)
{
    bool ended;
    animate_nth(animation, x, ANIMATIONS, &ended);
    return ended;
}

/* From one screen further down, two pixels a frame. */
static bool view_is_up(void)
{
    layers.y_high[0] = 0;
    layers.y[0] -= 2;
    return layers.y[0] == 0;
}

/* ---- Dracula ---- */

void dracula_rises(u8 x)
{
    enum { STARTS, RISES, BECOMES_BAT, FLIES, STILL_FLIES };
    enum { DRACULA = 0x2F, MIDDLE = 0x80 };
    switch (obj.state[x]) {
    case STARTS:
        obj.state[x]++;
        obj.speed_y[x] = -1;
        obj.picture[x] = DRACULA;
        obj.sheet[x] = FIGURES;
        layers.x_high[0]++;
        layers.y_high[0]++;
        colors_animate(0x0B, 2);
        colors_set_one(6, 1);
        u8 number = colors.number[2];                        /* the two change places: which comes first counts */
        colors.number[2] = colors.number[0];
        colors.number[0] = number;
        return;
    case RISES:
        object_moves(x);
        if (obj.y[x] < MIDDLE) obj.state[x]++;
        return;
    case BECOMES_BAT:
        if (figure_animation_ends(TURNS_INTO_BAT, x)) obj.state[x]++;
        return;
    case FLIES:
        object_moves(x);
        if (!view_is_up()) return;
        layers.x_high[0]--;
        layers.y_high[0]++;
        obj.state[x]++;
        return;
    case STILL_FLIES:
        object_moves(x);
        if (view_is_up()) obj.state[x]++;
        return;
    }
}

/* ---- the bats that leave ---- */

static void bat_flies_off(u8 animation, u8 x)
{
    animate_nth(animation, x, ANIMATIONS, NULL);
    object_moves(x);
}

void bat_leaves_castle(u8 x)
{
    enum { CASTLE_LIT_UP, WAITS, IN_THE_DISTANCE, NEAR };
    enum { ROUNDS = 4 };
    switch (obj.state[x]) {
    case CASTLE_LIT_UP:
        obj.sheet[x] = FIGURES;
        layers.x_high[0]++;
        obj.speed_y[x] = -1;
        obj.timer[x] = 0x10;
        break;
    case WAITS:
        if (--obj.timer[x] != 0) return;
        obj.timer[x] = ROUNDS;
        layers.x_high[0] = 0;
        break;
    case IN_THE_DISTANCE:
        if (!figure_animation_ends(COMES_OUT, x)) return;
        break;
    case NEAR:
        if (!figure_animation_ends(COMES_NEAR, x) || --obj.timer[x] != 0) return;
        obj.kind[SECOND_BAT] = SECOND_BAT_KIND;
        break;
    default:
        bat_flies_off(FLIES_UP, x);
        if ((s8)obj.y_page[x] < 0) object_clear(x);
        return;
    }
    obj.state[x]++;
}

void bat_second_leaves(u8 x)
{
    enum { HIGH_UP = 0x50, LIFT = -0x0004 };
    if (obj.state[x] == 0) {
        obj.speed_x[x]++;
        obj.speed_x_part[x] = 0x40;
        obj.state[x]++;
        return;
    }
    bat_flies_off(obj.y[x] >= HIGH_UP ? FLIES_LOW : FLIES_UP, x);
    add_speed_y(x, LIFT);
    if ((s8)obj.y_page[x] < 0) object_clear(x);
}

/* ---- up the hill ---- */

/* The dark in front of it opens to both sides like a pair of shutters, and the camera starts to climb. */
void view_climbs_to_castle(u8 x)
{
    enum { SHUT, WAITS, OPENS, CLIMBS };
    enum { LEFT_SHUTTER = 0x10, RIGHT_SHUTTER, HILL_AND_SKY = 0x12 /* game.raster */ };
    switch (obj.state[x]) {
    case SHUT:
        obj.state[x]++;
        obj.speed_x[LEFT_SHUTTER]--;
        obj.speed_x[RIGHT_SHUTTER]++;
        obj.timer[x] = 0x40;
        game.raster = HILL_AND_SKY;
        game.raster_line = 0;
        layers.y[2] = 0x38;
        layers.x_high[0]++;
        layers.y[0] = 0x68;
        return;
    case WAITS:
        if (--obj.timer[x] == 0) obj.state[x]++;
        return;
    case OPENS:
        object_moves(LEFT_SHUTTER);
        object_moves(RIGHT_SHUTTER);
        if (game.raster != 0 && --layers.y[2] == 0) game.raster = 0;
        if (--layers.y[0] != 0) return;
        object_clear(LEFT_SHUTTER);
        object_clear(RIGHT_SHUTTER);
        layers.x_high[0] = 0;
        layers.y_high[0]++;
        obj.state[x]++;
        return;
    case CLIMBS:
        layers.y_high[0] = 0;
        if (--layers.y[0] == 0) obj.state[x]++;
        return;
    }
}

/* ---- the bats that arrive ---- */

void bat_next_state(u8 x)
{
    enum { ROUNDS = 8 };
    obj.timer[x] = ROUNDS;
    obj.state[x]++;
}

void bat_turns_up(u8 x)
{
    obj.speed_y_part[x] = 0xB0;
    obj.speed_y[x]--;
    bat_next_state(x);
}

void bat_stays_at_castle(u8 x)
{
    animate_nth(SMALL_BAT, x, ANIMATIONS, NULL);
}

static bool bat_has_come(u8 animation, u8 x)
{
    object_moves(x);
    return figure_animation_ends(animation, x) && --obj.timer[x] == 0;
}

static void bat_comes(u8 x, u8 turns, u8 hardly_moves)
{
    switch (obj.state[x]) {
    case 1:
        if (bat_has_come(ARRIVES, x)) bat_turns_up(x);
        return;
    case 2:
        if (!bat_has_come(turns, x)) return;
        obj.speed_x_part[x] = hardly_moves;
        set_speed_y(x, -0x0001);
        bat_next_state(x);
        return;
    default:
        bat_stays_at_castle(x);
        return;
    }
}

void bat_comes_from_left(u8 x)
{
    if (obj.state[x] != 0) {
        bat_comes(x, TURNS_FROM_LEFT, 0x01);
        return;
    }
    obj.sheet[x] = FIGURES;
    obj.speed_x_part[x] = 0x70;
    bat_next_state(x);
}

void bat_comes_from_right(u8 x)
{
    if (obj.state[x] != 0) {
        bat_comes(x, TURNS_FROM_RIGHT, 0xFF);
        return;
    }
    obj.sheet[x] = FIGURES;
    obj.speed_x_part[x] = 0x90;
    obj.speed_x[x]--;
    bat_next_state(x);
}
