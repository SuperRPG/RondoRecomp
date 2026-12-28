/* What a room's background does each frame. The camera has given layer 0, the level itself, its speed; here all layers
 * move by theirs, and what comes into the map at the edges is drawn (map_columns.c, map_drawing.c). The other layers
 * are the scenery behind the level: they go slower than it, or drift on their own, as clouds and water do. Which part
 * of the screen shows which layer is up to the raster splits (game.raster).
 *
 * All of them share the video chip's one map, one above the other. So where there is scenery, only the rows that the
 * level has on the screen are drawn for it, and the scenery's rows for its layer; what is the same everywhere isn't
 * drawn anew. */
#include "backgrounds.h"

/* a copy's tables and what it calls */
const Copy MAIN_COPY = { 0xA727, level_scrolls_across, level_scrolls_part, column_if_due, row_if_due };
const Copy STAGE6_COPY = {
    0xAAB0, level_scrolls_across_s6, level_scrolls_part_s6,
    column_if_due_s6, row_if_due_s6
};
const Copy STAGE5_END_COPY = {
    0xAAB7, level_scrolls_across_s5_end, level_scrolls_part_s5_end,
    column_if_due_s5_end, row_if_due_s5_end
};

/* a layer's speed as one number, in 256ths of a pixel */
#define layer_speed(layer) (layers.speed_x[layer] << 8 | layers.speed_x_part[layer])
#define set_layer_speed(layer, v) set_pair(&layers.speed_x[layer], &layers.speed_x_part[layer], v)

/* ---- a frame ---- */

void background_frame(void (*by_kind)(void))
{
    layers_stand_still();
    by_kind();
    layers_note_moves();
    switch (layers.background) {
    case SHAKING_ROOM: case SHAKING_ROOM_TOO: case STAIRS_EARLY: case CANDLES: case BOSS_ROOM: case TOWN: case SHIP:
    case SHIP_DECK: case DARK_CORRIDOR: {
        /* where the level itself goes up and down, the hero stays on the ground */
        int down = (s8)-layers.moved_y[0];
        add_y(HERO, down);
        tmp[0] = down >> 8;
    }
    }
}

/* gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
void background_moves(void)
{
    background_frame(background_by_kind);
}

void background_routine(u16 routines)
{
    if (layers.background & 0x80) return;                     /* none */
    call_at(nth(routines, layers.background));
}

void background_by_kind(void)
{
    background_routine(0xA0E6);
}

void layers_stand_still(void)
{
    for (int layer = 7; layer >= 0; layer--) {
        layers.moved_x[layer] = 0;
        layers.moved_y[layer] = 0;
    }
}

/* How far each has gone from where the picture on the screen has it: the objects on it go along. */
void layers_note_moves(void)
{
    for (int layer = 7; layer >= 0; layer--) {
        layers.moved_x[layer] = layers.x[layer] - layers.shown_x[layer];
        layers.moved_y[layer] = layers.y[layer] - layers.shown_y[layer];
    }
}

/* ---- parts of them ---- */

/* A picture that shakes or rocks: that is the level's height. */
void level_takes_shake(void)
{
    layers.y[0] = layers.shake_y;
    layers.y_high[0] = layers.shake_y_high;
}

/* Another layer half as fast as the level. */
void layer_follows_level(u8 layer)
{
    layer_half_as_fast(0, layer);
}

void layer1_follows_level(void)
{
    layer_follows_level(1);
}

/* Layer 1 half as far along as the level, wherever that is. */
static void layer1_at_half_way(void)
{
    set_pair(&layers.x_high[1], &layers.x[1], (layers.x_high[0] << 8 | layers.x[0]) >> 1);
}

static void layer_scrolls(const Copy *copy, u8 layer)
{
    copy->column_if_due(layer, layer_moves_x(layer, copy->signs));
}

/* Only these rows of the level are drawn: the rest of the map is the scenery's. */
static void level_scrolls_strip(const Copy *copy, u8 squares, u8 y)
{
    copy->scrolls_part(squares, y);
    layers.y[0] = 0;
    layers.squares[0] = 8;
}

/* Layers 1 to 3 each half as fast as the one before, 4 to 6 like them but drifting on besides. */
static void sky_speeds(int drift)
{
    layer1_follows_level();
    layer_half_as_fast(1, 2);
    layer_half_as_fast(2, 3);
    set_layer_speed(4, layer_speed(1) + drift);
    set_layer_speed(5, layer_speed(2) + drift / 2);
    set_layer_speed(6, layer_speed(3) + drift / 4);
}

