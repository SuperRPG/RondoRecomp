/* Reading the disc: the tables that say where on it things are. Each entry of a table is so many bytes long; the
 * System Card multiplies. */
#pragma once

#include "system.h"

/* the tables: programs, pictures and rooms; samples; speech; tracks of music; and how long an entry is */
enum { DATA_LISTS = 0x74D1, SAMPLES = 0x7135, SPEECHES = 0x720D, TRACKS = 0x7250 };
enum { DATA_BYTES = 5, SAMPLES_BYTES = 4, SPEECH_BYTES = 5, TRACK_BYTES = 6 };

/* the places in them count from the disc's start, the System Card from the data track's: its first record */
enum { DATA_TRACK = 0x0F32 };

/* Where entry n is; it goes to tmp[0], too. */
static inline u16 disc_record(u8 n, u8 bytes, u16 table)
{
    bios.al = n;
    bios.bl = bytes;
    card_63();
    SET16(tmp[0], table + PTR(bios.cl));
    return PTR(tmp[0]);
}

/* For the System Card: the record on the disc that `entry` says; */
static inline void disc_place(u16 entry)
{
    int place = (rd(entry) | rd(entry + 1) << 8 | rd(entry + 2) << 16) - DATA_TRACK;
    bios.dl = place;
    bios.ch = place >> 8;
    bios.cl = place >> 16;
}
/* and so many after it. */
static inline void disc_place_moves(u8 records)
{
    int place = (bios.dl | bios.ch << 8 | bios.cl << 16) + records;
    bios.dl = place;
    bios.ch = place >> 8;
    bios.cl = place >> 16;
}

/* Where a track of music starts: minutes, seconds and frames. */
static inline void disc_track_start(u16 track)
{
    enum { IN_MINUTES = 0x40 };
    bios.bh = IN_MINUTES;
    SET16(bios.al, rd16(track));
    bios.bl = rd(track + 2);
}

/* Stops what the drive is doing. */
static inline void disc_stops(void)
{
    while (card_8() != 0) {}
}
