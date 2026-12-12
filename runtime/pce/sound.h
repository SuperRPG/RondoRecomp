/* PC Engine sound: the HuC6280 PSG (6 wavetable channels, DDA, noise; tones band-limited,
 * see sound.c) and the CD-ROM ADPCM voice playback (MSM5205-style 4-bit ADPCM from 64 KiB
 * of ADPCM RAM).
 *
 * Rendering catches up to the master clock on every register write, so changes land on
 * the right output sample; finished samples wait in a ring buffer until the frontend asks
 * for them. CD audio is mixed in separately (pce_audio_render). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct Disc;

#define SND_RATE 44100
#define SND_RING 16384                 /* stereo frames */

/* The CD unit's fader (CD_FADE): a volume goes down from 256 to 0, one step each FADE_SHORT or
 * FADE_LONG output samples. A fade under way is an int, as the save states hold it: the samples
 * a step takes, and above them those left of this one; 0 = none. */
#define FADE_SHORT 431                 /* 2.5 s in all */
#define FADE_LONG 1034                 /* 6 s */
static inline int fade_begin(int samples) { return samples << 16 | samples; }
/* one output sample of it */
static inline void fade_sample(int *fade, int *volume)
{
    if (!*fade) return;
    if (*fade < 0) *fade = fade_begin(FADE_SHORT);   /* (in a state saved by 1.5.1 or older) */
    if ((*fade >> 16) > 1) {
        *fade -= 1 << 16;
        return;
    }
    *fade = fade_begin(*fade & 0xFFFF);
    if (--*volume <= 0) *volume = *fade = 0;
}

typedef struct PsgChannel {
    uint16_t freq;                     /* 12-bit period; 0 = 4096 */
    uint8_t control;                   /* bit 7 on, bit 6 DDA, bits 0-4 volume */
    uint8_t balance;                   /* left << 4 | right */
    uint8_t wave[32];                  /* 5-bit samples */
    uint8_t wave_index;                /* write index */
    uint8_t dda;
    uint8_t noise;                     /* channels 4/5: bit 7 on, bits 0-4 frequency */
    double phase;                      /* waveform position, 0..32 */
    double noise_clock;
    uint32_t lfsr;
    float amp_l, amp_r;
} PsgChannel;

typedef struct Sound {
    PsgChannel ch[6];
    uint8_t select, global_balance, lfo_freq, lfo_ctrl;

    /* ADPCM */
    const uint8_t *ram;                /* 64 KiB ADPCM RAM (owned by the system) */
    const struct Disc *disc;           /* for AD_CPLAY streaming (owned by the system) */
    bool ad_stream;                    /* data comes from the CD, not ADPCM RAM */
    int ad_stream_lba;                 /* next sector to read */
    uint16_t ad_stream_off;            /* byte offset in the cached sector */
    int ad_sec_lba;                    /* sector in ad_sec, -1 = none */
    uint8_t ad_sec[2048];
    bool ad_playing, ad_repeat;
    uint16_t ad_start, ad_addr;
    uint32_t ad_len, ad_left;          /* bytes */
    uint8_t ad_rate;
    bool ad_low;                       /* next nibble is the byte's low one (the high one plays first) */
    int ad_signal, ad_index;
    int ad_prev, ad_cur;               /* last two decoded samples (12-bit) */
    double ad_phase;
    int ad_volume, ad_fade;            /* 0..256; fade_sample */

    /* diagnostics */
    bool lfo_used;
    uint64_t psg_writes, psg_samples, adpcm_samples;   /* writes; samples with PSG / ADPCM output */

    /* output clock and buffer */
    uint64_t last_master;
    double frac;
    int16_t ring[SND_RING * 2];
    uint32_t head, count;
} Sound;

void sound_reset(Sound *s, const uint8_t *adpcm_ram, const struct Disc *disc);
/* Render output up to master clock `now`. */
void sound_advance(Sound *s, uint64_t now);
/* Let the master clock go on by `master` cycles that make no sound. A line of the emulation ends
 * after the code that crosses its end, and the next one starts from there, so the lines of a
 * frame run 0.5 - 4.5% over the hardware's, more in busy scenes. The output plays a frame in a
 * frame's time, so sound made for the overrun too came out that much sharp: 13 to 77 cents,
 * changing from scene to scene (issues #8 and #20). With each line's overrun held, a frame makes
 * a frame's worth of sound at the right pitch. */
void sound_hold(Sound *s, uint64_t master);
/* PSG register write at master clock `now` (reg = address & 15). */
void sound_psg_write(Sound *s, uint64_t now, uint8_t reg, uint8_t v);
/* ADPCM playback from ADPCM RAM (AD_PLAY): rate 0..15 = 32 kHz / (16 - rate). */
void sound_adpcm_play(Sound *s, uint64_t now, uint16_t start, uint32_t len, uint8_t rate, bool repeat);
void sound_adpcm_stop(Sound *s, uint64_t now);
/* AD_CPLAY: stream `bytes` of ADPCM straight from the CD starting at absolute `lba`. */
void sound_adpcm_stream(Sound *s, uint64_t now, int lba, uint32_t bytes, uint8_t rate);
/* Fade the ADPCM volume out (FADE_SHORT or FADE_LONG; 0 = cancel and restore). */
void sound_adpcm_fade(Sound *s, int samples);
/* A host voice (the frontend's own sounds, e.g. secret.c's door): `len` bytes of ADPCM in
 * the game's format (high nibble first) at `rate` (as AD_PLAY's), from `data` (the caller's,
 * kept until it ends or is stopped), mixed over the game's sound at the ADPCM's level. Not
 * part of the system's state (save states, rewind). */
void sound_extra_play(const uint8_t *data, uint32_t len, uint8_t rate);
/* ... at `volume` (256: the ADPCM's level), its highs softened by `soften` (0 none - 255: a
 * one-pole low-pass, its new sample's share 256 - soften) */
void sound_extra_play_at(const uint8_t *data, uint32_t len, uint8_t rate, int volume, int soften);
void sound_extra_stop(void);
/* Take up to n frames of mixed PSG + ADPCM output (adds to out); returns frames taken. */
int sound_take(Sound *s, int16_t *out, int n);
/* Drop all but the newest `keep` frames left in the buffer. */
void sound_trim(Sound *s, uint32_t keep);
/* Take a frame's output as exactly n frames (adds to out). A frame makes what the output takes,
 * to a sample either way (sound_hold), so it is taken as it is, and up to SND_SPARE samples wait
 * for the next. With fewer than n or more than that waiting, all of it is stretched or squeezed
 * to fit (linear interpolation), so no delay builds up. More than n * 5/4 waiting is a backlog
 * (frames run with no output taken): the older part is dropped first. */
#define SND_SPARE 8
int sound_take_fit(Sound *s, int16_t *out, int n);
