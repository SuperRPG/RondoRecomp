/* Objects with more to them than their own slot: parts they make beside themselves, and things that find one another by
 * slot. The rooms' lists give each object its slot so that nothing is in another's way on the game's own screen. A wide
 * picture has more of them at once, and one whose place is taken goes to another (spawn.c): this says which can, and
 * how much room they need there. */
#include "objects.h"
#include "view.h"

enum { OTHERS = 0xFF };              /* `after`: as many as its parameter says */

static const struct { u8 area, kind, before, after, goes; } PARTS[] = {
    {0x00, 0x25, 1, 0, ANYWHERE},           /* the armor, after its shield (stage 2) */
    {0x00, 0x33, 0, 7, WITH_ITS_PARTNER},   /* the eye: its pupil and six orbs; its parameter is its basket's slot */
    {0x00, 0x47, 7, 0, ANYWHERE},           /* the basket, at the end of its chain */
    {0x04, 0x24, 0, 1, ANYWHERE},           /* the guard and the spear (stage 3) */
    {0x04, 0x3C, 0, 0, NOWHERE},            /* the skulls that turn, side by side */
    {0x04, 0x3F, 0, 0, NOWHERE},            /* the lifts and their chains know each other's slots */
    {0x04, 0x43, 0, 1, NOWHERE},            /* and the rock over them */
    {0x04, 0x44, 0, 0, NOWHERE},
    {0x08, 0x26, 0, OTHERS, ANYWHERE},      /* the pillar of skulls (stage 2') */
    {0x08, 0x2C, 0, 1, ANYWHERE},           /* the swordsman and the sword */
    {0x10, 0x22, 0, 1, ANYWHERE},           /* the skeleton with the barrel (stage 1) */
    {0x10, 0x24, 0, 2, ANYWHERE},           /* the golem and its legs */
    {0x10, 0x35, 0, 7, NOWHERE},            /* the giant flower */
    {0x10, 0x49, 0, 1, ANYWHERE},           /* the ghost and its ball */
    {0x14, 0x2C, 3, 3, NOWHERE},            /* the giant skull, its eyes and the little ones (stage 3') */
    {0x14, 0x40, 0, 9, NOWHERE},            /* the bone dragon: its bones go by one table of angles */
    {0x14, 0x46, 0, 1, ANYWHERE},           /* the grave keeper and the fist */
    {0x18, 0x22, 0, 9, NOWHERE},            /* the bone dragon (stage 4) */
    {0x18, 0x25, 0, 7, ANYWHERE},           /* the eye */
    {0x18, 0x2B, 0, 11, BY_SIXTEENS},       /* the arm that swings */
    {0x18, 0x36, 1, 0, ANYWHERE},           /* the armor, after its shield */
    {0x18, 0x43, 7, 0, ANYWHERE},           /* the ball at the end of its chain */
    {0x18, 0x52, 0, OTHERS, ANYWHERE},      /* the pillar of skulls */
    {0x18, 0x59, 0, 0, NOWHERE},            /* the powder keg, which blows up a wall */
    {0x26, 0x23, 0, 1, ANYWHERE},           /* the skeleton with the mace (stage 5) */
    {0x26, 0x39, 0, 1, ANYWHERE},           /* the rifleman and the shot */
    {0x26, 0x3B, 0, 0, NOWHERE},            /* the beam in the ship's hold: three side by side */
    {0x26, 0x3C, 0, 0, NOWHERE},
    {0x26, 0x3D, 0, 0, NOWHERE},            /* the painting, whose pieces have slots of their own */
    {0x26, 0x41, 0, 15, NOWHERE},           /* the armor with the flail, whose links go by one table of angles */
    {0x28, 0x21, 0, 0, NOWHERE},            /* the statues that sink know each other's slots (stage 4') */
    {0x28, 0x44, 0, 0, NOWHERE},            /* the skeletons behind the trees */
    {0x28, 0x45, 0, 0, NOWHERE},
    {0x2A, 0x2B, 0, 1, ANYWHERE},           /* the swordsman and the sword (stage 5') */
    {0x2A, 0x2F, 0, 1, ANYWHERE},           /* the guard and the spear */
    {0x2A, 0x31, 1, 0, ANYWHERE},           /* the armor, after its shield */
    {0x2A, 0x3C, 0, 7, ANYWHERE},           /* the eye */
    {0x2C, 0x21, 0, 3, ANYWHERE},           /* a section of the bridge that falls (stage 7) */
    {0x2C, 0x2A, 0, 11, NOWHERE},           /* the pendulums know each other's slots */
    {0x2C, 0x47, 0, 1, ANYWHERE},           /* the skeleton that crawls, and its head */
    {0x2C, 0x4D, 0, 1, ANYWHERE},           /* the armor and its sword */
    {0x2C, 0x52, 0, 6, NOWHERE},            /* the mirrors and their images */
};

Parts parts_of(u8 kind, u8 param)
{
    for (int n = 0; n < (int)(sizeof PARTS / sizeof *PARTS); n++)
        if (PARTS[n].kind == (kind & 0x7F) && PARTS[n].area == game.area)
            return (Parts){PARTS[n].before, PARTS[n].after == OTHERS ? param & 0x7F : PARTS[n].after, PARTS[n].goes};
    return (Parts){0, 0, ANYWHERE};
}

/* Is the slot another one's, though it may be empty just now? */
bool slot_is_kept(u8 slot)
{
    for (int x = OBJECTS_START; x < SLOTS; x++) {
        if (obj.kind[x] == 0 || x == slot) continue;
        Parts its = parts_of(obj.kind[x], 0);                /* (the skulls of a pillar are there themselves) */
        if (slot >= x - its.before && slot <= x + its.after) return true;
    }
    return false;
}
