/* What is heard from the disc: the samples of an area (screams, blows, short cries), loaded into the sample chip's
 * memory; speech, played as it is read; and the tracks of music.
 *
 * If the drive is at work it is stopped first, and whatever fails is tried again until it works. */
#include "disc.h"

/* 0 once something has been read; nobody asks for it */
#define samples_pending driver.samples_pending

/* ---- the samples of an area ---- */

/* `set`: each area has one for Richter and one for Maria. */
void samples_load(u8 set)
{
    if (set == game.area) return;
    game.area = set;
    card_22();                                               /* no sample may be playing */
    while (card_23() != 0) {}
    SET16(tmp[0], SAMPLES + (u8)(set * SAMPLES_BYTES));
    samples_read();
}

void samples_read(void)
{
    samples_read_if_ready(card_9(0));
}

void samples_read_if_ready(u8 busy)
{
    if (busy != 0) {
        disc_stops();
        samples_read();
        return;
    }
    disc_place(PTR(tmp[0]));
    bios.al = rd(PTR(tmp[0]) + 3);                           /* so many records, */
    bios.dh = 0;
    SET16(bios.bl, 0);                                       /* to the start of the chip's memory */
    samples_are_read(card_17());
}

void samples_are_read(u8 error)
{
    if (error != 0) samples_read();
    else samples_pending = 0;
}

/* ---- the prologue's, which are in no table ---- */

void prologue_samples_load(void)
{
    prologue_samples_if_ready(card_9(0));
}

void prologue_samples_if_ready(u8 busy)
{
    enum { RECORD = 0x0199, RECORDS = 0x20 };
    if (busy != 0) {
        disc_stops();
        prologue_samples_load();
        return;
    }
    bios.dl = (u8)RECORD;
    SET16(bios.cl, RECORD & 0xFF00);
    bios.al = RECORDS;
    bios.dh = 0;
    SET16(bios.bl, 0);
    prologue_samples_are_read(card_17());
}

void prologue_samples_are_read(u8 error)
{
    if (error != 0) prologue_samples_load();
    else samples_pending = 0;
}

/* ---- speech ---- */

void speech_play(u8 speech)
{
    bios.al = speech;
    bios.bl = SPEECH_BYTES;
    card_63();
    speech_find();
}

void speech_find(void)
{
    SET16(tmp[0], SPEECHES + PTR(bios.cl));
    speech_start();
}

void speech_start(void)
{
    speech_start_if_ready(card_9(0));
}

void speech_start_if_ready(u8 busy)
{
    enum { RATE = 0x0E };                                    /* 16 kHz */
    if (busy != 0) {
        disc_stops();
        speech_start();
        return;
    }
    disc_place(PTR(tmp[0]));
    SET16(bios.al, rd16(PTR(tmp[0]) + 3));                   /* so many records */
    bios.bl = 0;
    bios.dh = RATE;
    speech_has_started(card_21());
}

void speech_has_started(u8 error)
{
    if (error != 0) speech_start();
    else samples_pending = 0;
}

/* ---- music ---- */

enum { OVER_AND_OVER = 0x41, ONCE = 0x42 };                  /* music_mode */

static void track_plays(u8 number, u8 mode)
{
    music_mode = mode;
    game.tune = number;
    disc_record(number, TRACK_BYTES, TRACKS);
    do {
        u16 track = PTR(tmp[0]);
        disc_track_start(track);
        bios.dh = music_mode;
        SET16(bios.cl, rd16(track + 3));                     /* and where it ends */
        bios.dl = rd(track + 5);
    } while (card_6(bios.dl) != 0);
    card_15(0);                                              /* no fading any more */
}

void music_play(u8 number)
{
    track_plays(number, OVER_AND_OVER);
}

void music_play_once(u8 number)
{
    track_plays(number, ONCE);
}

/* The one there was, from its start. */
void music_play_again(void)
{
    music_play(game.tune);
}