void sky_layers_move(u16 signs)
{
    for (int layer = 1; layer <= 6; layer++) layer_moves_x(layer, signs);
}

void sky_follows_level(u16 signs)
{
    sky_speeds(0x40);
    sky_layers_move(signs);
}

/* ---- the prologue ---- */

/* The carriage (layer 1) in the forest. The room is one screen: only the trees and the grass rush past, 1 to 10 pixels
 * a frame, and the clouds slowly. */
void forest_rushes_past(u16 signs)
{
    layer_moves_x(0, signs);
    level_takes_shake();
    layers.list_y = 0;
    layers.speed_x_part[2] = 0x40;
    layers.speed_x[3] = 1;
    layers.speed_x[4] = 4;
    layers.speed_x[5] = 8;
    layers.speed_x[6] = 10;
    sky_layers_move(signs);
}

/* ---- stage 1 ---- */

/* The burning village. The houses (layer 3) go with the ground, the skyline (2) 3/8 as fast, the edge of the field
 * below it (1) half. The field itself lies between the houses: an object shifts its tiles, by where layer 4 is. What
 * layer 6 has for a speed comes on top, once for the houses and twice for the field; nothing gives it one. */
void village_layers(const Copy *copy)
{
    int more = layer_speed(6);
    set_layer_speed(3, layer_speed(0) + more);
    set_layer_speed(4, layer_speed(3) + more);
    set_layer_speed(6, 0);
    layer1_follows_level();
    layers.y[1] = 0x3F;
    layers.y_high[1] = 1;
    layer_half_as_fast(1, 5);
    layer_half_as_fast(5, 2);
    set_layer_speed(2, layer_speed(5) + layer_speed(2));
    copy->scrolls_part(2, 0xC0);
    layers.squares[3] = 4;
    layers.y[3] = 0x40;
    layer_scrolls(copy, 3);
    layers.y[3] = 0x47;
    layer_moves_x(1, copy->signs);
    layer_moves_x(4, copy->signs);
    layers.squares[2] = 2;
    layers.y[0] = 0;
    layer_scrolls(copy, 2);
}

void village_scrolls(void)
{
    village_layers(&MAIN_COPY);
}

/* The town: the houses (layer 2) 3/8 as fast as the street, the flames before them (1) 5/8, and drifting on. */
void town_layers(const Copy *copy)
{
    layer_follows_level(3);
    layer_half_as_fast(3, 4);
    layer_half_as_fast(4, 5);
    set_layer_speed(2, layer_speed(4) + layer_speed(5));
    set_layer_speed(1, layer_speed(3) + layer_speed(5) + 0x10);
    copy->scrolls_part(3, 0xA0);
    layers.squares[2] = 5;
    layer_scrolls(copy, 2);
    level_takes_shake();
    layers.y_high[0] = 1;
    layers.y[2] = layers.y[0];
    layer_moves_x(1, copy->signs);
}

void town_scrolls(void)
{
    town_layers(&MAIN_COPY);
}

/* Before the castle's gate: layers 1 to 3 follow the level, the clouds (4 to 6) only drift. */
void castle_gate_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    layer1_follows_level();
    layer_half_as_fast(1, 2);
    layer_half_as_fast(2, 3);
    layers.speed_x_part[4] = 0x80;
    layers.speed_x_part[5] = 0x40;
    layers.speed_x_part[6] = 0x20;
    sky_layers_move(copy->signs);
}

void castle_gate_scrolls(void)
{
    castle_gate_layers(&MAIN_COPY);
}

/* ---- stages 2 and 2' ---- */

/* The garden behind the path: the trees (layer 1) are half as far along as the level, the statues (2) go 3/4 as
 * fast. */
void garden_layers(const Copy *copy)
{
    level_scrolls_strip(copy, 1, 0xC0);
    layer_follows_level(3);
    layer_half_as_fast(3, 4);
    set_layer_speed(2, layer_speed(3) + layer_speed(4));
    layers.squares[2] = 6;
    layer_scrolls(copy, 2);
    layer1_at_half_way();
    layers.y[1] = 0;
    layers.y_high[1] = 1;
    layers.list_y = 0;
}

void garden_scrolls(void)
{
    garden_layers(&MAIN_COPY);
}

/* The rooms that shake when the Behemoth breaks through. */
void shaking_room_layers(const Copy *copy)
{
    layers.y[0] = 0;
    layers.y_high[0] = 0;
    copy->scrolls_across();
    level_takes_shake();
    layers.list_y = 0;
}

void shaking_room_scrolls(void)
{
    shaking_room_layers(&MAIN_COPY);
}

