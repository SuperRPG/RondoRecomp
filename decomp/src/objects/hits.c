/* What the hero and the weapons (slots 0-15) hit. The game compares screen places in single bytes, so only
 * what has its middle on the screen counts; in a wide picture, what has it in the picture. */
#include "view.h"
#include "lifted.h"

enum { WEAPONS = 16, WHIP_TIP = 3 };
/* the high bytes of the places the game keeps in A_2710 and B_26FF, and what it has in B_3BEB and B_3BED */
#define WEAPON_PAGE (&VIEW_RAM[0x10])
#define TARGET_PAGE VIEW_RAM[0x20]
#define HIT_PAGE VIEW_RAM[0x21]
#define TIP_PAGE VIEW_RAM[0x22]

/* the middle of an object's box: an offset from its place, the other way round when it faces left */
static int middle_x(u8 x)
{
    int offset = (s8)A_3930[x];
    B_2001 = A_3930[x];
    if (A_2AC0[x] != 0) {
        B_2001 = -offset;
        offset = (s8)B_2001;
    }
    B_2000 = offset < 0 ? 0xFF : 0;
    return AT_X(x) + offset;
}

static int middle_y(u8 x)
{
    B_2000 = (s8)A_39E0[x] < 0 ? 0xFF : 0;
    return AT_Y(x) + (s8)A_39E0[x];
}

void f_6B_9413_68d7(void)
{
    for (u8 x = 0; x < WEAPONS; x++) {
        if (A_3250[x] == 0) continue;
        int at_x = middle_x(x), at_y = middle_y(x);
        A_2710[x] = at_x;
        A_2720[x] = at_y;
        A_2730[x] = (u8)(at_x >> 8) | (u8)(at_y >> 8);              /* not 0: off the screen */
        if (view.on) {
            WEAPON_PAGE[x] = at_x >> 8;
            A_2730[x] = out_of_sight((s16)at_x) || (u8)(at_y >> 8);
        }
    }
}

static int apart(int a, int b) { return a > b ? a - b : b - a; }

/* One object against all of them: what is hit gets what it hit in A_33B0 and its own work done. */
void f_6B_9466_e749(u8 x, u16 table1, u16 table2, u8 *r_y)
{
    A_33B0[x] = 0;
    u8 unread;
    if (!r_y) r_y = &unread;
    if (A_3250[x] == 0 || (A_3988[x] | A_3A38[x]) == 0) return;
    int at_x = middle_x(x);
    B_26FF = at_x;
    if (view.on ? out_of_sight((s16)at_x) : (u8)(at_x >> 8) != 0) return;
    if (view.on) TARGET_PAGE = at_x >> 8;
    int at_y = middle_y(x);
    B_2700 = at_y;
    if ((u8)(at_y >> 8) != 0) return;
    /* (those of the other side are looked for from the hero's end or the weapons' end) */
    u8 y = (s8)A_3250[x] >= 0 ? WEAPONS - 1 : 0;
    for (;; y--) {
        if ((s8)y < 0) {
            *r_y = y;
            return;
        }
        if (A_3250[y] == 0 || A_2730[y] != 0) continue;
        B_2701 = A_3988[x] + A_3988[y];
        B_2702 = A_3A38[x] + A_3A38[y];
        int from = view.on ? (s16)at_x : B_26FF, to = view.on ? (s16)(WEAPON_PAGE[y] << 8 | A_2710[y]) : A_2710[y];
        if (apart(from, to) < B_2701 && apart(B_2700, A_2720[y]) < B_2702) break;
    }
    A_3880[y] = x;
    B_20DA = y;
    u8 kind = A_3828[y];
    if (kind == 0) {
        f_69_44E0_b3bf();
        *r_y = y;
        return;
    }
    u8 entry = (kind - 1) << 1;
    B_2000 = rd(table1 + entry);
    B_2001 = rd(table2 + entry);
    y = B_20DA;
    call_at_xyc(PTR(B_2000), x, y, (u8)(kind - 1) >> 7);
    *r_y = y;
}

/* Where it was hit is kept for the spark ... */
void f_6B_9568_60e0(u8 x, u8 y)
{
    B_3BEB = B_26FF;
    B_3BEC = B_2700;
    B_3BED = A_2710[WHIP_TIP];
    B_3BEE = A_2720[WHIP_TIP];
    if (view.on) {
        HIT_PAGE = TARGET_PAGE;
        TIP_PAGE = WEAPON_PAGE[WHIP_TIP];
    }
    f_6B_9580_3201(x, y);
}

/* ... which stands between the whip's tip and the middle of what was hit, nearer to that. */
void f_6E_C52B_c3e8(u8 x)
{
    int across = (B_3BED + B_3BEB) >> 1, down = (B_3BEE + B_3BEC) >> 1;
    across = (across + B_3BEB) >> 1;
    if (view.on) {
        int hit = (s16)(HIT_PAGE << 8 | B_3BEB);
        across = (((s16)(TIP_PAGE << 8 | B_3BED) + hit) >> 1) + hit >> 1;
    }
    B_2000 = across;
    B_2001 = down;
    if (B_2754 != 0) return;
    u8 spark = x + 1;
    f_69_59ED_43a0(spark);
    A_2750[spark] = 0x16;
    A_2BC8[spark] = across;
    if (view.on) A_2B70[spark] = across >> 8;
    A_2CD0[spark] = down;
    A_2A68[spark] = 0x7D;
    A_2A10[spark] = 1;
    f_6E_DA63_6bca(0x1A, spark, 0xDA99, 0xDA9A);
}
