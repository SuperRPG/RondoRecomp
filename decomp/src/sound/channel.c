/* A channel of the sound driver, frame by frame: its tempo, its notes and how loud they are.
 *
 * A tick is the driver's unit of time. The tempo says how much of one goes by in a frame, and all lengths are in ticks.
 * When a note's ticks are over, the channel reads its commands up to the next note (commands.c). Volume and pitch are
 * worked out anew in every frame, whether there is a tick or not. */
#include "sound.h"

enum { LOUDEST = 0x1F };

/* channel.envelope */
enum { ENVELOPE_OFF, ENVELOPE_STARTS, ENVELOPE_RISES, ENVELOPE_FALLS, ENVELOPE_FADES };

/* Before a new sound. (A slide of the pan to the right isn't quite stopped: pan_speed is forgotten.) */
void channel_clear(u8 x)
{
    channel.tick_part[x] = 0xFF;                             /* the first tick comes at once */
    channel.tempo[x] = 1;
    channel.tempo_speed[x] = 0;
    channel.ticks_left[x] = 1;
    channel.held_for[x] = 0;
    channel.length[x] = 0;
    channel.gate[x] = channel.usual_gate[x] = 0;
    channel.volume[x] = LOUDEST;
    channel.usual_volume[x] = 0;
    channel.rests[x] = 0;
    channel.release[x] = 0;
    channel.instrument[x] = 0;
    channel.back_low[x] = channel.back_high[x] = 0;
    for (int loop = x; loop < x + 16; loop += 8) {
        channel.loop_count[loop] = 0;
        channel.loop_volume[loop] = 0;
        SET_BOTH(loop_pitch, loop, 0);
    }

    SET_BOTH(quieter, x, 0);
    SET_BOTH(quieter_speed, x, 0);
    pan_put(8, x);
    channel.pan_speed_part[x] = 0;
    channel.tremolo_depth[x] = 0;
    channel.envelope[x] = ENVELOPE_OFF;
    channel.envelope_off[x] = 0;
    channel.attack_time[x] = channel.attack_from[x] = 0;
    channel.decay_time[x] = channel.fade_time[x] = 0;
    channel.sustain[x] = 0;

    channel.transpose[x] = channel.detune[x] = 0;
    channel.bend_in[x] = 0;
    channel.vibrato_part[x] = 0;
    channel.vibrato_depth[x] = 0;
    SET_BOTH(vibrato_swell, x, 0);
    channel.jitter_speed[x] = 0;
    channel.jitter_mask_part[x] = 0;

    channel.spare1[x] = 1;
    channel.spare2[x] = channel.spare3[x] = 0;
}

void channel_place_taken(u8 x)
{
    driver.next[0] = channel.at_low[x];
    driver.next[1] = channel.at_high[x];
}

void channel_place_kept(u8 x)
{
    channel.at_low[x] = driver.next[0];
    channel.at_high[x] = driver.next[1];
}

/* A frame. */
void channel_works(u8 x)
{
    int part = channel.tick_part[x] + (driver.fast & 1 ? 0xFF : channel.tempo[x]);
    channel.tick_part[x] = part;
    if (part < 0x100) {
        if (channel.rests[x]) return;
        note_loudness(x);
        pitch_between_ticks(x);
        return;
    }
    channel_place_taken(x);
    if (--channel.ticks_left[x] == 0) {
        if (channel_reads(x)) {
            driver.playing &= ~driver.bit;
            return;
        }
    } else if (channel.rests[x]) {
        tempo_slides(x);
        volume_slides(x);
        pan_slides(x);
        return;
    } else {
        note_goes_on(x);
    }
    tempo_slides(x);
    bend_to_next_command(x);
    volume_slides(x);
    pan_slides(x);
    if (note_loudness(x)) channel.tremolo_waited[x]++;
}

/* ---- slides, a step each tick ---- */

void tempo_slides(u8 x)
{
    if (channel.tempo_speed[x] == 0) return;
    if (channel.tempo_target[x] == channel.tempo[x]) {
        channel.tempo_speed[x] = 0;
        return;
    }
    bool faster = channel.tempo_target[x] > channel.tempo[x];
    int part = channel.tempo_part[x] + (faster ? channel.tempo_speed[x] : -channel.tempo_speed[x]);
    channel.tempo_part[x] = part;
    if (part > 0xFF) channel.tempo[x]++;
    if (part < 0) channel.tempo[x]--;
}

void volume_slides(u8 x)
{
    if (BOTH(quieter_speed, x) == 0) return;
    if (channel.quieter[x] == channel.quieter_target[x]) SET_BOTH(quieter_speed, x, 0);
    else ADD_BOTH(quieter, x, BOTH(quieter_speed, x));
}

void pan_slides(u8 x)
{
    if (BOTH(pan_speed, x) == 0) return;
    if (channel.pan[x] == channel.pan_target[x]) SET_BOTH(pan_speed, x, 0);
    else ADD_BOTH(pan, x, BOTH(pan_speed, x));
}

/* ---- the notes ---- */

