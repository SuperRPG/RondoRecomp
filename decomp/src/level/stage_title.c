/* The title at a stage's start: its number drops in from above, its name slides in from the left, both slower and
 * slower. They stand for a while, then the number is gone and the name crumbles, its dots trickling down. */
#include "status_bar.h"

#define title_step obj.timer                                 /* each its own: SLIDES ... STANDS */
#define title_wait obj.v1                                    /* frames until the next */
#define frames_left obj.v2[STAGE_NAME]                       /* once both stand */
#define music_plays obj.v3[STAGE_NAME]

enum { STANDS = 6, IS_OVER, FIRST_FRAMES = 0x20 };
enum { TITLE_SHOWN = 1 };                                    /* game.flags */
enum { STAGE_6 = 0x0C, LAST_STAGE = 0x10 };                  /* game.stage */
enum { ROWS = 0x10, TILE_BYTES = 0x80 };                     /* of a sprite 16 dots wide and high */

/* where a tile is kept meanwhile, upside down: its last word comes first */
#define tile buffer

/* ---- the name crumbles ---- */

/* A row, counted from below, times 2: it takes what was in the row above, or stays, but only the dots that are in
 * tmp[0] too.
 * takes tmp[0] */
enum { ROW_BYTES = 0x9149, BYTES_IN_ROW = 8 };               /* where they are: two in each of the four planes */

void title_row_falls(u8 row)
{
    for (int n = BYTES_IN_ROW - 1; n >= 0; n--) {
        u8 at = rd(ROW_BYTES + n) + row;
        tile[at] = tile[at + 2] & tmp[0];
    }
}

void title_row_thins(u8 row)
{
    for (int n = BYTES_IN_ROW - 1; n >= 0; n--) tile[(u8)(rd(ROW_BYTES + n) + row)] &= tmp[0];
}

/* The tile at arg[0] in video RAM; arg[7]: how many of its rows crumble by now.
 * takes arg[0], arg[1], arg[7] */
static void tile_crumbles(void (*change_at)(u8 low, u8 high))
{
    change_at(arg[0], arg[1]);
    for (int n = TILE_BYTES; n != 0; n -= 2) {
        tile[n - 1] = io_rd(0x0002);
        tile[n - 2] = io_rd(0x0003);
    }
    u8 rows = arg[7];
    if (rows < ROWS) {
        for (u8 n = 0; n != (u8)(rows - 1); n++) {
            tmp[0] = game.seed[2] >> 1 | 0x80 | game.seed[2];
            title_row_falls(2 * n);
        }
        u8 n = 0;
        do {
            tmp[0] = game.seed[2] | game.random;
            title_row_thins(2 * n);
        } while (++n != rows);
    } else {
        for (int n = TILE_BYTES - 1; n >= 0; n--) tile[n] = 0;
    }
    for (int n = TILE_BYTES; n != 0; n -= 2) {
        io_wr(0x0002, tile[n - 1]);
        io_wr(0x0003, tile[n - 2]);
    }
}

void title_dots_go(void)
{
    tile_crumbles(vram_change_at);
}

void title_dots_go_end(void)
{
    tile_crumbles(vram_change_at_end);
}

/* The name is in four parts of some tiles each. Two of them go by turns in 32 frames, then the other two. */
static void name_crumbles(u8 frames)
{
    enum { NAME_PARTS = 0x9056 };                            /* each: the first tile, how many, how far apart */
    u8 left = frames;
    if (frames >= 2 * ROWS) {
        left = 2 * ROWS + (frames & 0x1F) / 2;
        if (frames & 1) left += ROWS;
    }
    u16 part = NAME_PARTS + (left >> 2 & 0x0C);
    arg[7] = ROWS - left % ROWS;
    SET16(arg[0], rd16(part));
    for (u8 n = rd(part + 2), apart = rd(part + 3); n != 0; n--) {
        random_next(NULL);
        call_at(0x90B1);                                     /* title_dots_go */
        SET16(arg[0], PTR(arg[0]) + apart);
    }
}

/* ---- they come ---- */

static u8 title_speed(u8 step)
{
    enum { TITLE_SPEEDS = 0x9049 };                          /* halves of a pixel a frame */
    return rd(TITLE_SPEEDS + step);
}

static u8 title_frames(u8 step)
{
    enum { TITLE_FRAMES = 0x904F };
    return rd(TITLE_FRAMES + step);
}

void stage_title_set_up(u16 list, u8 *r_a)
{
    enum { NUMBER = 3, NAME = 4, OTHERS_STAND_STILL = 2 };   /* game.slowed */
    if (game.flags & TITLE_SHOWN) return;
    status_object_make(NUMBER, list);
    status_object_make(NAME, list);
    obj.x_page[STAGE_NAME]--;
    obj.y_page[STAGE_NUMBER]--;
    obj.speed_x[STAGE_NAME] = 4;
    obj.speed_y[STAGE_NUMBER] = 4;
    title_wait[STAGE_NAME] = FIRST_FRAMES;
    title_wait[STAGE_NUMBER] = FIRST_FRAMES;
    game.slowed = OTHERS_STAND_STILL;
    music_plays = false;
    if (r_a) *r_a = OTHERS_STAND_STILL;
}

/* Each frame until it is over. */
void stage_title_comes(void)
{
    if (!music_plays) {
        if (game.stage != 0 && game.stage != STAGE_6 && game.stage != LAST_STAGE) music_play_again();
        music_plays = true;
    }
    if (--title_wait[STAGE_NUMBER] == 0) {
        u8 step = ++title_step[STAGE_NUMBER];
        if (step == IS_OVER) {
            obj.picture[STAGE_NUMBER] = 0;
            game.flags |= TITLE_SHOWN;
            return;
        }
        set_speed_y(STAGE_NUMBER, title_speed(step) << 7);
        title_wait[STAGE_NUMBER] = title_frames(step);
    }
    stage_title_moves();
}

void stage_title_moves(void)
{
    if (title_step[STAGE_NUMBER] == STANDS) {
        if (title_wait[STAGE_NUMBER] == 0x1F) obj.picture[STAGE_NAME] = 0;
        frames_left = title_wait[STAGE_NUMBER];
    }
    object_moves_y(STAGE_NUMBER);
    if (--title_wait[STAGE_NAME] == 0) {
        u8 step = ++title_step[STAGE_NAME];
        set_speed_x(STAGE_NAME, title_speed(step) << 7);
        title_wait[STAGE_NAME] = title_frames(step);
    }
    object_moves_x(STAGE_NAME);
    if (title_step[STAGE_NAME] == STANDS) name_crumbles(frames_left);
}
