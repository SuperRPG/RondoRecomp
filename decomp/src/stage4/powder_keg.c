/* The powder keg that opens a wall (stage 4). A keg with a skull on its lid drops to the floor in front of a thick
 * wall. The whip lights its fuse, which burns down with sparks; then the keg goes up in clouds of fire and the
 * lower half of the wall with it, piece by piece, while the picture shakes and the hero has to stay and look. From
 * then on the room goes on behind the wall.
 *
 * Three kinds of object: the wall in its slot, which comes with the room; the keg; and the sparks of its fuse. */
#include "../hero/hero.h"

enum { BLOWN_WALL = 0x59, POWDER_KEG = 0x5B, FUSE_SPARK, FLAMES = 0x9B, FIRE_CLOUD = 0x9E };      /* kinds */
enum { WALLS_SLOT = 0x19, FLAMES_SLOT = 0x1E };
enum { ROOM_PART = 0x13, WALL_THERE = 0x31, WALL_OPEN = 0x23 };                       /* level_grid */
enum { KEG_STANDS_AT = 0xB0, WHIP = 5 };

/* the wall */
#define wall_part obj.timer                                  /* the next to be drawn */
#define wall_part_in obj.v1                                  /* frames */
#define wall_clock obj.v2
#define wall_clouds obj.v3                                   /* so many it has made */
#define wall_blows_up obj.v4                                 /* set by the keg */
/* the keg */
#define fuse_burnt obj.v8                                    /* steps, of FUSE_STEPS */
#define keg_waits obj.v9                                     /* frames */
enum { FUSE_STEPS = 0x12, KEG_BURNS_FOR = 0x81 };

static void spark_flies(u8 x)
{
    if (obj.state[x] == 0) {
        obj.sheet[x] = 3;
        obj.picture[x] = 0x6A;
        u8 way = (x & 3) << 1;
        set_speed_x(x, rd16(0xDED6 + way));
        set_speed_y(x, rd16(0xDEDE + way));
        obj.palette[x] = 0x10;
        obj.timer[x] = 6;
        obj.state[x]++;
        return;
    }
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    object_moves_x(x);
    object_moves_y(x);
    add_speed_y(x, 0x10);
}

void powder_keg_works(u8 x)
{
    switch (obj.kind[x]) {
    case BLOWN_WALL:
        /* 0 blown_wall_set_up, 1 blown_wall_waits, 2 blown_wall_breaks, 3 blown_wall_burns_out */
        run_nth(0xDA2F, obj.state[x], x);
        return;
    case POWDER_KEG:
        /* 0 powder_keg_set_up, 1 powder_keg_falls, 2 powder_keg_waits, 3 powder_keg_burns, 4 powder_keg_explodes */
        run_nth(0xDD3C, obj.state[x], x);
        return;
    case FUSE_SPARK:
        spark_flies(x);
        return;
    }
}

/* ---- the wall ---- */

enum { WHOLE_WALL = 6, WALL_PARTS = 6 };                     /* its pictures: 0 to 5 as it breaks */

/* The map has the open wall: the whole one is drawn over it, and the room ends there. */
void blown_wall_set_up(u8 x)
{
    blown_wall_draw_part(WHOLE_WALL);
    obj.y[x] = 0xC0;
    level_grid[ROOM_PART] = WALL_THERE;
    layers.last_page = 2;
    layers.last_x = 0x80;
    obj.state[x]++;
}

void blown_wall_waits(u8 x)
{
    if (wall_blows_up[x] == 0) return;
    wall_clock[x] = 0xFF;
    wall_part_in[x] = 12;
    obj.state[x]++;
}

/* It shakes, then there is fire, and then it breaks. */
void blown_wall_breaks(u8 x)
{
    level_grid[ROOM_PART] = WALL_OPEN;
    scripted_for[HERO] = 0x80;
    scripted_pad[HERO] = UP;
    obj.side[HERO] = 0;                                      /* nothing hurts them */
    blown_wall_shakes(x);
    if (wall_clock[x] < 0xA0) blown_wall_makes_cloud(x);
    bool breaks = wall_clock[x] < 0x60;
    wall_clock[x]--;
    if (!breaks || --wall_part_in[x] != 0) return;
    blown_wall_draw_part(wall_part[x]);
    if (++wall_part[x] != WALL_PARTS) {
        wall_part_in[x] = 12;
        return;
    }
    wall_clock[x] = 0x80;
    obj.state[x]++;
}