/* Until when the note is there, and until when it is held: all of its length, or so many 16ths of it. */
static void note_lasts(u8 x)
{
    u8 held = channel.length[x];
    channel.ticks_left[x] = held;
    if (channel.gate[x] != 0) {
        driver_multiply_low(channel.gate[x], channel.length[x]);
        held = word(driver.value) >> 4;
        driver.value[1] >>= 4;
        if (held == 0) held = 1;
    }
    channel.held_for[x] = held;
}

/* driver.command: the note; driver.args: its length, how much of that it is held, how loud it is. */
void note_set(u8 x)
{
    channel.length[x] = driver.args[0];
    channel.gate[x] = driver.args[1] & 0x0F;
    channel.volume[x] = (driver.args[2] & 0x0F) + 0x10;
    note_starts(x);
    note_lasts(x);
}

/* The note before goes on, without a new start. */
void command_tie(u8 x)
{
    channel.length[x] = driver.args[0];
    channel.gate[x] = channel.usual_gate[x] = driver.args[1];
    note_lasts(x);
}

void command_rest(u8 x)
{
    channel.rests[x] = 1;
    psg_channel_off(x);
    channel.length[x] = channel.ticks_left[x] = driver.args[0];
    channel.gate[x] = 0;
    channel.held_for[x] = 0;
    channel.volume[x] = 0;
}

/* It has lost all its volume since it was let go. */
static bool note_is_gone(u8 x)
{
    return (u8)(channel.volume[x] - channel.quieter[x]) < channel.released[x];
}

/* A tick that isn't its first. */
void note_goes_on(u8 x)
{
    bool cut_off = false;
    if (channel.held_for[x] != 0) {
        if (--channel.held_for[x] != 0) {
            pitch_moves(x);
            return;
        }
        cut_off = channel.release[x] == 0;
    }
    if (cut_off || note_is_gone(x)) psg_channel_off(x);
    else ADD_BOTH(released, x, channel.release[x]);
    pitch_moves(x);
}

void note_dies_away(u8 x)
{
    if (channel.held_for[x] != 0 || channel.release[x] == 0 || note_is_gone(x)) return;
    ADD_BOTH(released, x, channel.release[x]);
}

/* ---- how loud ---- */

/* True: the tremolo waits still. */
bool note_loudness(u8 x)
{
    u16 swing = 0;
    note_dies_away(x);
    if (channel.volume[x] == 0) return false;
    if (channel.tremolo_depth[x] != 0) {
        if (channel.tremolo_waited[x] != channel.tremolo_wait[x]) {
            volume_adds_up(0, x);
            return true;
        }
        channel.tremolo_at[x] += channel.tremolo_speed[x];
        s8 at = channel.tremolo_at[x];
        swing = (u8)(at < 0 ? -at : at);
        for (int n = channel.tremolo_depth[x]; n > 0; n--) swing <<= 1;
    }
    volume_adds_up(swing >> 8, x);
    return false;
}

/* The note's volume, less what the envelope, the channel's volume, its dying away, the tremolo and the fade-out take
 * off, and with what the loops have added. */
void volume_adds_up(u8 tremolo, u8 x)
{
    driver.value[0] = tremolo;
    envelope_moves(x);
    u8 volume = channel.volume[x] - channel.envelope_off[x] - channel.quieter[x] - channel.released[x] - tremolo;
    if (x < FIRST_EFFECT) volume -= driver.fade;
    volume += channel.loop_volume[x] + channel.loop_volume[x + 8];
    if ((s8)volume < 0) volume = 0;
    else if (volume > LOUDEST) volume = LOUDEST;
    psg_volume(volume, x);
}

void envelope_starts(u8 x)
{
    channel.envelope[x] = ENVELOPE_STARTS;
}

/* It rises to the full volume, falls to where it is sustained, and fades from there. */
void envelope_moves(u8 x)
{
    u8 now = channel.envelope[x];
    if (now == ENVELOPE_STARTS) {
        channel.envelope[x] = ENVELOPE_RISES;
        channel.envelope_off[x] = channel.attack_from[x];
        if (channel.attack_time[x] != 0) {
            channel.envelope_wait[x] = channel.attack_time[x];
            return;
        }
        channel.envelope[x] = ENVELOPE_FALLS;
        channel.envelope_wait[x] = channel.decay_time[x];
        return;
    }
    if (now < ENVELOPE_RISES || now > ENVELOPE_FADES || --channel.envelope_wait[x] != 0) return;
    if (now == ENVELOPE_RISES) {
        if (--channel.envelope_off[x] != 0) {
            channel.envelope_wait[x] = channel.attack_time[x];
            return;
        }
        channel.envelope[x] = ENVELOPE_FALLS;
        channel.envelope_wait[x] = channel.decay_time[x];
        return;
    }
    channel.envelope_off[x]++;
    if (now == ENVELOPE_FALLS && channel.envelope_off[x] != channel.sustain[x]) {
        channel.envelope_wait[x] = channel.decay_time[x];
        return;
    }
    /* (it never ends, though it was to: the original compares the wrong thing) */
    channel.envelope[x] = ENVELOPE_FADES;
    channel.envelope_wait[x] = channel.fade_time[x];
}
