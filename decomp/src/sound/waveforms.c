/* Loading a waveform, a second way: the driver's own transfer instruction. The driver writes one into the work RAM
 * (driver.transfer: from, to, how many, and a return), with the address of the waveform it wants, and runs it
 * there; so for each waveform that has been seen playing there is a routine of its own at the same address.
 * psg_load_waveform (psg.c) does what they do by itself. The numbers are the instruments': their waveforms lie one
 * behind the other. */
#include "sound.h"

static void waveform_to_chip(u8 instrument)
{
    enum { WAVEFORMS = 0xBD11, STEPS = 32 };
    tin(WAVEFORMS + STEPS * instrument, PSG_WAVEFORM, STEPS);
}

void waveform_0_to_chip(void)
{
    waveform_to_chip(0);
}

void waveform_2_to_chip(void)
{
    waveform_to_chip(2);
}

void waveform_3_to_chip(void)
{
    waveform_to_chip(3);
}

void waveform_8_to_chip(void)
{
    waveform_to_chip(8);
}

void waveform_9_to_chip(void)
{
    waveform_to_chip(9);
}

void waveform_10_to_chip(void)
{
    waveform_to_chip(10);
}

void waveform_12_to_chip(void)
{
    waveform_to_chip(12);
}

void waveform_19_to_chip(void)
{
    waveform_to_chip(19);
}

void waveform_21_to_chip(void)
{
    waveform_to_chip(21);
}

void waveform_22_to_chip(void)
{
    waveform_to_chip(22);
}

void waveform_23_to_chip(void)
{
    waveform_to_chip(23);
}

/* (as the one before; the bytes behind it differ) */
void waveform_23_to_chip_too(void)
{
    waveform_to_chip(23);
}

void waveform_25_to_chip(void)
{
    waveform_to_chip(25);
}

void waveform_42_to_chip(void)
{
    waveform_to_chip(42);
}

void waveform_45_to_chip(void)
{
    waveform_to_chip(45);
}

void waveform_75_to_chip(void)
{
    waveform_to_chip(75);
}

void waveform_78_to_chip(void)
{
    waveform_to_chip(78);
}

void waveform_82_to_chip(void)
{
    waveform_to_chip(82);
}
