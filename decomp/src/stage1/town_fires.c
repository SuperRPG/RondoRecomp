/* Fire all over stage 1. The torches and lanterns are its candles: struck, they go out in flames and leave an item. The
 * field between the houses of the village glows and flickers; trees, bushes and posts stand black before it; it burns
 * behind the windows; and sparks drift across the picture. */
#include "objects.h"

enum { SPARK = 0x2F };                                       /* a kind */
enum { FLAMES = 0x9B, SMALL_FLAMES = 0x9C };                 /* kinds too: what is left of a candle */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { HALF_THERE = 0x10 };                                  /* obj.palette: it is drawn in every other frame */
#define cannot_be_hit obj.v11

/* ---- candles ---- */

/* It becomes the item that is its parameter. Tells the slot of its flames, or 0 if none was free. */
static u8 candle_goes_out(u8 x, u8 flames_kind)
{
    u8 flames;

    mark_gone(x);
    obj.kind[x] = obj.param[x];
    cannot_be_hit[x] = 0x10;
    obj.state[x] = 0;
    if (!free_slot_from_50(&flames)) return 0;
    object_make(flames_kind, x, flames);
    return flames;
}

/* On a tripod, in the village. */
void torch_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 7;
        obj.picture[x] = 1;
        obj.box_h[x] = 0x16;
        return;
    }
    animate(x, 0xB018);
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    u8 flames = candle_goes_out(x, SMALL_FLAMES);
    if (flames == 0) return;
    obj.speed_y[flames] = -6;                                /* up where it burned */
    object_moves_y(flames);
    obj.speed_y[flames] = 0;
}

/* On a wall, in the houses. */
void lantern_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 7;
        obj.picture[x] = 7;
        return;
    }
    animate(x, 0xB075);
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    play_sound(0x82);
    candle_goes_out(x, FLAMES);
}

/* ---- the burning field of the village ---- */

/* The field scrolls slower than the houses before it. Both are on the same background, so its tiles are drawn anew in
 * each frame, shifted by as much as the field is behind: 16 finished copies of them, one for each two pixels. */
enum { FIELD_LAYER = 4, WIND_LAYER = 6 };
enum { FIELD_BANK = 0x14 };                                  /* game.first_bank and so many more */
enum { TILES = 0x8000, EDGES = 0x9000 };                     /* there: 256 bytes for each copy; 32 for each of four */
enum { VIDEO_PAGE = 0x18, FIRST_EDGE = 0xA0 };               /* in video RAM: from 1800 on, 16 words for each tile */
#define field_at obj.timer
#define tile_data tmp[8]

void village_field_works(u8 x)
{
    u8 color = rd(0xC4B6 + (game.frame >> 1 & 0x0F)) | 0x80;
    colors_set_one(color, 8);
    colors_set_one(color + 1, 9);
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        village_field_keeps_place(x);
        return;
    }
    u8 at = field_at[x];
    if (layers.speed_x_part[WIND_LAYER] != layers.speed_x[WIND_LAYER]) {
        random_next(NULL);                                   /* (never: nothing gives this layer a speed) */
        at += game.random & 3;
    }
    u8 copy = ~(at >> 1) & 0x0F;
    village_field_keeps_place(x);
    u8 bank = bank_at(4);
    set_bank(4, game.first_bank + FIELD_BANK);
    for (u8 tile = 0; tile < 10; tile++) {
        SET16(tile_data, TILES + (copy << 8) + ((tile & 7) << 5));
        village_field_tile(tile);
    }
    for (u8 tile = 0; tile < 5; tile++) {
        SET16(tile_data, EDGES + ((copy & 3) << 5));
        village_field_edge(tile);
    }
    set_bank(4, bank);
}

/* (it writes the part of a pixel first, into the same byte) */
void village_field_keeps_place(u8 x)
{
    field_at[x] = layers.x_part[FIELD_LAYER];
    field_at[x] = layers.x[FIELD_LAYER];
}

static void video_goes_to(u8 at)
{
    io_wr(0x0002, at);
    io_wr(0x0003, VIDEO_PAGE);
}

/* The first two of a tile's four planes; the others stay. */
void village_field_tile(u8 tile)
{
    vdc_select_write();
    video_goes_to(tile << 4);
    vdc_select_data();
    for (u8 n = 0; n < 0x10; n += 2) {
        io_wr(0x0002, rd(PTR(tile_data) + n));
        io_wr(0x0003, rd(PTR(tile_data) + n + 1));
    }
}