/* Rooms with something far behind them, made of objects: they go with layer 1, which has no part of the map. No raster
 * split runs that would note where it was shown, so that is done here. */
void far_scenery_layers(const Copy *copy)
{
    layers.shown_x[1] = layers.x[1];
    copy->scrolls_across();
    layer1_at_half_way();
    layers.list_y = 0;
}

void far_scenery_scrolls(void)
{
    far_scenery_layers(&MAIN_COPY);
}

/* So many squares of the level from height y on, and all six layers around them: the bridge of stage 2' under its sky,
 * the river below it. */
void sky_and_level_layers(const Copy *copy, u8 squares, u8 y)
{
    level_scrolls_strip(copy, squares, y);
    sky_follows_level(copy->signs);
}

void bridge_scrolls(void)
{
    bridge_scrolls_part(3);
}

void bridge_broken_scrolls(void)
{
    bridge_scrolls_part(4);
}

void bridge_scrolls_part(u8 squares)
{
    sky_and_level_layers(&MAIN_COPY, squares, 0x60);
}

void river_scrolls(void)
{
    sky_and_level_layers(&MAIN_COPY, 8, 0);
}

void sky_and_level_scroll(u8 y)
{
    sky_and_level_layers(&MAIN_COPY, layers.squares[0], y);
}

/* ---- stages 3 and 3' ---- */

/* The church windows (layer 1, from the level's third row of pictures) half as far along as the level: they get the
 * speed that takes them there. */
void church_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    layers.y_page[1] = 2;
    layers.y_high[1] = 0;
    layers.squares[0] = 16;
    layers.speed_x[1] = ((layers.x_page[0] << 8 | layers.x[0]) >> 1) - layers.x[1];
    layers.speed_x_part[1] = 0;
    layers.squares[1] = 4;
    layer_scrolls(copy, 1);
    layers.list_y = 0;
}

void church_scrolls(void)
{
    church_layers(&MAIN_COPY);
}

/* The hall of candles: those hanging behind it half as fast (layer 1), and a quarter (2). */
void candles_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    layer1_follows_level();
    layer_half_as_fast(1, 2);
    layers.y_high[0] = 0;
    layers.y_high[1] = 1;
    layers.y_high[2] = 1;
    layer_moves_x(1, copy->signs);
    layer_moves_x(2, copy->signs);
    level_takes_shake();
    layers.list_y = 0;
}

void candles_scroll(void)
{
    candles_layers(&MAIN_COPY);
}

/* The grotto of stage 3': water behind it (layer 1, from the level's second row of pictures), half as fast. */
void grotto_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    layers.y_page[1] = 1;
    layers.y_high[1] = 1;
    layers.squares[0] = 16;
    layer1_follows_level();
    layers.squares[1] = 5;
    layer_scrolls(copy, 1);
    layers.list_y = 0;
}

void grotto_scrolls(void)
{
    grotto_layers(&MAIN_COPY);
}

/* The same in a smaller cave, where layer 1 is half as far along as the level. */
void lake_cave_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    u8 page = layers.x_page[0] + 1;
    set_pair(&layers.x_high[1], &layers.x[1], ((page << 8 | layers.x[0]) >> 1) + 0x100);
}

void lake_cave_scrolls(void)
{
    lake_cave_layers(&MAIN_COPY);
}

/* The long stairs of stage 3 go down one screen over the width of two: the camera's height is made from its X. */
static void stairs_at_height(int y)
{
    layers.y[0] = y;
    layers.list_y = y;
    layers.y_high[0] = y >> 8;
    layers.y_page[0] = y >> 8;
}

void stairs_at_top(void)
{
    stairs_at_height(0);
}

void stairs_start_down(void)
{
    if (layers.x[0] < 0xF8) stairs_at_top();
    else stairs_at_height((layers.x[0] - 0xF8) / 2);
}

void stairs_upper_half(void)
{
    stairs_at_height(4 + layers.x[0] / 2);
}

void stairs_lower_half(void)
{
    if (layers.x[0] >= 0xF8) stairs_at_bottom();
    else stairs_at_height(0x84 + layers.x[0] / 2);
}

void stairs_at_bottom(void)
{
    stairs_at_height(0x100);
}

void stairs_layers(const Copy *copy, u8 first_page)
{
    copy->scrolls_across();
    u8 page = layers.x_page[0];
    if (page < first_page) {
        stairs_at_top();
        return;
    }
    switch (page - first_page) {
    case 0: stairs_start_down(); return;
    case 1: stairs_upper_half(); return;
    case 2: stairs_lower_half(); return;
    case 3: stairs_at_bottom(); return;
    default: layers.list_y = layers.y[0];                     /* past the stairs it stays as it is */
    }
}

