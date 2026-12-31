/* Ten items in the floor of a room under the stairs (stage 4), all for one spot 48 pixels from the room's left:
 * who stands there with no button or direction pressed gets the five subweapons, who crouches there gets five
 * money bags. They come up one after another, the longer the hero stays. In place of the subweapon Richter has
 * already there is a big heart, and Maria gets five of those. Stage 2 and stage 3 have such items too. */
#include "objects.h"

#define secret obj.param                                     /* 0 to 4 subweapons, 5 to 9 hearts, 10 to 19 money */
#define stays_for obj.timer                                  /* so many frames */
#define frames_left obj.v1
#define cannot_be_hit obj.v11

enum { RICHTER = 0, HEARTS_INSTEAD = 5 };
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it is the hero */
enum { ITEMS = 0xC1D0, SUBWEAPON_ITEMS = 0xC374 };           /* tables: the item of each, and of the hero's subweapon */

void buried_item_s4_works(u8 x)
{
    /* 0 buried_item_s4_set_up, 1 buried_item_s4_waits, 2 buried_item_s4_goes_on */
    run_nth(0xC296, obj.state[x], x);
}

void buried_item_s4_set_up(u8 x)
{
    obj.sheet[x] = 3;
    obj.side[x] = 1;
    obj.life[x] = 0x80;
    obj.state[x]++;
    if (game.character != RICHTER || rd(SUBWEAPON_ITEMS + game.subweapon) == rd(ITEMS + secret[x])) {
        secret[x] += HEARTS_INSTEAD;
    }
    /* its box is where the hero has to be */
    u8 pair = secret[x] << 1;
    obj.box_w[x] = rd(0xC1E4 + pair);
    obj.box_h[x] = rd(0xC1E5 + pair);
    obj.box_x[x] = rd(0xC20C + pair);
    obj.box_y[x] = rd(0xC20D + pair);
    stays_for[x] = rd(0xC1BC + secret[x]);
    frames_left[x] = stays_for[x];
}

void buried_item_s4_waits(u8 x)
{
    if (!buried_item_s4_hero_right(x)) {
        frames_left[x] = stays_for[x];
    } else if (frames_left[x] == 0) {
        obj.state[x]++;
    } else {
        frames_left[x]--;
    }
}

void buried_item_s4_goes_on(u8 x)
{
    /* all buried_item_steps: comes out, goes up, is the item from then on */
    run_nth(0xC234, secret[x], x);
}

/* The hero is in the place, and does what this one is for. */
bool buried_item_s4_hero_right(u8 x)
{
    cannot_be_hit[x] = 0;
    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= HIT_BY_WEAPON) return false;
    /* 0 to 9 hero_stands_idle, 10 to 19 hero_is_crouching */
    return call_regs(go(nth(0xC25C, secret[x])), (Regs){0}).c;
}

bool hero_stands_idle(void)
{
    return obj.state[HERO] == 0 && game.pad == 0;
}
