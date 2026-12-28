/* The objects' frame: everything in slots $10-$57 moves with the background and does its work. */
#include "view.h"
#include "lifted.h"

enum {
    FIRST = 0x10, SLOTS = 0x58,
    FIXED = 1, STAYS = 2, SLEEPS_OUTSIDE = 4,        /* A_30F0: doesn't scroll; never removed; works only near the screen */
    WORKS_WHILE_WAITING = 4,                         /* A_3148 */
    REMOVED_AT = 0x80, ASLEEP_AT = 0x40,             /* how far past the screen */
};

/* the slowed game: which frames of 8 an object works in, by its class */
static bool skips_this_frame(u8 x)
{
    switch (B_3BD8) {
    case 0: return false;
    case 3: return (B_208B & 3) != 0;
    case 2:
        B_2000 = (A_3148[x] & 0x60) >> 2;
        return rd(0xA166 + (u8)((B_208B & 7) + B_2000)) != 0;
    default:
        B_2000 = A_3148[x] & 0x18;
        return rd(0xA146 + (u8)((B_208B & 7) + B_2000)) != 0;
    }
}

static void move_with_background(u8 x)
{
    u8 layer = A_2F38[x] & 0x7F;
    int at_x = AT_X(x) - (s8)A_3E9E[layer], at_y = AT_Y(x) - (s8)A_3EA6[layer];
    A_2BC8[x] = at_x;
    A_2B70[x] = at_x >> 8;
    A_2CD0[x] = at_y;
    A_2C78[x] = at_y >> 8;
    B_2000 = (s8)A_3EA6[layer] < 0 ? 0xFF : 0;
}

/* More than half a screen past an edge. (Only the half of a screen it is in counts: one several screens away
 * may be let be, and what a room change moves about relies on it.) */
static bool gone(int at, int before, int after)
{
    s16 past = at - after, short_of = at + before;
    return past >= 256 ? (u8)past >= REMOVED_AT : short_of < 0 && (u8)short_of < REMOVED_AT;
}

/* Does it work this frame? It may be removed instead. */
static bool works(u8 x)
{
    if (!(A_30F0[x] & STAYS) && (gone(AT_X(x), view.left, view.right) || gone(AT_Y(x), 0, 0))) {
        f_69_59ED_43a0(x);
        return false;
    }
    f_70_A186_af94(x);
    if (A_30F0[x] & SLEEPS_OUTSIDE) {
        int at_x = AT_X(x);
        if (at_x < -ASLEEP_AT - view.left || at_x >= 256 + ASLEEP_AT + view.right) return false;
    }
    if (A_2F90[x] != 0) {
        A_2F90[x]--;
        if (!(A_3148[x] & WORKS_WHILE_WAITING)) return false;
    }
    return !skips_this_frame(x);
}

void f_70_A000_d30f(u8 *r_y)
{
    u8 y = 0;
    for (u8 x = FIRST; x < SLOTS; x++) {
        if (A_2750[x] == 0) continue;
        bool free_of_time = beyond_the_game(x);
        long spent = accesses;
        if (A_27A8[x] != 0) {
            if (!(A_30F0[x] & FIXED)) move_with_background(x);
            if (A_27A8[x] != 0 && !works(x)) continue;
        }
        Regs r = call_regs(0xA313, (Regs){.x = x});
        x = r.x;
        y = r.y;
        if (free_of_time) accesses = spent;
    }
    if ((B_208B & 3) == 0) {
        /* one sound of ten (or none) every fourth frame */
        y = rd(0xA13C + B_270F);
        f_69_4018_3d7d(y, 0);
        if (++B_270F >= 10) B_270F = 0;
    }
    if (r_y) *r_y = y;
}
