/* The frogs on the bank of the river (stage 2'). A frog hops along, turns round at a wall, and falls where the
 * ground ends. Some sit down now and then with their mouth open: out comes the tongue, or a puff of breath (blue;
 * of what isn't certain). Both are objects of their own, as long as the frog's mouth is open. New frogs keep coming
 * in from the right. */
#include "objects.h"

enum { FROG = 0x3C };                                        /* kinds; those from the mouth are in a table */
enum { FALLS = 1, HOPS, ATTACKS };                           /* a frog's states */
enum { ON_FLOOR = 1 };                                       /* fall_to_floor */
enum { ITS_SIZE = 0x0A };                                    /* which places it feels at */
enum { SLOTS_FOR_MOUTHS = 0x34, MOUTHS_END = 0x38 };
enum { SLOTS_FOR_FROGS = 0x30, FROGS_END = 0x34 };

/* a frog */
#define which_frog obj.param                                 /* 0 to 7: how it hops, how often it attacks */
#define attacks_in obj.timer                                 /* frames */
#define which_attack obj.v1                                  /* 0 the tongue, 1 its breath */
#define from_mouth obj.v2                                    /* the slot of that */
/* what comes out of its mouth */
#define whose_mouth obj.timer                                /* the frog's slot */
/* who sends them */
#define next_frog_in obj.timer

void frog_works(u8 x)
{
    /* 0 frog_set_up, 1 frog_falls, 2 frog_hops, 3 frog_attacks */
    run_nth(0xD757, obj.state[x], x);
}

void frog_set_up(u8 x)
{
    object_set_up(x, NULL);
    frog_waits_again(x);
}

void frog_waits_again(u8 x)
{
    attacks_in[x] = rd(0xD770 + which_frog[x]);
}

void frog_falls(u8 x)
{
    if (!fall_and_probe(ITS_SIZE, x, NULL)) return;
    obj.state[x]++;
    obj.speed_x[x] = -2;
}

/* It moves on with each new picture. */
void frog_hops(u8 x)
{
    enum { IN_AIR = 0x86, IN_AIR_TOO };                      /* pictures: there it may be over a hole */
    enum { NEVER = 0xFF };
    u8 meets;

    if (animate(x, nth(0xD7D3, which_frog[x])) && obj.picture[x] != IN_AIR && obj.picture[x] != IN_AIR_TOO) {
        bool at_wall = fall_to_floor(ITS_SIZE, x, &meets);
        if (at_wall) {
            turn_speed_x(x);
            obj.left[x] ^= 1;
            return;
        }
        if (!(meets & ON_FLOOR)) {
            obj.speed_x[x] = 0;
            obj.state[x] = FALLS;
            return;
        }
    }
    if (attacks_in[x] == NEVER || --attacks_in[x] != 0) return;
    frog_waits_again(x);
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
}

/* ---- its attack ---- */

static u8 kind_from_mouth(u8 x)
{
    return rd(0xD86D + which_attack[x]);
}

void frog_attacks(u8 x)
{
    /* 0 frog_chooses_attack, 1 frog_opens_mouth, 2 frog_closes_mouth */
    run_nth(0xD82E, obj.step[x], x);
}

void frog_chooses_attack(u8 x)
{
    random_next(NULL);
    which_attack[x] = game.random & 1;
    obj.step[x]++;
}

void frog_opens_mouth(u8 x)
{
    for (u8 slot = SLOTS_FOR_MOUTHS; slot < MOUTHS_END; slot++) {
        if (obj.kind[slot] != 0) continue;
        object_make(kind_from_mouth(x), x, slot);
        obj.left[slot] = obj.left[x];
        whose_mouth[slot] = x;
        from_mouth[x] = slot;
        obj.step[x]++;
        return;
    }
    frog_hops_again(x);
}

void frog_hops_again(u8 x)
{
    obj.state[x] = HOPS;
    obj.step[x] = 0;
}

/* When what came out is gone. */
void frog_closes_mouth(u8 x)
{
    if (obj.kind[from_mouth[x]] != kind_from_mouth(x)) frog_hops_again(x);
}

/* ---- the tongue and the breath: gone when they end, or the frog does ---- */

void frog_tongue_works(u8 x)
{
    enum { FIRST_PICTURE = 0x8A };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_y[x] = 2;
        return;
    }
    if (obj.kind[whose_mouth[x]] != FROG || animation_ended(x, 0xD904)) {
        object_clear(x);
        return;
    }
    obj.box_x[x] = rd(0xD925 + (u8)(obj.picture[x] - FIRST_PICTURE));
}

void frog_breath_works(u8 x)
{
    enum { FIRST_PICTURE = 0x8E };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.kind[whose_mouth[x]] != FROG || animation_ended(x, 0xD963)) {
        object_clear(x);
        return;
    }
    u16 place = 0xD98C + (u8)((obj.picture[x] - FIRST_PICTURE) << 1);
    obj.box_x[x] = rd(place);
    obj.box_y[x] = rd(place + 1);
}

/* ---- who sends them ---- */

/* Nothing to be seen, at the right edge: a frog of any sort every 224 frames, but no more than four at once. */
void frogs_come(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        set_x(x, 0x0120);
        from_the_edge(x);
        next_frog_in[x] = 0x20;
        return;
    }
    if (--next_frog_in[x] != 0) return;
    next_frog_in[x] = 0xE0;
    u8 frog = SLOTS_FOR_FROGS;
    while (obj.kind[frog] != 0) {
        if (++frog >= FROGS_END) return;
    }
    object_clear(frog);
    object_make(FROG, x, frog);
    random_next(NULL);
    which_frog[frog] = game.random & 7;
}
