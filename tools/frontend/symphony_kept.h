/* What is kept of one of Symphony's heroes from the player's disc: this, as it is, is the hero's file in the profile
 * folder. Written by symphony_disc.c, read by symphony.c. */
#pragma once
#include <stdint.h>

#include "symphony.h"
#include "symphony_acts.h"

#define SYMPHONY_MAGIC "RondoSy2"
enum {
    SYMPHONY_COLORS = 16,
    SYMPHONY_SETS = 8,               /* the hero's colors, and those of what the hero strikes with */
    SYMPHONY_PICTURES = 256,         /* the first is none */
    SYMPHONY_ACTS = 48,
    SYMPHONY_STEPS = 64,             /* of one act at most */
    SYMPHONY_LONGEST = 128,          /* a picture's width and height */
    SYMPHONY_ROOM = 0x200000,        /* for all pixels */
};

typedef struct {
    char magic[8];
    uint32_t hero;                   /* enum SymphonyHero */
    uint32_t pixels;                 /* how many follow, a byte each: 0 nothing there, else the color */
    uint32_t colors[SYMPHONY_SETS][SYMPHONY_COLORS];
    struct { int16_t x, y; uint8_t w, h, set, light; uint32_t at; } frame[SYMPHONY_PICTURES];     /* light: VdcPainting */
    SymphonyStep act[SYMPHONY_ACTS][SYMPHONY_STEPS];         /* one without steps: not there */
} SymphonyKept;

/* Behind the pixels: what the hero says. A file without it is from before there were voices, or from a disc whose sound
 * files are others: then this game's Richter speaks for the hero. */
#define SYMPHONY_VOICES_MAGIC "RondoVo1"
enum { SYMPHONY_VOICES = 16, SYMPHONY_VOICES_ROOM = 0x40000, SYMPHONY_FASTEST_VOICE = 48000 };
typedef struct {
    char magic[8];
    uint32_t samples;                /* how many follow, 16 bits each */
    struct { uint32_t at, n, rate; } voice[SYMPHONY_VOICES];                 /* enum SymphonyVoice; n 0: there is none */
} SymphonyKeptVoices;
_Static_assert(SV_VOICES <= SYMPHONY_VOICES, "the file has no place for them all");

/* The file of version 2.0, which had Richter only */
#define SYMPHONY_MAGIC_2_0 "RondoSy1"
enum { SYMPHONY_FRAMES_2_0 = 213, SYMPHONY_ACTS_2_0 = 20 };
typedef struct {
    char magic[8];
    uint32_t colors[SYMPHONY_COLORS];
    struct { int16_t x, y; uint8_t w, h, pad[2]; uint32_t at; } frame[SYMPHONY_FRAMES_2_0];
    SymphonyStep act[SYMPHONY_ACTS_2_0][SYMPHONY_STEPS];
    uint32_t pixels;
} SymphonyKept2_0;
