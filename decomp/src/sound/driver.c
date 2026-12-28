/* The sound driver: what play_sound asks for starts here, and sounds_tick keeps it going, once a frame.
 *
 * There are three kinds of sounds, told apart by their numbers. Effects play on one or both of two channels of their
 * own, which borrow the sound chip's last two from the music; music has all six; voices are samples, which the ADPCM
 * chip plays from its own memory. Each effect and voice has a priority: one with less can't cut off one with more.
 * channel.c plays the notes, handlers.c has the commands between them, pitch.c and psg.c say what the chip gets. */
#include "sound.h"

/* the sounds' numbers, and those that are orders */
enum {
    PAUSE = 0x53, FIRST_ON_BOTH = 0x3D, FIRST_MUSIC = 0x55, DEATH = 0x60, GAME_OVER = 0x61,
    FIRST_VOICE = 0x62, FIRST_LATE_VOICE = 0x72,
    MONO = 0xFC, STEREO, FADE_OUT, ALL_OFF
};
enum { STAGE_6 = 0x0C };                                     /* game.stage: from here on the late voices are others */

/* An effect's entry: its priority, and where the list of its channels' data is. A piece of music's: only that. A
 * voice's: its priority, its place in the ADPCM chip's memory, its length and its speed. */
enum { EFFECTS = 0xB7FB, MUSIC = 0xB8FA, VOICES = 0xB914, LATE_VOICES = 0xBC44 };

/* driver.voice_flags */
enum { WAITS = 1, LATE = 0x80 };

/* driver.playing */
enum { MUSIC_PLAYS = 0x3F, EFFECTS_PLAY = 0xC0 };

enum { FADE_STEP = 0x10, FADED = 0x14 };                     /* frames; steps */

static inline void voice_stop(void) { card_22(); }           /* AD_STOP */
static inline bool voice_sounds(void) { return card_23() != 0; }     /* AD_STAT */

void sounds_set_up(void)
{
    driver.busy = 0;
    for (int x = 0; x < CHANNELS; x++) {
        channel.spare2[x] = 0;
        channel.sound[x] = 0;
        channel.priority[x] = 0;
    }
    driver.stereo = 0;
    psg_all_off();
    driver.fade = 0;
    driver.playing = 0;
    io_wr(PSG_LFO, 0);
    io_wr(PSG_LFO_CONTROL, 0);
}

void sounds_all_off(void)
{
    for (int x = 0; x < CHANNELS; x++) {
        channel.sound[x] = 0;
        channel.priority[x] = 0;
    }
    driver.fade = 0;
    driver.playing = 0;
    psg_all_off();
    io_wr(PSG_NOISE, 0);
    io_wr(PSG_LFO_CONTROL, 0);
}

void music_fades_out(void)
{
    if (driver.fade != 0) return;
    driver.fade = 1;
    driver.fade_wait = FADE_STEP;
}

/* ---- starting a sound ---- */

static void find_entry(u16 table, u8 n, u8 size)
{
    driver_multiply(n, size);
    set16(driver.entry, table + word(driver.value));
}

/* Where its commands start: from the list at driver.value, which goes on to the next channel's. */
void channel_takes_start(u8 x)
{
    u16 list = word(driver.value);
    channel.at_low[x] = rd(list);
    channel.at_high[x] = rd(list + 1);
    set16(driver.value, list + 2);
}

static void channel_starts(u8 x)
{
    channel_takes_start(x);
    channel_clear(x);
}

/* On channel 7 if that is free or plays the same effect; else on 6, unless what plays there matters more. */
static void effect_starts(void)
{
    u8 x = 6;
    if (channel.sound[7] == 0 || driver.sound == channel.sound[7]) x = 7;
    else if (driver.sound != channel.sound[6] && channel.priority[6] >= channel.priority[7]) x = 7;
    find_entry(EFFECTS, driver.sound, 3);
    u8 priority = rd(word(driver.entry));
    if (priority < channel.priority[x]) return;
    channel.priority[x] = priority;
    channel.sound[x] = driver.sound;
    driver.playing |= 1 << x;
    set16(driver.value, rd16(word(driver.entry) + 1));
    channel_starts(x);
    psg_full_volume();
}

/* It has to matter as much as what plays on either. */
static void effect_starts_on_both(void)
{
    find_entry(EFFECTS, driver.sound, 3);
    u8 priority = rd(word(driver.entry));
    if (priority < channel.priority[6] || priority < channel.priority[7]) return;
    channel.priority[6] = channel.priority[7] = priority;
    channel.sound[6] = channel.sound[7] = driver.sound;
    driver.playing |= EFFECTS_PLAY;
    set16(driver.value, rd16(word(driver.entry) + 1));
    channel_starts(6);
    channel_starts(7);
    psg_full_volume();
}

