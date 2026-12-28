/* Where objects are put, and how far from the hero they are. */
#include "view.h"
#include "lifted.h"

/* How far across from the hero, 255 when either isn't on the screen; carry: to the hero's right (or level). */
u8 f_6A_62CB_25dd(u8 x, bool *r_c)
{
    if (view.on) {
        int apart = AT_X(x) - AT_X(0);
        if (r_c) *r_c = apart >= 0;
        if (apart < 0) apart = -apart;
        return apart < 0xFF ? apart : 0xFF;
    }
    if ((A_2B70[x] | B_2B70) != 0) return 0xFF;
    bool right = A_2BC8[x] >= B_2BC8;
    if (r_c) *r_c = right;
    return right ? A_2BC8[x] - B_2BC8 : B_2BC8 - A_2BC8[x];
}

/* A thing thrown in from past the screen's edge: from where, by its parameter. */
void f_71_C7D6_ed91(u8 x)
{
    f_6A_60E6_4e69(x, NULL);
    A_3250[x] |= 0x80;
    A_2E30[x] = 0xFC;
    A_2E88[x] = 0;
    A_3510[x] = 0x24;
    u8 y = A_3040[x] << 2;
    A_2B70[x] = rd(0xC81E + y);
    A_2BC8[x] = rd(0xC81D + y);
    A_2C78[x] = rd(0xC820 + y);
    A_2CD0[x] = rd(0xC81F + y);
    if (A_34B8[x] != 0) A_2BC8[x] = -A_2BC8[x];
    from_the_edge(x);
}

/* Makes a thing every so often, at the next of a row of places round the screen, a little off by chance. */
void f_71_C901_8275(u8 x)
{
    if (A_27A8[x] == 0) {
        f_6A_60E6_4e69(x, NULL);
        f_71_C909_4713(x);
        return;
    }
    if (--A_34B8[x] != 0) return;
    f_71_C909_4713(x);
    u8 made;
    if (!f_6A_63C8_4fef(&made, NULL)) return;
    A_2750[made] = 0xAF;
    B_2010 = A_3040[made] = A_3040[x];
    u8 place = ((A_3510[x] & 7) << 2) + rd(0xC97A + B_2010);
    A_2BC8[made] = rd(0xCA99 + place);
    A_2B70[made] = rd(0xCA9A + place);
    A_2CD0[made] = rd(0xCA9B + place);
    A_2C78[made] = rd(0xCA9C + place);
    f_69_5A9A_c478(NULL);
    A_2BC8[made] += B_2023 & 7;
    from_the_edge(made);
    f_69_5A9A_c478(NULL);
    A_2CD0[made] += B_2023 & 7;
    A_3510[made] = A_3510[x] & 3;
    A_3510[x]++;
}

/* Comes in from one side or the other, by chance. */
void f_71_CFE2_fcd6(u8 x)
{
    f_6A_60E6_4e69(x, NULL);
    f_69_5A9A_c478(NULL);
    A_34B8[x] = B_2023;
    u8 side = (B_2023 & 1) << 2;
    A_2D80[x] = rd(0xD01E + side);
    A_2DD8[x] = rd(0xD01D + side);
    A_2B70[x] = rd(0xD020 + side);
    f_71_D005_99a5(rd(0xD01F + side), x);
    from_the_edge(x);
}
