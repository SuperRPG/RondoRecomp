/* What is kept of Symphony's Richter from the player's disc: this, as it is, is the file in the profile folder. Written
 * by symphony_disc.c, read by symphony.c. */
#pragma once
#include <stdint.h>

#include "symphony.h"

#define SYMPHONY_MAGIC "RondoSy1"
enum {
    SYMPHONY_FRAMES = 213, SYMPHONY_COLORS = 16,
    SYMPHONY_STEPS = 64,             /* of one act at most */
    SYMPHONY_LONGEST = 64,           /* a picture's width and height */
    SYMPHONY_ROOM = SYMPHONY_FRAMES * SYMPHONY_LONGEST * SYMPHONY_LONGEST,
};

typedef struct {
    char magic[8];
    uint32_t colors[SYMPHONY_COLORS];
    struct { int16_t x, y; uint8_t w, h, pad[2]; uint32_t at; } frame[SYMPHONY_FRAMES];
    SymphonyStep act[SY_ACTS][SYMPHONY_STEPS];
    uint32_t pixels;                 /* how many follow, a byte each: 0 nothing there, else the color */
} SymphonyKept;
