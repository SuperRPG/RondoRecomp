/* The ground in the caves of stage 3' that gives way.
 *
 * In the cave with the skeleton of a giant beast, a strip of grass gives a little under the hero's feet, and the
 * beast's hand lies across a gap, on a column of rocks. The whip breaks the column: then the hand drops, and the gap
 * is open from above and from the side.
 *
 * In the cave with the mud, round stones between the platforms fall when the hero has stood on them for half a second;
 * and a piece of ground hangs from the ceiling on vines: when a weapon cuts these it comes down, and can be walked
 * on. */
#include "objects.h"

enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 3, WHIP = 5, WEAPONS = 5 };      /* obj.hit_by */
enum { SCENERY_SHEET = 6 };                                  /* obj.sheet */

static bool hero_touches(u8 x)
{
    return obj.hit_by[x] >= HERO_TOUCHES && obj.hit_by[x] < HERO_TOUCHES_END;
}

/* The tile that the background has at a place of its map, but for its color. */
static u8 tile_at(u16 cell)
{
    vdc_select_read();
    io_wr(0x0002, cell);
    io_wr(0x0003, cell >> 8);
    vdc_select_data();
    u8 tile = io_rd(0x0002);
    io_read(0x0003);
    return tile;
}

/* ---- the strip of grass: twelve pieces, each an object ---- */

#define ledge_piece obj.param
#define ledge_pressed obj.timer                              /* 2 since this frame, 1 for longer, 0 not */

/* Pressed down, a piece is drawn lower in the background, and the object shows its grass. (What it does to the hero's
 * box at the start may be a mistake, and meant for its own.) */
void soft_ledge_works(u8 x)
{
    enum { AS_USUAL = 0x1A, PRESSED = 0x26 };                /* the first of twelve pictures of the background */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_y[HERO] = 4;
        obj.side[x] |= 0x80;
        return;
    }
    if (ledge_pressed[x] == 2) {
        ledge_pressed[x]--;
        draw_picture(PRESSED + ledge_piece[x], 0);
    }
    if (hero_touches(x)) {
        if (ledge_pressed[x] != 0) return;
        ledge_pressed[x] = 2;
        obj.picture[x] = rd(0xD175 + ledge_piece[x]);
        return;
    }
    if (ledge_pressed[x] == 0) return;
    ledge_pressed[x] = 0;
    draw_picture(AS_USUAL + ledge_piece[x], 0);
    obj.picture[x] = 0;
}

/* ---- the column of rocks ---- */

enum { COLUMN = 9, COLUMN_BROKEN };                          /* pictures for the background */

void rock_column_works(u8 x)
{
    /* 0 rock_column_set_up, 1 rock_column_stands */
    run_nth(0xD0AA, obj.state[x], x);
}

void rock_column_set_up(u8 x)
{
    object_set_up(x, NULL);
    draw_picture(COLUMN, 0);
}

static void chips_fly_from(u8 x, u8 across, u8 down)
{
    obj.speed_x[x] = across;
    obj.speed_y[x] = down;
    object_moves(x);
    hero_splash_drops(1, x);
}

/* As long as it can't be seen it is drawn again and again: the camera brings the room's own background. */
void rock_column_stands(u8 x)
{
    if (SEEN_PAGE(x) != 0) {
        draw_picture(COLUMN, 0);
        return;
    }
    if (obj.hit_by[x] != WHIP) return;
    draw_picture(COLUMN_BROKEN, 0);
    play_sound(0x19);
    obj.speed_y[x] = -16;
    object_moves_y(x);
    hero_splash_drops(1, x);
    chips_fly_from(x, 4, 0x10);
    chips_fly_from(x, -8, 0x10);
    mark_gone(x);
    object_clear(x);
}

/* ---- the hand ---- */

#define hands_column obj.param                               /* the slot of the column of rocks */

static void gap_opens(void)
{
    enum { SHAPE_OF_HAND = 0x7D4C, GAP = 0x0C };             /* the shape of a tile, and a picture */
    wr(SHAPE_OF_HAND, 0);
    draw_picture(GAP, 0);
}

