/* A room starts: its record says where the camera and the hero are and what is behind them, the map is drawn around
 * the place, and its list says who is there. A part of a stage has its pictures, colors and grid of screens besides.
 * At the end the stage's title, which flies in while the stage goes on. */
#include "rooms.h"

/* ---- a part of the stage ---- */

/* Which picture each screen of the level is, from the part's list: rows of them, each with its first cell before it,
 * bit 7 in its last. The last cell of the grid keeps what it had: the game clears one byte too few.
 * takes tmp[2]; gives tmp[2] */
void level_grid_fill(u16 lists)
{
    enum { ROW_ENDS = 0x80, LIST_ENDS = 0xFF };
    clear_ram(0x3D00, 0xFF);
    u16 list = nth(lists, game.part);
    u8 at = 0, picture;
    u8 cell = rd(list + at++);
    while ((picture = rd(list + at++)) != LIST_ENDS) {
        bool last = picture & ROW_ENDS;
        tmp[2] = tmp[2] << 1 | last;
        level_grid[cell++] = picture & ~ROW_ENDS;
        if (last) cell = rd(list + at++);
    }
}

/* Tiles, the shapes of the ground, and colors, which Richter and Maria have each their own.
 * takes tmp[2], tmp[3]; gives tmp[2], tmp[3] */
void part_pictures_load(u16 tile_lists, u16 color_lists, u16 shape_lists)
{
    tiles_stop_all();
    tiles_put_0(rd(tile_lists + game.part));
    shapes_set_up(shape_lists);
    colors_animate(rd(color_lists + (u8)(game.part * 2 + game.character)), 6);
}

/* ---- the room's record ---- */

/* Where the camera and the hero are. bios.al, bios.ah: where the camera is if the record leaves it. */
void room_record_read(u16 records)
{
    enum {
        CAMERA_PAGE, CAMERA_PAGE_Y, CAMERA_X, CAMERA_Y, BACKGROUND, SQUARES, FIRST_PAGE, LAST_PAGE, TOP_PAGE,
        BOTTOM_PAGE, HERO_X, HERO_Y, RASTER, HERO_FACES
    };
    enum { CAMERA_STAYS = 0, FACING_STAYS = 0x80 };          /* HERO_X, HERO_FACES */
    enum { MARIA_ON_STAIRS = 5, WAYS_ON_STAIRS = 4 };        /* states */
    game.sprite_order = 0;
    u16 record = nth(records, game.room);
    for (int layer = 0; layer < 8; layer++) {
        layers.x_page[layer] = rd(record + CAMERA_PAGE);
        layers.x_high[layer] = rd(record + CAMERA_PAGE) & 1;
    }
    layers.y_page[0] = rd(record + CAMERA_PAGE_Y);
    layers.y_high[0] = rd(record + CAMERA_PAGE_Y) & 1;
    layers.x[0] = rd(record + CAMERA_X);
    layers.y[0] = rd(record + CAMERA_Y);
    layers.background = rd(record + BACKGROUND);
    layers.squares[0] = rd(record + SQUARES);
    layers.first_page[0] = rd(record + FIRST_PAGE);
    layers.last_page = rd(record + LAST_PAGE);
    layers.top_page = rd(record + TOP_PAGE);
    layers.bottom_page = rd(record + BOTTOM_PAGE);

    if (game.flags & PLACES_STAY) {
        game.flags &= ~PLACES_STAY;
    } else {
        if (rd(record + HERO_X) != CAMERA_STAYS) {
            obj.x[HERO] = rd(record + HERO_X);
        } else {
            layers.x_page[0] = bios.al;
            layers.x_high[0] = bios.al & 1;
            layers.x[0] = bios.ah;
        }
        obj.y[HERO] = rd(record + HERO_Y);
        obj.y_page[HERO] = 0;
        obj.x_page[HERO] = 0;
        u8 way = obj.state[HERO] - MARIA_ON_STAIRS;
        if (game.character != 0 && way < WAYS_ON_STAIRS) obj.x[HERO] += rd(0x8A32 + way);
    }
    game.raster = rd(record + RASTER);
    game.raster_line = 0;
    if (rd(record + HERO_FACES) < FACING_STAYS) obj.left[HERO] = rd(record + HERO_FACES);
}

/* ---- the map ---- */

