/* The werewolf's end. Beaten, it has one more blow, an item crash of its own: up to the top of the screen, down on the
 * hero, and fire shoots up where it lands. Then it stands there, its fur goes from the head down, and the man it was
 * falls to his knees and is gone. (The rest of it: werewolf.c.) */
#include "werewolf.h"

/* ---- beaten: its own item crash ---- */

/* The hero can be hurt by it, but not die any more. */
void werewolf_crashes(u8 x)
{
    hero.cannot_die = 1;
    /* 0 werewolf_crash_jumps, 1 werewolf_crash_rises, 2 werewolf_crash_aims, 3 werewolf_crash_lands,
       4 werewolf_crash_ends */
    run_nth(0xB499, obj.step[x], x);
}

/* To the middle of the screen's top. */
void werewolf_crash_jumps(u8 x)
{
    werewolf_trail_follows();
    SET16(tmp[0], 0x80 - AT_X(x));
    SET16(tmp[2], 0x20 - AT_Y(x));
    u8 angle = angle_of_way();
    SET16(tmp[0], 0x0800);
    set_speed_by_angle(angle, x);
    obj.picture[x] = FLIES_UP;
    obj.step[x]++;
}

void werewolf_crash_rises(u8 x)
{
    object_moves(x);
    gravity_to_limit(x);
    if (obj.y[x] >= 0x18 && (s8)obj.speed_y[x] < 0) return;
    werewolf_trail_stops();
    obj.step[x]++;
}

void werewolf_crash_aims(u8 x)
{
    u8 angle = angle_to_hero(x);
    SET16(tmp[0], 0x0480);
    set_speed_by_angle(angle, x);
    obj.score[x] = 0x24;                                     /* what it does to the hero */
    obj.step[x]++;
}

void werewolf_crash_lands(u8 x)
{
    obj.picture[x] = DROPS;
    crouches_for[x] = 0x10;
    if (fall_and_probe(4, x, NULL)) {
        werewolf_fire_comes(x);
        werewolf_embers_come(x);
        werewolf_trail_stops();
        play_sound(0x30);
        crouches_for[x] = 0x28;
        obj.picture[x] = LANDS_IN_FIRE;
        obj.score[x] = 0x12;
        obj.step[x]++;
    }
    werewolf_reaches_wall(x);
}

/* (Neither of these two asks whether there was a free slot.) */
void werewolf_fire_comes(u8 x)
{
    u8 fire;
    for (u8 n = 0; n < 3; n++) {
        game.other = n;
        free_slot_from_30(&fire, NULL);
        object_make(FIRE, x, fire);
        obj.timer[fire] = n;
    }
}

void werewolf_embers_come(u8 x)
{
    u8 ember;
    for (u8 n = 0; n < 0x10; n++) {
        game.other = n;
        free_slot_from_20(&ember);
        object_make(EMBER, x, ember);
        obj.timer[ember] = n;
    }
}

void werewolf_crash_ends(u8 x)
{
    if (--crouches_for[x] != 0) return;
    obj.side[x] = 0;
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

/* ---- it dies ---- */

/* The rows of its picture as they dissolve: from its fur's, and from the man's. */
enum { FUR_ROWS = 0, MAN_ROWS = 0x80, ROWS = 0x37 };

void werewolf_dies(u8 x)
{
    /* 0 werewolf_dying_lands, 1 werewolf_stands_up, 2 werewolf_becomes_man, 3 werewolf_man_kneels,
       4 werewolf_man_dissolves */
    run_nth(0xB5CB, obj.step[x], x);
}

void werewolf_dying_lands(u8 x)
{
    if (obj.y[x] < FLOOR) {
        obj.picture[x] = DROPS;
        if (!fall_and_probe(4, x, NULL)) return;
    }
    play_sound(0x9C);
    animates_anew(x);
    obj.y[x] = FLOOR;
    obj.step[x]++;
}

void werewolf_stands_up(u8 x)
{
    if (!animation_is_over(x, STAND_UP)) return;
    keeps_picture[x] = 1;
    row_dissolving[x] = FUR_ROWS;
    obj.step[x]++;
}

/* The man is there already, behind the fur. */
void werewolf_becomes_man(u8 x)
{
    if (frames_lived[x] & 1) return;
    werewolf_picture_dissolves(row_dissolving[x]);
    if (++row_dissolving[x] != FUR_ROWS + ROWS) return;
    animates_anew(x);
    obj.step[x]++;
}

void werewolf_man_kneels(u8 x)
{
    if (!animation_is_over(x, KNEEL)) return;
    row_dissolving[x] = MAN_ROWS;
    obj.step[x]++;
}

void werewolf_man_dissolves(u8 x)
{
    if (frames_lived[x] & 1) return;
    werewolf_picture_dissolves(row_dissolving[x]);
    if (++row_dissolving[x] != MAN_ROWS + ROWS) return;
    object_clear(ORB_SLOT);
    object_make(STAGE_ORB, x, ORB_SLOT);
    object_clear(x);
}

/* The picture is two cells wide and four high, each of 16 x 16 dots in four planes. From nine below `row` on eight rows
 * lose dots by chance, and the first of the eight all it has left. */
#define rows_dots A_3B40                                     /* what the eight keep, in each byte */
#define cells_at bios.bl                                     /* a list: the cells in video RAM, two for 16 rows */
#define first_row bios.al
#define row_at bios.dl
#define word_at bios.cl

void werewolf_picture_dissolves(u8 row)
{
    enum { FUR_CELLS = 0xBD0B, MAN_CELLS = 0xBD1B };
    first_row = row + 9;
    SET16(cells_at, first_row & MAN_ROWS ? MAN_CELLS : FUR_CELLS);
    for (u8 n = 7; n != 0; n--) {
        random_next(NULL);
        rows_dots[n] = game.random | game.seed[2];
    }
    rows_dots[0] = 0;
    for (int n = 7; n >= 0; n--) {
        row_at = first_row + n;
        u8 next = werewolf_row_dissolves(n, (row_at >> 4 & 7) << 2);
        werewolf_row_dissolves(n, next + 1);
    }
}

/* The n-th of the eight rows, in the cell whose place is at `cell` in the list. */
u8 werewolf_row_dissolves(u8 n, u8 cell)
{
    word_at = (row_at & 0x0F) + rd(PTR(cells_at) + cell);
    cell++;
    u8 high = rd(PTR(cells_at) + cell);
    if (high == 0) return cell;                              /* no cell there */
    bios.ch = high;
    werewolf_word_dissolves(n);
    for (int plane = 1; plane < 4; plane++) {
        word_at += 0x10;
        werewolf_word_dissolves(n);
    }
    return cell;
}

void werewolf_word_dissolves(u8 n)
{
    vdc_select_write();
    io_wr(0x0002, bios.cl);
    io_wr(0x0003, bios.ch);
    vdc_select_read();
    io_wr(0x0002, bios.cl);
    io_wr(0x0003, bios.ch);
    vdc_select_data();
    io_wr(0x0002, io_rd(0x0002) & rows_dots[n]);
    io_wr(0x0003, io_rd(0x0003) & rows_dots[n]);
}
