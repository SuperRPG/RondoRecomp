/* The program at the disc's start, which the System Card loads and calls: it empties the picture, says where the disc's
 * two kinds of tracks begin, loads what always stays in memory, and starts the game. With a card of before version 3 it
 * loads another program instead, a small stage of its own that says which card is needed. */
#include "disc.h"

enum { FIRST_LOAD = 0x312F };                                /* the only entry of its table; as data_load's */
enum { BANKS = 0, END = 0x80 };                              /* and its list's commands: others load */
enum { EMPTY_TILE = 0x0110, TILE_WORDS = 16, MAP_WORDS = 0x1000 };
enum { FROM_FIRST_DATA_TRACK = 0x80 };                       /* bios.bh, with the number of the track */

static void picture_empty(void)
{
    chip_set(CHIP_WRITES_AT, EMPTY_TILE * TILE_WORDS);
    vdc_select(CHIP_DATA);
    for (int i = 0; i < TILE_WORDS; i++) chip_put(0);
    vdc_step_1();
    chip_set(CHIP_WRITES_AT, 0);
    vdc_select(CHIP_DATA);
    for (int i = 0; i < MAP_WORDS; i++) chip_put(EMPTY_TILE);
}

static void tracks_begin(u8 bh, u8 al, u8 cl)
{
    bios.bh = bh;
    bios.al = al;
    bios.cl = cl;
    card(2, (Regs){0});
}

/* So many records to an address, until it has worked */
static void records_load(u16 entry, u8 at, u8 records, u16 to)
{
    enum { TO_ADDRESS = 1 };
    do {
        disc_place(entry);
        disc_place_moves(at);
        bios.dh = TO_ADDRESS;
        SET16(bios.bl, to);
        bios.al = records;
    } while (card_3() != 0);
}

static void resident_loads(void)
{
    u16 list = rd16(FIRST_LOAD + 3);
    for (u8 command; !((command = rd(list)) & END);) {
        if (command == BANKS) {
            for (int n = 0; n < 3; n++) set_window(4 + n, rd(list + 1 + n));
            list += 4;
        } else {
            records_load(FIRST_LOAD, rd(list + 1), rd(list + 2), 0x8000);
            list += 3;
        }
    }
}

static void other_program(void)
{
    enum { ITS_RECORD = 0x23, ITS_RECORDS = 0x14, CARDS_OWN_BANK = 0xFFF5, PROGRAM_START = 0x4000 };
    game.first_bank = rd(CARDS_OWN_BANK);
    for (int n = 0; n < 4; n++) set_window(2 + n, n);
    do {
        bios.cl = 0;
        bios.ch = 0;
        bios.dl = ITS_RECORD;
        bios.dh = 1;
        SET16(bios.bl, PROGRAM_START);
        bios.al = ITS_RECORDS;
    } while (card_3() != 0);
    call_at(PROGRAM_START);
}

void boot_program(void)
{
    enum { VERSION = 30, MEMORY = 74, NEEDS = 3 };
    picture_empty();
    tracks_begin(FROM_FIRST_DATA_TRACK | 1, 2, 1);
    tracks_begin(FROM_FIRST_DATA_TRACK | 2, 0x22, 2);
    Regs memory = {.c = 1};
    if (card(VERSION, (Regs){0}).x >= NEEDS) memory = card(MEMORY, (Regs){0});
    if (memory.c) {
        other_program();
        return;
    }
    game.first_bank = memory.a;                              /* of the card's 24 */
    resident_loads();
    set_window(2, 1);
    set_window(3, RESIDENT);
    game_start();
}