/* gives tmp[2], tmp[3], tmp[8], tmp[0xC] */
void room_draws(void)
{
    bios.al = layers.x_page[0];
    bios.ah = layers.x[0];
    call_at(ROOM_LAYERS_DRAW);
}

/* gives tmp[2], tmp[3], tmp[8], tmp[0xC] */
void room_draws_on_black(void)
{
    bios.al = layers.x_page[0];
    bios.ah = layers.x[0];
    screen_clear();
    call_at(ROOM_LAYERS_DRAW);
}

/* The camera's start, as drawing needs it: that moves it about. */
static void camera_starts(void)
{
    layers_clear();
    u8 flags = game.flags;
    call_at(ROOM_RECORD_READ);
    game.flags = flags;
}

static void draws_layers(void (*draws_level)(void), void (*draws_scenery)(void))
{
    enum { HAS_SCENERY = 0x88CE };                           /* by game.raster */
    obj.behind[HERO] = 0;
    camera_starts();
    bank_in_level();
    draws_level();
    if (rd(HAS_SCENERY + game.raster) != 0) {
        camera_starts();
        draws_scenery();
    }
    layers_clear();
    call_at(ROOM_RECORD_READ);
}

/* gives tmp[2], tmp[3], tmp[8], tmp[0xC] */
void room_layers_draw(void)
{
    draws_layers(room_draws_level, room_draws_scenery);
}

/* gives tmp[2], tmp[3], tmp[8], tmp[0xC] */
void room_layers_draw_s6(void)
{
    draws_layers(room_draws_level_s6, room_draws_scenery_s6);
}

/* gives tmp[2], tmp[3], tmp[8], tmp[0xC] */
void room_layers_draw_s5_end(void)
{
    draws_layers(room_draws_level_s5_end, room_draws_scenery_s5_end);
}

/* ---- who is there ---- */

enum { OBJECTS = 8 };                                        /* a bank: the objects' work */

static void bank_in_object_tables(void)
{
    set_window(5, OBJECTS);
    set_window(6, OBJECTS + 1);
}

/* `bank_of_lists`: where among the objects' tables it says in which bank the stage's lists are */
static void bank_in_lists(u16 bank_of_lists)
{
    bank_in_object_tables();
    u8 bank = rd(bank_of_lists);
    set_window(5, bank);
    set_window(6, bank + 1);
}

/* What the camera comes to appears.
 * takes tmp[2], tmp[3]; gives tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9], tmp[0xC] */
void room_list_works(u16 bank_of_lists)
{
    bank_in_lists(bank_of_lists);
    list_follows_camera();
}

/* takes tmp[2], tmp[3], tmp[4], tmp[8], tmp[9] */
void room_objects_work(void)
{
    call_at(ROOM_LIST_WORKS);
    bank_in_object_tables();
    objects_all_work();
}

/* `rooms`: for each the place of its list, which way it goes, and whether everything in it is there again.
 * takes tmp[2], tmp[3], tmp[8], tmp[9]; gives tmp[0xC] */
void room_objects_start(u16 rooms, u16 bank_of_lists)
{
    objects_clear();
    bank_in_level();
    u16 room = rooms + (u8)(game.room * 4);
    SET16(room_list.at[0], rd16(room));
    room_list.way = rd(room + 2);
    if (rd(room + 3) != 0) {
        for (int n = 0; n < 0x20; n++) room_list.gone[n] = 0;
    }
    bank_in_lists(bank_of_lists);
    list_starts_room();
    room_objects_work();
}

/* ---- the stage's title (PLAY_SHOWS_TITLE) ---- */

/* It flies in (stage_title.c) over a game that goes on, but the pad isn't the player's yet; in the prologue the hero
 * goes on by themselves for a moment longer.
 * takes tmp[0], tmp[1], tmp[3], tmp[4], tmp[8], tmp[9]; gives tmp[0xC] */
void title_over_play(void)
{
    game.frame++;
    call_at(STATUS_WORKS);
    play_hero_works();
    hero_and_camera_move();
    call_at(PLAY_BACKGROUND_MOVES);
    room_objects_work();
    stage_title_comes();
    if (!(game.flags & TITLE_WAS_SHOWN)) return;
    game.slowed = 0;
    game.phase = PLAY_RUNS;
    if (game.stage == 0) {
        obj.v1[HERO] = 0x10;
        return;
    }
    obj.v1[HERO] = 1;
    hero.in_scene = 0;
}
