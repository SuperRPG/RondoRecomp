/* Things the game keeps few of and moves round from one side of its screen to the other: rain, a row of
 * pillars, what drifts by. A wider picture shows more than one of each (goes_round, view.h). */
#include "view.h"
#include "lifted.h"

Round rounds[0x58];

void goes_round_until(u8 x, int every, int level_end)
{
    rounds[x] = (Round){.kind = A_2750[x], .every = every, .end = level_end};
}

static void put(u8 x, int at)
{
    A_2BC8[x] = at;
    A_2B70[x] = at >> 8;
}

/* The bridge's pillars: three of them, 128 pixels apart, for as many as it has. None past the level's 0780. */
enum { PILLARS_END = 0x0780, PILLARS_ROUND = 3 * 128, PILLAR = 2 };

void f_70_B4C3_4b85(u8 x)
{
    if (A_27A8[x] == 0) {
        f_6A_60E6_4e69(x, NULL);
        return;
    }
    int in_level = A_2BC8[x] + B_3E08;
    B_2000 = in_level;
    u8 page = A_2B70[x] + B_3E96 + (in_level >> 8);
    A_2A68[x] = page >= PILLARS_END >> 8 && (s8)in_level < 0 && !view.on ? 0 : PILLAR;
    goes_round_until(x, PILLARS_ROUND, PILLARS_END);
    s8 camera_moved = B_3E9E;
    int at = AT_X(x);
    if (camera_moved < 0 && at >= 0x120 && at < 0x200) put(x, (at + 0x80 & 0xFF) - 0x100);
    if (camera_moved > 0 && at >= -0x100 && at < -0x20) put(x, (at + 0x80 & 0xFF) + 0x100);
}

/* What drifts by far behind, once every two screens. */
void f_70_B525_43b2(u8 x, u8 *r_y)
{
    u8 y = r_y ? *r_y : LEFTOVER(y);
    f_70_AE89_df7f(x, &y);
    A_2B18[x] = 0x87;
    A_30F0[x] |= 2;
    if (AT_X(x) >= 0x180 && AT_X(x) < 0x200) A_2B70[x] = 0xFF;
    goes_round(x, 512);
    if (r_y) *r_y = y;
}

void f_71_D9EA_cd10(u8 x)
{
    if (A_27A8[x] == 0) {
        f_6A_60E6_4e69(x, NULL);
        A_2B18[x] = 0x10;
        A_2FE8[x] = 0x80;
        A_34B8[x] = x & 3;
        A_2CD0[x] = rd(0xD9E2 + (u8)(x - 0x48));
        return;
    }
    if (A_3040[x] == 0) {
        u8 speed = (A_34B8[x] & 3) << 1;
        A_2DD8[x] = rd(0xDA5A + speed);
        A_2D80[x] = rd(0xDA5B + speed);
        f_69_4060_d05d(x);
    }
    f_71_DA3E_0784(x);
    if (AT_X(x) >= -0x100 && AT_X(x) < -0x80) A_2B70[x] = 1;
    goes_round(x, 512);
}

/* The rain in the forest: a drop starts over at its top, somewhere else. */
void f_70_B308_7d60(u8 x)
{
    if (A_27A8[x] == 0) {
        f_6A_60E6_4e69(x, NULL);
        A_2D80[x] = 0xE8;
        A_2E30[x] = 0x0C;
        return;
    }
    if (B_27B8 < 4 || A_3040[x] != 0) return;
    if (A_34B8[x] == 0) {
        A_34B8[x]++;
        A_2A68[x] = 0x1D;
        return;
    }
    goes_round(x, 256);
    f_69_4045_ef6c(x);
    if ((s8)A_2BC8[x] < 0 && (s8)A_2B70[x] < 0) {
        A_2B70[x]++;
        f_69_5A9A_c478(NULL);
        A_2BC8[x] = (B_2023 & 0x0F) + A_2BC8[x];
    }
    if ((s8)A_2CD0[x] < 0 || A_2C78[x] == 0) return;
    A_2C78[x]--;
    f_69_5A9A_c478(NULL);
    B_2000 = B_2023 & 0x0F;
    A_2CD0[x] -= B_2000;
}
