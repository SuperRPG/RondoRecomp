/* What the sound driver tells the sound chip, and its arithmetic. */
#include "sound.h"

/* The periods of the notes; the waveforms, 32 steps each; the two sides' volumes for each place of the pan. */
enum { PERIODS = 0x8F8E, WAVEFORMS = 0xBD11, PANS_MONO = 0x87AC, PANS_STEREO = 0x87BC };

void psg_all_off(void)
{
    for (int x = FIRST_EFFECT - 1; x >= 0; x--) {
        driver.at_work = x;
        io_wr(PSG_SELECT, x);
        io_wr(PSG_CONTROL, 0);
    }
    io_wr(PSG_BALANCE, 0);
}

void psg_full_volume(void)
{
    io_wr(PSG_BALANCE, 0xFF);
}

/* ---- the channel at work ---- */

void psg_channel_off(u8 x)
{
    channel.envelope_off[x] = SILENCE;
    channel.envelope[x] = 0;
    if (effect_has_it(x)) return;
    io_wr(PSG_CONTROL, 0);
    io_wr(PSG_PAN, 0);
}

void psg_load_waveform(u8 instrument, u8 x)
{
    if (instrument == NOISE || effect_has_it(x)) return;
    io_wr(PSG_PAN, 0);
    io_wr(PSG_CONTROL, 0);
    io_wr(PSG_CONTROL, 0x40);                                /* starts at the waveform's first step */
    io_wr(PSG_CONTROL, 0);
    /* (the original makes itself an instruction for the transfer, and runs it there) */
    waveform_find(instrument);
    driver.transfer = 0xD3;
    set16(driver.transfer_to, PSG_WAVEFORM);
    set16(driver.transfer_size, 32);
    driver.transfer_end = 0x60;
    tin(word(driver.transfer_from), PSG_WAVEFORM, 32);
    psg_channel_waits();
}

void waveform_find(u8 instrument)
{
    set16(driver.transfer_from, WAVEFORMS + 32 * instrument);
}

void psg_channel_waits(void)
{
    io_wr(PSG_CONTROL, 0);
}

/* Between two notes: in a straight line from one's period to the next one's. */
void psg_pitch(u8 part, u8 x, u8 note)
{
    if (effect_has_it(x)) return;
    driver.rest[1] = part;
    if (channel.instrument[x] == NOISE) {
        io_wr(PSG_NOISE, 0x80 | ((note - 1) & 0x1F));
        return;
    }
    u16 at = PERIODS + (u8)(note << 1);
    driver_multiply(rd(at) - rd(at + 2), part);
    io_wr(PSG_NOISE, 0);
    u16 period = rd16(at) - driver.value[1];
    io_wr(PSG_PERIOD, period);
    io_wr(PSG_PERIOD_HIGH, period >> 8);
}

void psg_volume(u8 volume, u8 x)
{
    if (effect_has_it(x)) return;
    io_wr(PSG_CONTROL, volume != 0 ? 0x80 | volume : 0);
    io_wr(PSG_PAN, rd((driver.stereo ? PANS_STEREO : PANS_MONO) + channel.pan[x]));
}

/* ---- arithmetic, in driver.value ---- */

void driver_multiply(u8 a, u8 b)
{
    driver.rest[0] = 0;
    set16(driver.value, a * b);
}

/* only the low half of a */
void driver_multiply_low(u8 a, u8 b)
{
    driver_multiply(a & 0x0F, b);
}

/* driver.value by a number, to driver.quotient. (Wrong for more than 128: where the rest gets a ninth bit, it is taken
 * away twice.) */
void driver_divide(u8 by)
{
    u16 number = word(driver.value), rest = 0, quotient = 0;
    for (int n = 0; n < 16; n++) {
        rest = rest << 1 | number >> 15;
        number <<= 1;
        quotient <<= 1;
        if (rest < by) continue;
        if ((u8)rest < by) rest -= 0x100;
        rest -= by;
        quotient++;
    }
    set16(driver.value, 0);
    set16(driver.rest, rest);
    driver.divisor = by;
    set16(driver.quotient, quotient);
}