static void music_starts(void)
{
    driver.playing |= MUSIC_PLAYS;
    set16(driver.entry, MUSIC + 2 * (driver.sound - FIRST_MUSIC));
    set16(driver.value, rd16(word(driver.entry)));
    for (int x = 0; x < FIRST_EFFECT; x++) {
        channel.sound[x] = driver.sound;
        channel_starts(x);
    }
    driver.fade = 0;
    psg_full_volume();
}

/* When Maria plays, the samples are further on in the ADPCM chip's memory, but for the first 15. */
void voice_of_maria(void)
{
    if (driver.voice_flags & LATE || driver.voice > 0x0E) SET16(bios.bl, PTR(bios.bl) + 0x3FF6);
}

static u16 voice_entry(void)
{
    find_entry(driver.voice_flags & LATE ? LATE_VOICES : VOICES, driver.voice, 6);
    return word(driver.entry);
}

/* False: the one before it doesn't stop yet. */
static bool voice_plays(void)
{
    voice_stop();
    if (voice_sounds()) return false;
    u16 entry = voice_entry();
    SET16(bios.bl, rd16(entry + 1));
    SET16(bios.al, rd16(entry + 3));
    bios.dh = rd(entry + 5);
    bios.dl = 0;
    if (game.character & 1) voice_of_maria();
    if (adpcm_play() != 0) return false;
    driver.voice_flags = 0;
    return true;
}

static void voice_starts(void)
{
    if (!voice_sounds() && !(driver.voice_flags & WAITS)) driver.voice_priority = 0;
    if ((s8)(driver.sound - FIRST_LATE_VOICE) < 0 || (game.stage & 0x7F) < STAGE_6) {
        driver.voice_flags &= ~LATE;
        driver.voice = driver.sound - FIRST_VOICE;
    } else {
        driver.voice_flags |= LATE;
        driver.voice = driver.sound - FIRST_LATE_VOICE;
    }
    u8 priority = rd(voice_entry());
    /* (a late voice always gets through, as LATE counts here too: hardly meant) */
    if (priority >= driver.voice_priority) driver.voice_priority = priority;
    else if (driver.voice_flags == 0) return;
    if (!voice_plays()) driver.voice_flags |= WAITS;
}

void sound_start(u8 sound)
{
    driver.busy = 1;
    switch (sound) {
    case ALL_OFF:
        sounds_all_off();
        break;
    case FADE_OUT:
        music_fades_out();
        break;
    case STEREO:
        driver.stereo = 1;
        break;
    case MONO:
        driver.stereo = 0;
        break;
    default:
        /* while the music of the hero's death plays, only GAME OVER's comes after it */
        if (sound != GAME_OVER && driver.sound == DEATH && driver.playing & 1) break;
        driver.sound = sound;
        if (sound >= FIRST_VOICE) voice_starts();
        else if (sound >= FIRST_MUSIC) music_starts();
        else if (sound >= FIRST_ON_BOTH) effect_starts_on_both();
        else effect_starts();
    }
    driver.busy = 0;
}

/* ---- each frame ---- */

/* The music gets the chip's channel back from an effect, with its own waveform. */
static void effect_ends(u8 x)
{
    io_wr(PSG_SELECT, x - 2);
    driver.at_work = x - 2;
    channel.sound[x] = 0;
    channel.priority[x] = 0;
    driver.playing &= ~(1 << x);
    psg_load_waveform(channel.instrument[x - 2], x - 2);
}

/* The pause silences everything but its own sound; the music goes on after it, the effects don't. */
void sounds_mind_pause(void)
{
    u8 paused = game.holds & 1;
    if (paused == driver.paused) return;
    driver.paused = paused;
    if (paused) {
        psg_all_off();
        voice_stop();
        sound_of_pause();
    } else {
        effect_ends(6);
        effect_ends(7);
        psg_full_volume();
    }
}

void sound_of_pause(void)
{
    sound_start(PAUSE);
}

static void fade_goes_on(void)
{
    if (driver.fade == 0 || --driver.fade_wait != 0) return;
    driver.fade_wait = FADE_STEP;
    if (++driver.fade != FADED) return;
    driver.fade = 0;
    for (int x = FIRST_EFFECT - 1; x >= 0; x--) {
        driver.at_work = x;
        io_wr(PSG_SELECT, x);
        psg_channel_off(x);
    }
    driver.playing &= EFFECTS_PLAY;
}

/* In the video chip's interrupt. */
void sounds_tick(void)
{
    if (driver.busy != 0) return;
    driver.busy++;
    sounds_mind_pause();
    if (driver.paused) {
        if (voice_sounds()) voice_stop();
    } else {
        if (!voice_sounds() && driver.voice_flags & WAITS) voice_plays();
        fade_goes_on();
    }
    for (int x = driver.paused ? FIRST_EFFECT : 0; x < CHANNELS; x++) {
        driver.bit = 1 << x;
        driver.at_work = x;
        if (!(driver.bit & driver.playing)) continue;
        io_wr(PSG_SELECT, x < FIRST_EFFECT ? x : x - 2);
        channel_works(x);
    }
    if (driver.playing == 0) io_wr(PSG_BALANCE, 0);
    driver.busy = 0;
}
