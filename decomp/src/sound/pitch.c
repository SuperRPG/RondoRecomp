/* The pitch of a channel's note: slides from note to note, vibrato, and a jitter by random numbers for the rougher
 * effects. Pitches are semitones and 256ths of one. */
#include "sound.h"

enum { BEND_TO = 0xF3 };                                     /* a command: handlers.c */
enum { SWINGS = 0x88BF, RANDOM = 0x908E };                   /* half a turn of the vibrato; numbers */

/* driver.rest, while a pitch is worked out */
#define moved_by driver.rest[0]                              /* how many things have moved it; nobody asks */
#define part_of_step driver.rest[1]                          /* its high byte goes where the divisor was */

static void negate(u8 *pair)
{
    set16(pair, -word(pair));
}

static u16 pitch_of(u8 note, u8 x)
{
    return (note + channel.transpose[x]) * 0x100 + (s8)channel.detune[x];
}

/* At its first tick. */
void note_starts(u8 x)
{
    u16 last = BOTH(pitch, x);
    u16 pitch = pitch_of(driver.command, x) + BOTH(loop_pitch, x) + BOTH(loop_pitch, x + 8);
    set16(driver.rest, last);
    SET_BOTH(pitch, x, pitch);
    channel.vibrato_at[x] = channel.vibrato_waited[x] = 0;
    SET_BOTH(vibrato, x, 0);
    channel.bend_left[x] = channel.bend_in[x];
    if (channel.bend_in[x] != 0) {
        channel.bend_wait[x] = channel.bend_in_wait[x];
        SET_BOTH(pitch, x, channel.bend_in_from_last[x] ? last : pitch - BOTH(bend_in_below, x));
        bend_starts(pitch, x, pitch >> 8);
    }
    psg_pitch(channel.pitch_part[x], x, channel.pitch[x]);
    envelope_starts(x);
    channel.tremolo_at[x] = channel.tremolo_waited[x] = 0;
    SET_BOTH(released, x, 0);
    pitch_moves(x);
}

/* ---- slides ---- */

/* From where it is to there, in channel.bend_left ticks. */
void bend_starts(u8 to_part, u8 x, u8 to)
{
    if (channel.bend_left[x] == 0) return;
    SET_BOTH(bend_target, x, to << 8 | to_part);
    s16 way = BOTH(bend_target, x) - BOTH(pitch, x);
    set16(driver.value, way < 0 ? -way : way);
    driver_divide(channel.bend_left[x]);
    if (way < 0) negate(driver.quotient);
    SET_BOTH(bend_step, x, word(driver.quotient));
}

/* If the command after the note is a slide, the note itself does it. */
void bend_to_next_command(u8 x)
{
    if (channel.bend_left[x] != 0) return;
    command_peek(x);
    if (driver.command != BEND_TO) return;
    channel_skips_peeked();
    channel.bend_wait[x] = driver.args[0];
    channel.bend_left[x] = driver.args[1];
    u16 to = pitch_of(driver.args[2], x);
    bend_starts(to, x, to >> 8);
}

/* (To no effect: the channel's place is kept before this. So the command is read once more, when it does nothing.) */
void channel_skips_peeked(void)
{
    set16(driver.next, word(driver.value));
}

/* ---- each frame ---- */

/* Up and down in straight lines. */
void vibrato_swings(u8 angle, u8 x)
{
    driver_multiply(rd(SWINGS + (angle & 0x3F)), channel.vibrato[x]);
    if (angle & 0x40) negate(driver.value);
}

void pitch_jitters(u8 x)
{
    if (channel.jitter_speed[x] == 0) return;
    u16 random = rd16(RANDOM + channel.jitter_at[x]);
    ADD_BOTH(jitter_at, x, channel.jitter_speed[x]);
    set16(driver.value, word(driver.value) + (random & BOTH(jitter_mask, x)));
}

/* At a tick. */
void pitch_moves(u8 x)
{
    set16(driver.value, 0);
    moved_by = 0;
    if (channel.bend_left[x] != 0) {
        if (channel.bend_wait[x] != 0) {
            channel.bend_wait[x]--;
        } else {
            if (--channel.bend_left[x] != 0) ADD_BOTH(pitch, x, BOTH(bend_step, x));
            else SET_BOTH(pitch, x, BOTH(bend_target, x));
            moved_by++;
        }
    }
    if (channel.vibrato_depth[x] != 0) {
        if (channel.vibrato_waited[x] != channel.vibrato_wait[x]) {
            channel.vibrato_waited[x]++;
        } else {
            if (channel.vibrato[x] < channel.vibrato_depth[x]) ADD_BOTH(vibrato, x, BOTH(vibrato_swell, x));
            channel.vibrato_at[x] += channel.vibrato_speed[x];
            vibrato_swings(channel.vibrato_at[x], x);
            moved_by++;
        }
    }
    if (channel.jitter_speed[x] != 0) {
        pitch_jitters(x);
        moved_by++;
    }
    u16 pitch = BOTH(pitch, x) + word(driver.value);
    psg_pitch(pitch, x, pitch >> 8);
}

/* In a frame without one: the vibrato goes on, and a slide is shown part of the way to its next step. */
void pitch_between_ticks(u8 x)
{
    set16(driver.value, 0);
    moved_by = 0;
    if (BOTH(vibrato, x) != 0 && channel.vibrato_waited[x] == channel.vibrato_wait[x]) {
        channel.vibrato_at[x] += channel.vibrato_speed[x];
        vibrato_swings(channel.vibrato_at[x], x);
        moved_by++;
    }
    set16(driver.value, word(driver.value) + BOTH(pitch, x));
    if (channel.bend_left[x] != 0 && channel.bend_wait[x] == 0) {
        moved_by++;
        bool down = channel.bend_step[x] & 0x80;
        u16 step = BOTH(bend_step, x);
        if (down) step = -step;
        /* half of it in the tick's second half, a quarter in the quarter before that, and so on */
        step >>= 1;
        for (u8 part = channel.tick_part[x]; !(part & 0x80); part <<= 1) step >>= 1;
        set_pair(&driver.divisor, &part_of_step, step);
        set16(driver.value, word(driver.value) + (down ? -step : step));
    }
    if (channel.jitter_speed[x] != 0) {
        pitch_jitters(x);
        moved_by++;
    }
    psg_pitch(driver.value[0], x, driver.value[1]);
}
