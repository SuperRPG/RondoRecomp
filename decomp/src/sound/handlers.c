/* The commands in a sound's data. A channel reads them up to its next note (commands.c), or to the end.
 *
 *     $00-$5F        a note: its length follows
 *     $80-$DF        the same notes, as long as the one before
 *     $60-$6F        how much of their length the notes to come are held, in 16ths
 *     $70-$7F        how loud they are
 *     $E0, $E1       a rest; the note goes on (channel.c)
 *     $E2, $E3       instrument, pan
 *     $E4, $E5       vibrato, jitter
 *     $E6-$E9        two loops, one inside the other: start and end of each
 *     $EA, $EB       tempo, and a slide to another
 *     $EC, $ED       transposition, tremolo
 *     $EE, $EF       volume, and a slide to another
 *     $F0, $F1       every note slides in: from the one before, from below
 *     $F2, $F3       detuning; the note before this slides to another (pitch.c)
 *     $F6, $F7       a part that is played twice, with two endings
 *     $F8, $F9       the pan slides; the vibrato grows
 *     $FA, $FB       envelope, dying away
 *     $FD, $FE, $FF  goes on elsewhere; plays a part from elsewhere; back from there, or the end
 *
 * $ED, $F0, $F9 and $FD are in no sound's data, and $EB only in $47's. $F4, $F5 and $FC do nothing. */
#include "sound.h"

/* Pairs: frames for a step, and how much is off at first. Frames for a step. How many bytes each command from $E0 on
 * takes. */
enum { ENVELOPE_RISES = 0x8D31, ENVELOPE_TIMES = 0x8D51, ARGUMENTS = 0xB7A2 };

/* ---- reading ---- */

static u8 next_byte(u8 *place)
{
    u8 value = rd(word(place));
    set16(place, word(place) + 1);
    return value;
}

/* To driver.command and driver.args. */
static void read_from(u8 *place, u8 x)
{
    driver.command = next_byte(place);
    u8 length = command_length(driver.command, x);
    for (int n = 0; n < length; n++) driver.args[n] = next_byte(place);
}

void command_read(u8 x)
{
    read_from(driver.next, x);
}

/* Without going on to it: what comes after it is in driver.value. */
void command_peek(u8 x)
{
    set16(driver.value, word(driver.next));
    read_from(driver.value, x);
}

/* How many bytes follow. A note as long as the last becomes an ordinary one, with its length given. */
u8 command_length(u8 command, u8 x)
{
    if ((command & 0x7F) >= 0x60) return driver.command >= 0xE0 ? rd(ARGUMENTS + driver.command - 0xE0) : 0;
    if (driver.command < 0x80) return 1;
    driver.command &= 0x7F;
    driver.args[0] = channel.length[x];
    return 0;
}

/* ---- where to go on ---- */

static void loop_starts(u8 loop)
{
    channel.loop_low[loop] = driver.next[0];
    channel.loop_high[loop] = driver.next[1];
    channel.loop_count[loop] = 0;
    channel.loop_volume[loop] = 0;
    SET_BOTH(loop_pitch, loop, 0);
}

/* How many times (0: for good); and what each adds to the volume, and to the pitch, in 16ths of a semitone. */
static void loop_ends(u8 loop)
{
    if (driver.args[0] != 0 && ++channel.loop_count[loop] == driver.args[0]) {
        channel.loop_volume[loop] = 0;
        SET_BOTH(loop_pitch, loop, 0);
        return;
    }
    channel.loop_volume[loop] += driver.args[1];
    int higher = (s8)driver.args[2] * 16;
    driver.value[0] = higher >> 8;
    ADD_BOTH(loop_pitch, loop, higher);
    driver.next[0] = channel.loop_low[loop];
    driver.next[1] = channel.loop_high[loop];
}

void command_loop_starts(u8 x)
{
    loop_starts(x);
}

void command_loop_ends(u8 x)
{
    loop_ends(x);
}

void command_loop2_starts(u8 x)
{
    loop_starts(x + 8);
}

void command_loop2_ends(u8 x)
{
    loop_ends(x + 8);
}

void command_repeat_starts(u8 x)
{
    channel.repeat_low[x] = driver.next[0];
    channel.repeat_high[x] = driver.next[1];
    channel.ending[x] = 0;
}

/* Before each of the two endings: the first time on into the first one, then back to the start, then to the second. */
void command_ending(u8 x)
{
    switch (channel.ending[x]) {
    case 0:
        channel.ending[x] = 1;
        return;
    case 1:
        channel.ending[x] = 2;
        channel.ending_low[x] = driver.next[0];
        channel.ending_high[x] = driver.next[1];
        driver.next[0] = channel.repeat_low[x];
        driver.next[1] = channel.repeat_high[x];
        return;
    case 2:
        channel.ending[x] = 1;
        driver.next[0] = channel.ending_low[x];
        driver.next[1] = channel.ending_high[x];
        return;
    }
}

void command_jump(void)
{
    driver.next[0] = driver.args[0];
    driver.next[1] = driver.args[1];
}

