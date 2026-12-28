/* The game's file in the backup RAM, by way of the System Card. All saves are in one file of 144 bytes; while the
 * game works with it, it is at $7D00. */
#include "system.h"

enum { FILE_NAME = 0x6C9A, FORMAT_NAME = 0x6C8F, FILE_BYTES = 0x90 };
enum { SAVES = 0x7D00 };                                     /* where it is in memory */
enum { NEEDED = FILE_BYTES + 2 };                            /* free bytes */

/* What reading and writing want to know: name, memory, how much, from which byte of the file. */
static void whole_file(void)
{
    SET16(bios.al, FILE_NAME);
    SET16(bios.bl, SAVES);
    SET16(bios.cl, FILE_BYTES);
    SET16(bios.dl, 0);
}

/* 0: it was there. */
u8 backup_read(void)
{
    whole_file();
    return card_26();
}

/* 0: it is saved; else there is no room, or it failed. */
u8 backup_write(void)
{
    SET16(bios.al, FILE_NAME);
    card_28();                                               /* the old one goes */
    return backup_make_new();
}

u8 backup_make_new(void)
{
    card_25();                                               /* how much is free, in bios.cl and ch */
    return backup_put_if_room();
}

u8 backup_put_if_room(void)
{
    if ((s16)(PTR(bios.cl) - NEEDED) < 0) return 1;
    whole_file();
    return card_27();
}

/* If even that fails the game stops here. */
void backup_format(void)
{
    SET16(bios.al, FORMAT_NAME);
    if (card_24() == 0) return;
    for (;;) idle();
}
