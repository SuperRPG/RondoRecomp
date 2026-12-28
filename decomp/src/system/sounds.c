/* The rest of the game's way to the sound driver (sound/): its code lies in the windows 4 to 6 for as long as it works,
 * and then what was there comes back. And playing a sample, by hand if the System Card is too old to do it right. */
#include "system.h"

enum { DRIVER_AT_WORK = 0x80 };                              /* game.sound_busy: an interrupt leaves it alone */
enum { ALL_SOUNDS_STOP = 0xFF };                             /* a sound's number */
enum { MUSIC_STOPPED = 0x18 };                               /* game.flags: the music has been stopped already */
enum { FADES_FAST = 0x0C };                                  /* the System Card's CD_FADE: the music, in 2.5 seconds */

static void driver_windows(void)
{
    set_window(4, SOUND);
    set_window(5, SOUND + 1);
    set_window(6, SOUND + 2);
}

/* Gives back what register a has: the number again, or the bank that was in window 4. */
u8 play_sound(u8 number)
{
    if (game.sound_busy & DRIVER_AT_WORK) return number;
    game.sound_busy = DRIVER_AT_WORK;
    for (int window = 0; window < 3; window++) game.kept_banks[window] = bank_at(4 + window);
    driver_windows();
    sound_start(number);
    for (int window = 2; window >= 0; window--) set_bank(4 + window, game.kept_banks[window]);
    game.sound_busy = 0;
    return game.kept_banks[0];
}

/* A sound like any other, which ends all the others. */
void sounds_stop(void)
{
    play_sound(ALL_SOUNDS_STOP);
}

void music_and_sounds_stop(void)
{
    if (!(game.flags & MUSIC_STOPPED)) card_15(FADES_FAST);
    sounds_stop();
}

/* At once, whatever the driver is doing. */
void sounds_stop_now(void)
{
    u8 before[3] = { bank_at(4), bank_at(5), bank_at(6) };
    driver_windows();
    sounds_all_off();
    for (int window = 2; window >= 0; window--) set_bank(4 + window, before[window]);
}

/* 60 times a second: the notes go on. */
void sounds_play_on(void)
{
    if (game.sound_busy != 0) return;
    game.sound_busy = DRIVER_AT_WORK;
    u8 before[3] = { bank_at(4), bank_at(5), bank_at(6) };
    driver_windows();
    sounds_tick();
    for (int window = 2; window >= 0; window--) set_bank(4 + window, before[window]);
    game.sound_busy = 0;
}

/* ---- samples: voices and sounds that were recorded ---- */

/* the ports of the CD unit's sample player */
enum { INTERRUPTS_WANTED = 0x1802, INTERRUPTS_NOW, SAMPLE_LOW = 0x1808, SAMPLE_HIGH, SAMPLE_READ = 0x180A,
       SAMPLE_STATUS = 0x180C, SAMPLE_CONTROL, SAMPLE_SPEED };
enum { AT_ITS_END = 1, PLAYS = 8, IS_ON = 0x20 };

/* The original's instructions for this read a port twice. */
static void port_on(u16 port, u8 bits)
{
    io_read(port);
    io_wr(port, io_rd(port) | bits);
}
static void port_off(u16 port, u8 bits)
{
    io_read(port);
    io_wr(port, io_rd(port) & ~bits);
}

bool system_card_is_1(void)
{
    u8 below;
    u8 version = card_30(&below);
    return version_is_1(version, below);
}

/* 1.0 */
bool version_is_1(u8 version, u8 below)
{
    return version == 1 && below == 0;
}

/* Plays one from the samples' memory: from where in bios.bl and bios.bh, how long in bios.al and bios.ah, how fast in
 * bios.dh. Not if one plays already, by hand. */
u8 adpcm_play(void)
{
    bios.dl = 0;                             /* once */
    if (!system_card_is_1()) return card_20();
    bool silent;
    u8 status = adpcm_busy(&silent);
    if (!silent) return status;
    if (bios.dh >= 0x10) return bios.dh;
    io_wr(SAMPLE_SPEED, bios.dh);
    io_wr(SAMPLE_LOW, bios.bl);
    io_wr(SAMPLE_HIGH, bios.bh);
    adpcm_set_address();
    io_wr(SAMPLE_LOW, bios.al);
    io_wr(SAMPLE_HIGH, bios.ah);
    port_on(SAMPLE_CONTROL, 0x10);           /* that was the length */
    port_off(SAMPLE_CONTROL, 0x10);
    port_on(INTERRUPTS_WANTED, 8);           /* an interrupt at its end */
    io_wr(SAMPLE_CONTROL, 0x60);             /* go */
    return 0;
}

/* Not 0 while a sample plays. */
u8 adpcm_busy(bool *r_silent)
{
    if (!(io_rd(SAMPLE_STATUS) & AT_ITS_END)) io_read(INTERRUPTS_NOW);
    u8 status = io_rd(SAMPLE_CONTROL) & IS_ON;
    if (status == 0) status = io_rd(SAMPLE_STATUS) & PLAYS;
    if (r_silent) *r_silent = status == 0;
    return status;
}

/* What is in the port for it is where the sample starts. */
void adpcm_set_address(void)
{
    port_on(SAMPLE_CONTROL, 8);
    io_read(SAMPLE_READ);
    port_off(SAMPLE_CONTROL, 8);
}
