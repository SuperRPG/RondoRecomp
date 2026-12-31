/* Where objects are put, and how far from the hero they are. */
#include "objects.h"

/* How far across from the hero, 255 when either isn't on the screen; carry: to the hero's right (or level). */
u8 distance_x(u8 x, bool *r_c)
{
    if (view.on) {
        int apart = AT_X(x) - AT_X(0);
        if (r_c) *r_c = apart >= 0;
        if (apart < 0) apart = -apart;
        return apart < 0xFF ? apart : 0xFF;
    }
    if ((obj.x_page[x] | obj.x_page[HERO]) != 0) return 0xFF;
    bool right = obj.x[x] >= obj.x[HERO];
    if (r_c) *r_c = right;
    return right ? obj.x[x] - obj.x[HERO] : obj.x[HERO] - obj.x[x];
}

/* A thing thrown in from past the screen's edge: from where, by its parameter. */
void stone_slab_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.side[x] |= 0x80;
    obj.speed_y[x] = 0xFC;
    obj.speed_y_part[x] = 0;
    obj.v1[x] = 0x24;
    u8 y = obj.param[x] << 2;
    obj.x_page[x] = rd(0xC81E + y);
    obj.x[x] = rd(0xC81D + y);
    obj.y_page[x] = rd(0xC820 + y);
    obj.y[x] = rd(0xC81F + y);
    if (obj.timer[x] != 0) obj.x[x] = -obj.x[x];
    from_the_edge(x);
}

/* Makes a thing every so often, at the next of a row of places round the screen, a little off by chance. */
void sparks_are_made(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        sparks_wait(x);
        return;
    }
    if (--obj.timer[x] != 0) return;
    sparks_wait(x);
    u8 made;
    if (!free_slot_from_30(&made, NULL)) return;
    obj.kind[made] = 0xAF;
    arg[0] = obj.param[made] = obj.param[x];
    u8 place = ((obj.v1[x] & 7) << 2) + rd(0xC97A + arg[0]);
    obj.x[made] = rd(0xCA99 + place);
    obj.x_page[made] = rd(0xCA9A + place);
    obj.y[made] = rd(0xCA9B + place);
    obj.y_page[made] = rd(0xCA9C + place);
    random_next(NULL);
    obj.x[made] += game.random & 7;
    from_the_edge(made);
    random_next(NULL);
    obj.y[made] += game.random & 7;
    obj.v1[made] = obj.v1[x] & 3;
    obj.v1[x]++;
}

/* Comes in from one side or the other, by chance. */
void leaping_fish_s2_set_up(u8 x)
{
    object_set_up(x, NULL);
    random_next(NULL);
    obj.timer[x] = game.random;
    u8 side = (game.random & 1) << 2;
    obj.speed_x[x] = rd(0xD01E + side);
    obj.speed_x_part[x] = rd(0xD01D + side);
    obj.x_page[x] = rd(0xD020 + side);
    leaping_fish_s2_put_at(rd(0xD01F + side), x);
    from_the_edge(x);
}