void blown_wall_burns_out(u8 x)
{
    blown_wall_still_burns(x);
    blown_wall_shakes(x);
    if (++wall_clock[x] != 0) return;
    layers.shake_y = 0;
    layers.shake_y_high = 0;
    mark_gone(x);
    level_grid[ROOM_PART] = WALL_OPEN;
    layers.last_page = 7;
    layers.last_x = 0;
    obj.side[HERO] = 1;
    object_clear(x);
}

/* With a rumble every eighth frame. (There is a table with a rhythm for it, but the game always looks at its first
 * entry: it has thrown the bits away by then that would tell it where it is.) */
void blown_wall_shakes(u8 x)
{
    u8 step = wall_clock[x] & 7;
    layers.shake_y = rd(0xDB12 + (step << 1));
    layers.shake_y_high = rd(0xDB13 + (step << 1));
    if (step == 0 && rd(0xDB52) != 0) play_sound(0x4E);
}

void blown_wall_still_burns(u8 x)
{
    if ((game.frame & 7) == 0) blown_wall_makes_cloud(x);
}

/* Somewhere in front of it: the places across come from a table, one after another, and are a little off by
 * chance. */
void blown_wall_makes_cloud(u8 x)
{
    u8 cloud;

    if (!free_slot_from_20(&cloud)) return;
    object_make(FIRE_CLOUD, x, cloud);
    obj.param[cloud] = wall_clouds[x];
    obj.palette[cloud] = 0x10;
    set_y(cloud, 0x00B0);
    random_next(NULL);
    obj.speed_y[cloud] = (game.random & 0x1F) - 0x10;
    object_moves_y(cloud);
    obj.speed_x[cloud] = rd(0xDD1A + (obj.param[cloud] & 0x0F));
    object_moves_x(cloud);
    random_next(NULL);
    obj.speed_x[cloud] = (game.random & 7) - 3;
    object_moves_x(cloud);
    wall_clouds[x]++;
}

/* A picture of it is a list of rows: where in the map (two bytes), then the blocks from there to the right; $FE
 * ends a row, $FF the picture. */
void blown_wall_draw_part(u8 part)
{
    enum { ROW_ENDS = 0xFE, LIST_ENDS = 0xFF };
    u16 list = nth(0xDC5D, part);
    u8 at = 0, block;
    do {
        u8 cell = rd(list + at++);
        u8 cell_high = rd(list + at++);
        while ((block = rd(list + at++)) < ROW_ENDS) {
            arg[0] = cell;
            arg[1] = cell_high;
            blown_wall_draw_block(block);
            cell += 4;
        }
    } while (block != LIST_ENDS);
}

/* The map's block of that number, 4 by 4 tiles, into the map at arg[0]. */
void blown_wall_draw_block(u8 block)
{
    u16 tile = 0xC000 + (block << 5);
    vdc_step_1();
    for (int row = 0; row < 4; row++) {
        vdc_select_write();
        io_wr(0x0002, arg[0]);
        io_wr(0x0003, arg[1]);
        vdc_select_data();
        for (int n = 0; n < 4; n++, tile += 2) {
            io_wr(0x0002, rd(tile));
            io_wr(0x0003, rd(tile + 1));
        }
        add_pair(&arg[1], &arg[0], 0x40);
        arg[1] &= 0x0F;
    }
    arg[7] = 4 * 4;                                          /* tiles it has written */
}

/* ---- the keg ---- */

void powder_keg_set_up(u8 x)
{
    obj.sheet[x] = 6;
    obj.picture[x] = 0x62;
    obj.box_w[x] = 4;                                        /* the end of the fuse */
    obj.box_h[x] = 4;
    obj.box_x[x] = -12;
    obj.box_y[x] = 8;
    obj.state[x]++;
}

void powder_keg_falls(u8 x)
{
    gravity_to_limit(x);
    object_moves_y(x);
    if (obj.y[x] < KEG_STANDS_AT) return;
    obj.y[x] = KEG_STANDS_AT;
    obj.side[x] = 1;
    obj.state[x]++;
}