void giant_hand_works(u8 x)
{
    enum { LIES = 1, FALLS, HANGS };                         /* states */
    enum { FLAT = 1, HANGING = 3 };                          /* pictures */

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.sheet[x] = SCENERY_SHEET;
        obj.picture[x] = FLAT;
        if (!giant_hand_should_fall(x)) return;
        obj.picture[x] = HANGING;
        obj.state[x] = HANGS;
        break;
    case LIES:
        if (!giant_hand_should_fall(x)) return;
        obj.state[x]++;
        break;
    case FALLS:
        if (animation_ended(x, 0xD44A)) obj.state[x]++;
        return;
    default:
        if (!giant_hand_should_fall(x)) return;
        break;
    }
    gap_opens();
}

/* The column is broken, and can no longer be seen in the background either. */
bool giant_hand_should_fall(u8 x)
{
    enum { CELL = 0x0418, TILE_OF_COLUMN = 0x19 };
    return tile_at(CELL) != TILE_OF_COLUMN && obj.kind[hands_column[x]] == 0;
}

/* ---- the round stones ---- */

void sinking_stone_works(u8 x)
{
    enum { WAITS = 1, IS_STOOD_ON, FALLS };                  /* states; after them it sinks */
    enum { PICTURE = 0x11 };
    enum { IN_MUD = 0xBA, FLICKERS = 0xC2 };                 /* obj.y */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = SCENERY_SHEET;
        obj.picture[x] = PICTURE;
        return;
    }
    bool hero_on_it = sinking_stone_carries_hero(x);
    switch (obj.state[x]) {
    case WAITS:
        if (!hero_on_it) return;
        obj.timer[x] = 0x20;
        mark_gone(x);
        obj.state[x]++;
        return;
    case IS_STOOD_ON:
        if (--obj.timer[x] == 0) obj.state[x]++;
        return;
    case FALLS:
        add_speed_y(x, 0x0014);
        object_moves(x);
        if (obj.y[x] < IN_MUD) return;
        obj.state[x]++;
        set_speed_y(x, 0x0040);
        return;
    default:
        object_moves(x);
        if (obj.y[x] < FLICKERS) return;
        if (obj.y_page[x] != 0) {
            object_clear(x);
            return;
        }
        obj.picture[x] ^= PICTURE;
        return;
    }
}

/* Only from above: it doesn't stand in the way of a hero who is below. */
bool sinking_stone_carries_hero(u8 x)
{
    enum { HERO_BELOW = 2 };                                 /* way_to_hero */

    if (way_to_hero(x) & HERO_BELOW) return false;
    SET16(tmp[8], 0x1E11);
    return hero_lands_on(x);
}

/* ---- the ground on the vines ---- */

enum { VINES_ARE_CUT = 0x80 };                               /* game.switches: when the room comes again */
enum { VINES_HOLD = 1, VINES_FALL = 2 };                     /* states */

void vines_hold_ground(u8 x)
{
    enum { CUT = 0x21 };                                     /* a picture */

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        if (!(game.switches & VINES_ARE_CUT)) return;
        obj.picture[x] = CUT;
        obj.state[x] += 2;
        return;
    case VINES_HOLD:
        if (obj.hit_by[x] >= WEAPONS) obj.state[x]++;
        return;
    case VINES_FALL:
        if (animation_ended(x, 0xD3D3)) obj.state[x]++;
        return;
    }
}

#define grounds_vines obj.param                              /* the slot of the vines */

/* Once it has landed it is part of the background: it is drawn into that, again whenever it isn't there. */
void hanging_ground_works(u8 x)
{
    enum { HANGS = 1, FALLS };                               /* states; after them it lies */
    enum { LANDS_AT = 0x7E };                                /* obj.y */
    enum { LANDED = 0x1E };                                  /* a picture; and the one for the background */
    enum { GROUND = 0x0D, CELL = 0x0394, TILE_OF_GROUND = 0xD0 };

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        if (!(game.switches & VINES_ARE_CUT)) return;
        obj.picture[x] = LANDED;
        obj.state[x]++;
        break;
    case HANGS:
        if (obj.state[grounds_vines[x]] != VINES_FALL) return;
        game.switches |= VINES_ARE_CUT;
        obj.state[x]++;
        return;
    case FALLS:
        animate(x, 0xD391);
        add_speed_y(x, 0x0028);
        object_moves(x);
        if (obj.y[x] < LANDS_AT) return;
        break;
    default:
        if (layers.x_page[0] == 0 && tile_at(CELL) != TILE_OF_GROUND) draw_picture(GROUND, 0);
        return;
    }
    obj.y[x] = LANDS_AT;
    obj.state[x]++;
    draw_picture(GROUND, 0);
}