void command_call(u8 x)
{
    channel.back_low[x] = driver.next[0];
    channel.back_high[x] = driver.next[1];
    driver.next[0] = driver.args[0];
    driver.next[1] = driver.args[1];
}

/* True: the sound is over. (The original returns past the one that reads the commands then.) */
bool command_return(u8 x)
{
    if (channel.back_low[x] != 0 || channel.back_high[x] != 0) {
        driver.next[0] = channel.back_low[x];
        driver.next[1] = channel.back_high[x];
        channel.back_low[x] = 0;
        channel.back_high[x] = 0;
        return false;
    }
    psg_channel_off(x);
    if (driver.paused) io_wr(PSG_BALANCE, 0);
    if (x >= SHARED) channel.sound[x] = 0;
    if (x >= FIRST_EFFECT) {
        /* the music gets the chip's channel back, with its own waveform */
        channel.priority[x] = 0;
        psg_load_waveform(channel.instrument[x - 2], x);
    }
    return true;
}

/* ---- the sound of it ---- */

void command_instrument(u8 x)
{
    channel.instrument[x] = driver.args[0];
    psg_load_waveform(driver.args[0], x);
}

void command_tempo(u8 x)
{
    channel.tempo[x] = driver.args[0];
}

/* args[1]: what it slides to */
void command_tempo_slide(u8 x)
{
    channel.tempo_speed[x] = driver.args[0];
    channel.tempo_part[x] = 0;
    channel.tempo_target[x] = driver.args[1];
}

void command_transpose(u8 x)
{
    channel.transpose[x] = driver.args[0];
}

void command_detune(u8 x)
{
    channel.detune[x] = driver.args[0];
}

/* How fast something slides: driver.args[0], in 256ths a tick, up or down. */
static void set_speed(u8 *speed, u8 *part, bool down)
{
    *part = down ? -driver.args[0] : driver.args[0];
    *speed = down ? 0xFF : 0;
}

void command_volume(u8 x)
{
    channel.quieter[x] = 0x0F - driver.args[0];
    channel.quieter_part[x] = 0;
}

void command_volume_slide(u8 x)
{
    channel.quieter_target[x] = 0x0F - driver.args[1];
    bool louder = channel.quieter_target[x] < channel.quieter[x];
    set_speed(&channel.quieter_speed[x], &channel.quieter_speed_part[x], louder);
}

void command_pan(u8 x)
{
    if (driver.args[0] != 0) pan_put(driver.args[0], x);
}

void pan_put(u8 place, u8 x)
{
    channel.pan_set[x] = place;
    channel.pan[x] = place;
    channel.pan_part[x] = 0;
}

/* (Which way goes by where the pan was put last, not by where another slide has taken it since.) */
void command_pan_slide(u8 x)
{
    channel.pan_target[x] = driver.args[1];
    set_speed(&channel.pan_speed[x], &channel.pan_speed_part[x], channel.pan_target[x] < channel.pan_set[x]);
}

/* As deep as it gets at its first tick, unless $F9 follows. */
void command_vibrato(u8 x)
{
    channel.vibrato_wait[x] = driver.args[0];
    channel.vibrato_speed[x] = driver.args[1];
    channel.vibrato_depth[x] = driver.args[2];
    channel.vibrato_swell[x] = driver.args[2];
    channel.vibrato_part[x] = 0;
}

/* 16ths a tick. */
void command_vibrato_swell(u8 x)
{
    channel.vibrato_swell[x] = driver.args[0] >> 4;
    channel.vibrato_swell_part[x] = driver.args[0] << 4;
}

void command_tremolo(u8 x)
{
    channel.tremolo_wait[x] = driver.args[0];
    channel.tremolo_speed[x] = driver.args[1];
    channel.tremolo_depth[x] = driver.args[2];
}

void command_jitter(u8 x)
{
    channel.jitter_speed[x] = driver.args[0];
    channel.jitter_mask[x] = driver.args[1];
    channel.jitter_mask_part[x] = driver.args[2];
    SET_BOTH(jitter_at, x, 0);
}

/* From the last note. */
void command_bend_in_from_last(u8 x)
{
    channel.bend_in_from_last[x] = 1;
    channel.bend_in_wait[x] = 0;
    channel.bend_in[x] = driver.args[0];
}

/* From below: so many semitones. */
void command_bend_in(u8 x)
{
    channel.bend_in_from_last[x] = 0;
    channel.bend_in_wait[x] = driver.args[0];
    channel.bend_in[x] = driver.args[1];
    SET_BOTH(bend_in_below, x, driver.args[2] << 8);
}

/* How it rises; how fast it falls and fades, a decimal digit each; and how much is off the volume in between. */
void command_envelope(u8 x)
{
    u16 rise = ENVELOPE_RISES + (u8)(driver.args[0] << 1);
    channel.attack_time[x] = rd(rise);
    channel.attack_from[x] = rd(rise + 1);
    channel.decay_time[x] = rd(ENVELOPE_TIMES + driver.args[1] / 10);
    channel.fade_time[x] = rd(ENVELOPE_TIMES + driver.args[1] % 10);
    channel.sustain[x] = driver.args[2];
}

void command_release(u8 x)
{
    channel.release[x] = driver.args[0];
}