void powder_keg_waits(u8 x)
{
    if (obj.hit_by[x] != WHIP) return;
    object_clear(FLAMES_SLOT);
    object_make(FLAMES, x, FLAMES_SLOT);
    obj.speed_x[FLAMES_SLOT] = -12;
    object_moves_x(FLAMES_SLOT);
    obj.speed_y[FLAMES_SLOT] = 8;
    object_moves_y(FLAMES_SLOT);
    keg_waits[x] = 4;
    fuse_burnt[x] = 0;
    obj.state[x]++;
}

/* Once the whip's flames are out: a bit of the fuse every five frames, with three sparks. */
void powder_keg_burns(u8 x)
{
    if (obj.kind[FLAMES_SLOT] == FLAMES) return;
    if (keg_waits[x] != 0) {
        keg_waits[x]--;
        return;
    }
    for (int n = 0; n < 3; n++) {
        if (!fuse_makes_spark(x)) return;
    }
    fuse_gets_shorter(x);
    keg_waits[x] = 4;
    if (++fuse_burnt[x] < FUSE_STEPS) return;
    keg_waits[x] = KEG_BURNS_FOR;
    obj.state[x]++;
}

void powder_keg_explodes(u8 x)
{
    u8 cloud;

    if (--keg_waits[x] == 0) {
        object_clear(x);
        return;
    }
    if ((keg_waits[x] & 7) != 0 || !free_slot_from_20(&cloud)) return;
    powder_keg_makes_cloud(x, cloud);
    play_sound(0xC1);
    wall_blows_up[WALLS_SLOT] = 1;
}

/* (Two throws of the dice that nobody looks at; and the cloud has no speed, so it stays at the keg.) */
void powder_keg_makes_cloud(u8 x, u8 cloud)
{
    object_make(FIRE_CLOUD, x, cloud);
    random_next(NULL);
    object_moves_x(cloud);
    random_next(NULL);
    object_moves_y(cloud);
}

/* ---- its fuse ---- */

/* At the place it burns now. False: no slot is free. */
bool fuse_makes_spark(u8 x)
{
    u8 spark;

    if (!free_slot_from_20(&spark)) return false;
    object_make(FUSE_SPARK, x, spark);
    SET16(tmp[0], nth(0xDE59, fuse_burnt[x]));
    obj.speed_x[spark] = tmp[0];
    object_moves_x(spark);
    obj.speed_y[spark] = tmp[1];
    object_moves_y(spark);
    return true;
}

/* Wipes a few pixels out of the keg's picture in the video RAM: five bytes for each step say where. (There are up
 * to three pixels, but the game takes the second one twice and never the third.) */
void fuse_gets_shorter(u8 x)
{
    enum { WIPED = 0xDF83, NONE = 0xFF };
    u16 entry = WIPED + (u8)(fuse_burnt[x] * 5);
    tmp[9] = 0x3F;
    tmp[8] = rd(entry);
    tmp[0xF] = rd(entry + 1);
    fuse_wipe_pixel();
    tmp[0xF] = rd(entry + 2);
    fuse_wipe_pixel();
    tmp[0xF] = rd(entry + 2);
    if (tmp[0xF] != NONE) fuse_wipe_pixel();
}

/* tmp[8]: the 16x16 pattern's address; tmp[0xF]: the pixel, its line in the high bits. */
void fuse_wipe_pixel(void)
{
    u8 across = tmp[0xF] & 0x0F;
    tmp[0xA] = (tmp[0xF] >> 4) + tmp[8];
    for (int plane = 0; plane < 4; plane++) {
        vdc_select_read();
        io_wr(0x0002, tmp[0xA]);
        io_wr(0x0003, tmp[9]);
        vdc_select_write();
        io_wr(0x0002, tmp[0xA]);
        io_wr(0x0003, tmp[9]);
        vdc_select_data();
        io_wr(0x0002, io_rd(0x0002) & rd(0xDF6B + across));
        io_wr(0x0003, io_rd(0x0003) & rd(0xDF73 + across));
        tmp[0xA] += 0x10;
    }
}
