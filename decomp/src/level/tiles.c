/* Changes of the video RAM while the level is shown: new cells on the background's map (a wall that has fallen, a
 * door that opens), new tiles, and tiles that are copied over others, so that all cells that show them move. Eight
 * at a time, one step each in every frame, done by the screen's interrupt. tiles.effect[x] says what slot x does,
 * tiles.number[x] which one.
 *
 * What is put there comes in numbered lists of pieces (tiles_put_list); up to $7F they are the same in all stages,
 * from $80 on they are the stage's own. This runs in the interrupt, so what it leaves in tmp[] and arg[] has to be
 * as in the original, needed or not; and it hands on register Y (`y`), which nobody needs either. */
#include "english.h"
#include "objects.h"

enum { ANIMATION = 1, PUT_ONCE, SCRIPT };                      /* tiles.effect */
enum { SLOTS_OF_TILES = 8, NUMBERED_ROUTINE = 0x8151, STEPS_ROUTINE = 0x8018 };
enum { ANIMATIONS = 0x9800, LISTS = 0x9802, OWN = 0x80 };      /* where the pointers to the tables are */

/* the video chip's address and data */
static void write_to(u16 at)
{
    vdc_select_write();
    io_wr(0x0002, at);
    io_wr(0x0003, at >> 8);
}
static void read_from(u16 at)
{
    vdc_select_read();
    io_wr(0x0002, at);
    io_wr(0x0003, at >> 8);
}
static void put_word(u8 low, u8 high)
{
    io_wr(0x0002, low);
    io_wr(0x0003, high);
}
static void put_word_from(u16 at)
{
    io_wr(0x0002, rd(at));
    io_wr(0x0003, rd(at + 1));
}

/* ---- the eight slots ---- */

void tiles_work(u8 *y)
{
    u8 last = y ? *y : LEFTOVER(y);
    for (int x = SLOTS_OF_TILES - 1; x >= 0; x--) {
        if (tiles.effect[x] != 0) last = call_regs(STEPS_ROUTINE, (Regs){.a = tiles.effect[x], .x = x, .y = last}).y;
    }
    if (y) *y = last;
}

static void stop(u8 x)
{
    tiles.effect[x] = 0;
    tiles.number[x] = 0;
    tiles.wait[x] = 0;
    tiles.at[x] = 0;
}

static u8 put_numbered(u8 number)
{
    return call_regs(NUMBERED_ROUTINE, (Regs){.a = number, .n = number >= OWN}).y;
}

/* Pairs of how long and which list, $FF at the end. Nobody starts one of these, and that may be why this was never
 * seen: $FE is to start it over, but it puts the list that has the animation's own number there and stops. */
static u8 animation_steps(u8 x, u8 y)
{
    enum { AGAIN = 0xFE, END = 0xFF };
    if (tiles.wait[x] != 0) {
        tiles.wait[x]--;
        return y;
    }
    SET16(bios.al, rd16(ANIMATIONS));
    SET16(tmp[0], nth(PTR(bios.al), tiles.number[x]));
    u8 at = tiles.at[x] << 1, frames = rd(PTR(tmp[0]) + at);
    if (frames == END) {
        stop(x);
        return at;
    }
    if (frames == AGAIN) {
        y = put_numbered(tiles.number[x]);
        stop(x);
        return y;
    }
    tiles.wait[x] = frames;
    tiles.at[x]++;
    return put_numbered(rd(PTR(tmp[0]) + (u8)(at + 1)));
}

/* ---- scripts, which copy tiles from one place of the video RAM to another ---- */

enum { WAIT, COPY_TILES, START_OVER, COPY, END_FROM = 0x80 };  /* their commands */

static u8 script_starts(u8 x, u16 scripts)
{
    u8 at = tiles.number[x] << 1;
    tiles.list[x] = rd(scripts + at);
    tiles.list_high[x] = rd(scripts + at + 1);
    return at;
}

static u8 script_command(u8 x)
{
    tmp[0] = tiles.list[x];
    tmp[1] = tiles.list_high[x];
    return rd(PTR(tmp[0]));
}

void tiles_script_goes_on(u8 bytes, u8 x)
{
    add_pair(&tiles.list_high[x], &tiles.list[x], bytes);
}

static void copy_words(u16 from, u16 to, u16 how_many)
{
    vdc_step_1();
    read_from(from);
    write_to(to);
    vdc_select_data();
    u8 words = rd(how_many);
    do {
        io_wr(0x0002, io_rd(0x0002));
        io_wr(0x0003, io_rd(0x0003));
    } while (--words != 0);
}

/* It stands still while the game is paused. */
static u8 script_steps(u8 x, u16 scripts, u8 y)
{
    if (game.holds & 1) return y;
    if (tiles.at[x] == 0) {
        tiles.at[x]++;
        y = script_starts(x, scripts);
    } else if (tiles.wait[x] != 0) {
        tiles.wait[x]--;
        return y;
    }
    u8 command;
    while ((command = script_command(x)) != WAIT) {
        u16 at = PTR(tmp[0]);
        if (command >= END_FROM) {
            stop(x);
            return y;
        }
        if (command == START_OVER) {
            y = script_starts(x, scripts);
        } else if (command == COPY_TILES) {                    /* whole tiles' places: three digits of each */
            u8 last_digits = rd(at + 3);
            copy_words(rd(at + 1) << 8 | (last_digits & 0xF0), rd(at + 2) << 8 | (last_digits & 0x0F) << 4, at + 4);
            tiles_script_goes_on(5, x);
            y = 0;
        } else {
            copy_words(rd16(at + 1), rd16(at + 3), at + 5);
            tiles_script_goes_on(6, x);
            y = 0;
        }
    }
    tiles.wait[x] = rd(PTR(tmp[0]) + 1);
    tiles_script_goes_on(2, x);
    return 1;
}