void stairs_scroll(void)
{
    stairs_layers(&MAIN_COPY, 7);
}

/* ... as if the stairs began four pages earlier: no room has this */
void stairs_early_scroll(void)
{
    stairs_layers(&MAIN_COPY, 3);
}

/* (The original keeps the level's height over this, though nothing in it changes that.) */
void stairs_scroll_across(void)
{
    level_scrolls_across();
}

/* ---- stages 4 and 4' ---- */

/* A dark corridor in the lower half of the map; the picture can shake, and is there otherwise.
 * (list_y should be 0 like the others': what appears there is a pixel higher than the room's list says.) */
void dark_corridor_layers(const Copy *copy)
{
    layers.y[0] = 0;
    layers.y_high[0] = 1;
    copy->scrolls_across();
    if ((layers.shake_y | layers.shake_y_high) != 0) level_takes_shake();
    layers.list_y = 1;
}

void dark_corridor_scrolls(void)
{
    dark_corridor_layers(&MAIN_COPY);
}

/* The river with its waterfall: across and down at once. */
void waterfall_layers(const Copy *copy)
{
    layer_scrolls(copy, 0);
    copy->row_if_due(0, layer_moves_y(0, copy->signs));
    layers.list_y = layers.y[0];
}

void waterfall_scrolls(void)
{
    waterfall_layers(&MAIN_COPY);
}

/* ---- stage 5: the harbor and the ghost ship ---- */

/* The clouds over the harbor (layer 4) half as fast as the level, and drifting on. */
void harbor_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    layers.y_high[4] = 1;
    sky_follows_level(copy->signs);
}

void harbor_scrolls(void)
{
    harbor_layers(&MAIN_COPY);
}

/* The ship goes up and down by 12 pixels each way, all the time. */
void ship_sways(void)
{
    SET16(tmp[0], 0x0C00);
    sine_times(layers.rocking + 0xC0);
    set_pair(&layers.shake_y_high, &layers.shake_y, (s8)arg[5] + 12);
    layers.rocking++;
}

void ship_layers(const Copy *copy)
{
    ship_sways();
    layers.y[0] = 0;
    layers.y_high[0] = 0;
    copy->scrolls_across();
    level_takes_shake();
    layers.y_page[0] = layers.y_page[0] + 1 & 0xFE;           /* (an even one) */
}

void ship_rocks(void)
{
    ship_layers(&MAIN_COPY);
}

/* On deck, clouds pass by above (layer 2): they are the same again every 64 pixels. */
void clouds_pass(void)
{
    layers.x_high[2] = layers.x_high[0];
    if ((game.frame & 3) == 0) layers.x[2] = layers.x[2] + 1 & 0x3F;
}

void ship_deck_rocks(void)
{
    clouds_pass();
    ship_rocks();
}

/* ---- stage 7 and the last one ---- */

/* On the castle's wall. The sky drifts against the way of the other stages'; layers 1 and 2 have rows of their own in
 * the level, which start lower than where they are shown from. */
void castle_wall_layers(const Copy *copy)
{
    level_scrolls_strip(copy, 3, 0x40);
    sky_speeds(-0x40);
    layers.squares[1] = 6;
    layers.y[1] = 0xC0;
    layer_scrolls(copy, 1);
    layers.y[1] = 0;
    layers.squares[2] = 6;
    layers.y[2] = 0xA0;
    layer_scrolls(copy, 2);
    layers.y[2] = 0;
    for (int layer = 3; layer <= 6; layer++) layer_moves_x(layer, copy->signs);
}

void castle_wall_scrolls(void)
{
    castle_wall_layers(&MAIN_COPY);
}

/* The stairs up to Dracula's keep: the lake far below (layer 1) drifts by itself, a pixel every 4 frames. */
void lake_layers(const Copy *copy)
{
    copy->scrolls_part(8, 0);
    layers.y[1] = 0xBF;
    set_layer_speed(1, -0x40);
    layer_moves_x(1, copy->signs);
}

void lake_scrolls(void)
{
    lake_layers(&MAIN_COPY);
}

/* ---- rooms that are in the map as a whole ---- */

/* Where bosses are: the level is no wider than the map, and nothing has to be drawn. */
void boss_room_scrolls(u16 signs)
{
    layer_moves_x(0, signs);
    level_takes_shake();
    layers.list_y = 0;
}

/* The same with six layers of sky: no room has this. */
void sky_scrolls_alone(u16 signs)
{
    layer_moves_x(0, signs);
    sky_follows_level(signs);
}