/* Only the first plane: these have a house in the second one. */
void village_field_edge(u8 tile)
{
    u8 at = FIRST_EDGE + (tile << 4 | (tile >> 4 & 1));      /* (for tiles there aren't, a bit goes round) */
    vdc_select_write();
    video_goes_to(at);
    vdc_select_read();
    video_goes_to(at);
    vdc_select_data();
    for (u8 n = 0; n < 0x10; n += 2) {
        io_read(0x0002);
        io_wr(0x0002, rd(PTR(tile_data) + n));
        io_wr(0x0003, io_rd(0x0003));
    }
}

/* ---- before the fire, and behind the windows ---- */

/* A tree, a bush or a post. obj.param: which animation, times two. */
void town_trees_work(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
    }
    animate(x, rd16(0xC4A1 + obj.param[x]));
}

/* It rises, and starts over from below. */
void window_fire_works(u8 x)
{
#define fire_from obj.timer
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.behind[x] = 0x80;
        fire_from[x] = obj.y[x];
        random_next(NULL);
        obj.anim_at[x] = game.random & 0x0F;
    }
    add_pair(&obj.y[x], &obj.y_part[x], -0x0180);
    if (animation_ended(x, 0xC8D0)) obj.y[x] = fire_from[x];
}

/* Four slanting yellow bars. No room of the game has them. */
void slanting_bars_work(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    obj.picture[x] = 0x0C;
}

/* ---- sparks ---- */

/* Until the next one: 16 to 31 frames (sparks_are_made, which the last area has too, is in objects/places.c). */
void sparks_wait(u8 x)
{
    random_next(NULL);
    obj.timer[x] = (game.random & 0x0F) + 0x10;
}

/* obj.param: 0 it rises, 1 it comes down; and obj.v1 says which one of eight ways it drifts. */
#define spark_way obj.v1
#define spark_drift_part obj.v2
#define spark_drift obj.v3                                   /* to the left: a pixel is $FF, two are $FE */
#define spark_angle obj.v5                                   /* and it sways to both sides, */
#define spark_sways_part obj.v6                              /* this far */
#define spark_sways obj.v7

static void spark_set_up(u8 x)
{
    enum { SPEEDS = 0xCAE4, SWAYS = 0xCB04 };

    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    u8 speeds = (spark_way[x] << 2) + rd(0xC97C + obj.param[x]);
    set_speed_y(x, rd16(SPEEDS + speeds));
    set_pair(&spark_drift[x], &spark_drift_part[x], rd16(SPEEDS + 2 + speeds));
    set_pair(&spark_sways[x], &spark_sways_part[x], nth(SWAYS, spark_way[x]));
    random_next(NULL);
    obj.timer[x] = (game.random & 0x7F) + 0x80;
}

/* by: in 256ths of a pixel */
static void moves_across(u8 x, int by)
{
    int at = AT_X(x) * 256 + obj.x_part[x] + by;
    obj.x_part[x] = at;
    set_x(x, at >> 8);
}

void spark_works(u8 x)
{
    if (obj.state[x] == 0) {
        spark_set_up(x);
        return;
    }
    if (--obj.timer[x] == 0) {                               /* it flickers for 16 frames, then it is gone */
        if (obj.palette[x] & HALF_THERE) {
            object_clear(x);
            return;
        }
        obj.timer[x] = 0x10;
        obj.palette[x] |= HALF_THERE;
    }
    animate(x, 0xCAD9);
    object_moves_y(x);
    moves_across(x, (spark_drift[x] << 8 | spark_drift_part[x]) - 0x10000);
    object_moves_x(x);
    SET16(tmp[0], spark_sways[x] << 8 | spark_sways_part[x]);
    cosine_times(spark_angle[x]);
    obj.speed_x[x] = arg[5];
    obj.speed_x_part[x] = arg[4];
    object_moves_x(x);
    spark_angle[x] += 2;
    bool gone = (s8)obj.x_page[x] < 0 || (obj.param[x] == 0 && (s8)obj.y_page[x] < 0);
    if (gone) object_clear(x);
    else moves_across(x, -(s8)layers.moved_x[0] * 0x40);     /* nearer than the level: it scrolls a quarter faster */
}

/* ---- rubble ---- */

/* It flies up and falls, each piece at one of eight speeds. Nothing in the game makes it. */
void rubble_works(u8 x)
{
    enum { SPEEDS = 0xB1C3 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 4;
        random_next(NULL);
        u8 speeds = (game.random & 7) << 2;
        set_speed_x(x, rd16(SPEEDS + speeds));
        set_speed_y(x, rd16(SPEEDS + 2 + speeds));
        return;
    }
    animate(x, 0xB21E);
    if ((s8)obj.y_page[x] > 0) object_clear(x);
    else falls_freely(x);
}
