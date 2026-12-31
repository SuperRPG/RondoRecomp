/* What the sound driver's files share. */
#pragma once

#include "objects.h"

/* the sound chip: six channels, each with a waveform of 32 steps; PSG_SELECT says which one the others are for */
enum {
    PSG_SELECT = 0x0800, PSG_BALANCE, PSG_PERIOD, PSG_PERIOD_HIGH, PSG_CONTROL, PSG_PAN, PSG_WAVEFORM, PSG_NOISE,
    PSG_LFO, PSG_LFO_CONTROL
};

/* the driver has eight: 0-5 play the music, 6 and 7 the effects, on the chip's last two */
enum { FIRST_EFFECT = 6, CHANNELS = 8, SHARED = 4 };

enum { NOISE = 0xFF };                                       /* channel.instrument */
enum { SILENCE = 0x1F };                                     /* off the volume: nothing is left */

/* A number of the driver's own in two bytes, the low one first: driver.value; set16 sets one. */
static inline u16 word(const u8 *at) { return at[0] | at[1] << 8; }

/* Numbers of a channel that take two bytes, the whole ones and 256ths: channel.pitch and channel.pitch_part. */
#define BOTH(name, x) ((u16)(channel.name[x] << 8 | channel.name##_part[x]))
#define SET_BOTH(name, x, v) set_pair(&channel.name[x], &channel.name##_part[x], v)
#define ADD_BOTH(name, x, v) add_pair(&channel.name[x], &channel.name##_part[x], v)

/* An effect plays on the chip's channel of this one of the music's: it mustn't touch it. */
static inline bool effect_has_it(u8 x)
{
    return x >= SHARED && x < FIRST_EFFECT && channel.sound[x + 2] != 0;
}
