/* The objects' frame: everything in slots $10-$57 moves with the background and does its work. */
#include "objects.h"

bool (*object_works)(u8 x, Regs *r);
long objects_took;
u8 object_at_work;

enum {
    FIRST = OBJECTS_START,
    FIXED = 1, STAYS = 2, SLEEPS_OUTSIDE = 4,        /* obj.flags: doesn't scroll; never removed; works only near the screen */
    WORKS_WHILE_WAITING = 4,                         /* obj.class */
    REMOVED_AT = 0x80, ASLEEP_AT = 0x40,             /* how far past the screen */
};

/* the slowed game: which frames of 8 an object works in, by its class */
static bool skips_this_frame(u8 x)
{
    switch (game.slowed) {
    case 0: return false;
    case 3: return (game.frame & 3) != 0;
    case 2:
        tmp[0] = (obj.class[x] & 0x60) >> 2;
        return rd(0xA166 + (u8)((game.frame & 7) + tmp[0])) != 0;
    default:
        tmp[0] = obj.class[x] & 0x18;
        return rd(0xA146 + (u8)((game.frame & 7) + tmp[0])) != 0;
    }
}

static void move_with_background(u8 x)
{
    u8 layer = obj.layer[x] & 0x7F;
    int at_x = AT_X(x) - (s8)layers.moved_x[layer], at_y = AT_Y(x) - (s8)layers.moved_y[layer];
    obj.x[x] = at_x;
    obj.x_page[x] = at_x >> 8;
    obj.y[x] = at_y;
    obj.y_page[x] = at_y >> 8;
    tmp[0] = (s8)layers.moved_y[layer] < 0 ? 0xFF : 0;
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
    if (!(obj.flags[x] & STAYS) && (gone(AT_X(x), view.left, view.right) || gone(AT_Y(x), 0, 0))) {
        object_clear(x);
        return false;
    }
    object_takes_damage(x);
    if (obj.flags[x] & SLEEPS_OUTSIDE) {
        int at_x = AT_X(x);
        if (at_x < -ASLEEP_AT - view.left || at_x >= 256 + ASLEEP_AT + view.right) return false;
    }
    if (obj.wait[x] != 0) {
        obj.wait[x]--;
        if (!(obj.class[x] & WORKS_WHILE_WAITING)) return false;
    }
    return !skips_this_frame(x);
}

u8 objects_from(u8 x, bool moved)
{
    enum { SLOT_TAKES = 23, OBJECT_TAKES = 240 };    /* cycles, in the original */
    for (; x < SLOTS; x++, moved = false) {
        objects_took += SLOT_TAKES;
        if (obj.kind[x] == 0) continue;
        object_at_work = x;
        bool free_of_time = beyond_the_game(x);
        long spent = accesses, took = objects_took;
        if (!moved && obj.state[x] != 0) {
            if (!(obj.flags[x] & FIXED)) move_with_background(x);
            if (obj.state[x] != 0 && !works(x)) continue;
        }
        objects_took += OBJECT_TAKES;
        Regs r;
        if (!object_works) r = call_regs(0xA313, (Regs){.x = x});
        else if (!object_works(x, &r)) return x;
        x = r.x;
        if (free_of_time) accesses = spent, objects_took = took;
    }
    if ((game.frame & 3) == 0) {
        /* the next of ten colors for all that flickers, every fourth frame */
        colors_set_one(rd(0xA13C + game.flicker_turn), 0);
        if (++game.flicker_turn >= 10) game.flicker_turn = 0;
    }
    return SLOTS;
}

void objects_all_work(void)
{
    objects_from(FIRST, false);
}