void tiles_effect_steps(u8 effect, u8 x, u16 scripts, u8 *y)
{
    u8 last = y ? *y : LEFTOVER(y);
    if (effect == ANIMATION) {
        last = animation_steps(x, last);
    } else if (effect == SCRIPT) {
        last = script_steps(x, scripts, last);
    } else {
        last = put_numbered(tiles.number[x]);
        stop(x);
    }
    if (y) *y = last;
}

/* ---- the lists ---- */

u8 tiles_put_numbered(u8 number, bool own, u16 own_lists)
{
    if (own) {
        SET16(arg[4], nth(own_lists, number));
    } else {
        SET16(bios.al, rd16(LISTS));
        SET16(arg[4], nth(PTR(bios.al), number));
    }
    return tiles_put_list(0);
}

void tiles_put_list_0(u8 at)
{
    tiles_put_list(at);
}

/* a piece of the list at arg[4], arg[5], the way tiles_put_packed wants it */
#define piece_flags arg[1]
#define piece_data PTR(arg[2])
#define piece_place PTR(arg[6])                                /* in the video RAM */
enum { NOT_ON_THE_MAP = 0x01, PLAIN = 0x80 };                  /* its flags */

static u8 next_byte(u8 *at)
{
    return rd(PTR(arg[4]) + (*at)++);
}

/* Each piece: the bank its data is in, flags, its place in the video RAM and where the data is; then, if that
 * isn't packed, how many tiles. $FF at the end. */
u8 tiles_put_list(u8 at)
{
    enum { END = 0xFF };
    u8 bank;
    while ((bank = rd(PTR(arg[4]) + at)) != END) {
        at++;
        if (game.other_banks & 1) {
            if (bank == 0) bank = 0x31;
        } else if (bank >= 0x28 && bank < 0x30) {              /* where they would be with the other banks */
            bank -= 0x18;
        }
        set_bank(5, bank + game.first_bank);
        set_bank(6, bank + game.first_bank + 1);
        piece_flags = next_byte(&at);
        vdc_step_1();
        vdc_select_write();
        arg[6] = next_byte(&at);
        io_wr(0x0002, arg[6]);
        arg[7] = next_byte(&at);
        io_wr(0x0003, arg[7]);
        arg[2] = next_byte(&at);
        arg[3] = next_byte(&at);
        vdc_select_data();
        if (piece_flags & PLAIN) tiles_put_plain(next_byte(&at));
        else tiles_put_packed();
    }
    return at;
}

/* Packed cells of the map, or whatever else. */
void tiles_put_packed(void)
{
    enum { SAME_HIGH = 0, GO_TO = 0xFD, GO_ON = 0xFE, END = 0xFF };
    u8 code, size;
    while ((code = rd(piece_data)) != END) {
        if (code == GO_TO && (size = english_picture(piece_data)) != 0) {
            /* (it is where it belongs) */
        } else if (code == GO_TO) {
            vdc_select_write();
            arg[6] = rd(piece_data + 1);
            io_wr(0x0002, arg[6]);
            arg[7] = rd(piece_data + 2);
            io_wr(0x0003, arg[7]);
            vdc_select_data();
            size = 3;
        } else if (code == GO_ON) {                            /* so far from the last place gone to; round the map */
            vdc_select_write();
            int to = arg[6] + rd(piece_data + 1);
            io_wr(0x0002, to);
            to += (arg[7] + rd(piece_data + 2)) << 8;
            io_wr(0x0003, (piece_flags & NOT_ON_THE_MAP ? to : to & 0x0FFF) >> 8);
            vdc_select_data();
            size = 3;
        } else if (code & 0x80) {                              /* so many words */
            size = 1;
            tmp[8] = code & 0x7F;
            do {
                io_wr(0x0002, rd(piece_data + size++));
                io_wr(0x0003, rd(piece_data + size++));
            } while (--tmp[8] != 0);
        } else if (code == SAME_HIGH) {                        /* so many that have their high byte in common */
            size = 3;
            tmp[8] = rd(piece_data + 1);
            tmp[9] = rd(piece_data + 2);
            do put_word(rd(piece_data + size++), tmp[9]);
            while (--tmp[8] != 0);
        } else {                                               /* the same one so many times */
            tmp[8] = code;
            tmp[9] = rd(piece_data + 1);
            tmp[0xA] = rd(piece_data + 2);
            do put_word(tmp[9], tmp[0xA]);
            while (--tmp[8] != 0);
            size = 3;
        }
        SET16(arg[2], piece_data + size);
    }
}

void tiles_put_plain(u8 how_many)
{
    do {
        for (int n = 0; n < 0x20; n += 2) put_word_from(piece_data + n);
        SET16(arg[2], piece_data + 0x20);
    } while (--how_many != 0);
}
