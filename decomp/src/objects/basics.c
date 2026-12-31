/* What nearly every object calls: getting its data and its place, a free slot for what it throws, its animation,
 * where the hero is from it, and falling. */
#include "objects.h"

enum { AREA_KINDS = 0x8012 };        /* the address of the area's table: where each kind's data is, from kind 1 on */
enum { TO_THE_RIGHT = 1, BELOW = 2 };                        /* way_to_hero */
/* the slots to look for a free one in */
enum { EFFECTS = 0x20, SHOTS = 0x30, SHOTS_END = 0x40, EXTRAS = 0x50, EXTRAS_END = 0x54 };
enum { GRAVITY = 0x38, FASTEST_FALL = 7 };

/* ---- data and place ---- */

/* What the area says about the object's kind: twelve bytes. On to state 1. */
bool object_set_up(u8 x, u8 *r_y)
{
    u16 its = nth(rd16(AREA_KINDS), obj.kind[x] - 1);
    SET16(arg[0], its);
    obj.harm[x] = rd(its);
    obj.score[x] = rd(its + 1);
    obj.life[x] = rd(its + 2);
    obj.side[x] = rd(its + 3) & 0x0F;
    u8 act = rd(its + 3) >> 3;
    obj.act[x] = act >> 1;
    obj.box_w[x] = rd(its + 4);
    obj.box_h[x] = rd(its + 5);
    obj.sheet[x] = rd(its + 6);
    obj.picture[x] = rd(its + 7);
    obj.flags[x] = rd(its + 8);
    obj.class[x] = rd(its + 9);
    obj.traits[x] = rd(its + 10);
    obj.traits2[x] = rd(its + 11);
    obj.box_x[x] = 0;
    obj.box_y[x] = 0;
    obj.state[x]++;
    if (r_y) *r_y = 11;
    return act & 1;
}

void object_make(u8 kind, u8 from, u8 to)
{
    obj.kind[to] = kind;
    copy_place(from, to);
}

void copy_place(u8 from, u8 to)
{
    obj.x_page[to] = obj.x_page[from];
    obj.x[to] = obj.x[from];
    obj.x_part[to] = obj.x_part[from];
    obj.y_page[to] = obj.y_page[from];
    obj.y[to] = obj.y[from];
    obj.y_part[to] = obj.y_part[from];
}

void copy_place_from(u8 to, u8 from)
{
    copy_place(from, to);
}

/* ---- a free slot, emptied: true, and which ---- */

bool free_slot_from_20(u8 *r_y)
{
    return free_slot_from(EFFECTS, r_y, NULL);
}

bool free_slot_from_30(u8 *r_y, bool *r_z)
{
    return free_slot_from(SHOTS, r_y, r_z);
}

bool free_slot_from(u8 from, u8 *r_y, bool *r_z)
{
    u8 slot = from;
    bool found;
    while (!(found = obj.kind[slot] == 0) && ++slot < SHOTS_END) {}
    if (r_y) *r_y = slot;
    if (r_z) *r_z = found || slot == SHOTS_END;
    return found && slot_taken(slot);
}

bool free_slot_from_50(u8 *r_y)
{
    u8 slot = EXTRAS;
    bool found;
    while (!(found = obj.kind[slot] == 0) && ++slot < EXTRAS_END) {}
    if (r_y) *r_y = slot;
    return found && slot_taken(slot);
}

bool slot_taken(u8 y)
{
    object_clear(y);
    return true;
}

/* ---- animation ---- */

/* A step of the animation at arg[0]: pairs of how many frames and which picture, 0 at the end; then it starts
 * over. True when it has gone on to another picture; *r_z at the end. */
bool animate_step(u8 x, u8 *r_a, bool *r_z)
{
    bool changes = false, ended = false;
    if (obj.anim_wait[x] != 0) {
        obj.anim_wait[x]--;
    } else {
        u16 at = PTR(arg[0]) + (u8)(obj.anim_at[x] << 1);
        u8 frames = rd(at);
        if (frames == 0) {
            ended = true;
            obj.anim_at[x] = 0;
        } else {
            changes = true;
            obj.anim_wait[x] = frames - 1;
            obj.picture[x] = rd(at + 1);
            obj.anim_at[x]++;
        }
    }
    if (r_a) *r_a = ended ? 0 : 0xFF;
    if (r_z) *r_z = ended;
    return changes;
}

/* ---- the hero from here ---- */

/* in pixels; 255 when one of them is above or below the screen */
u8 distance_y(u8 x)
{
    if ((obj.y_page[x] | obj.y_page[HERO]) != 0) return 0xFF;
    u8 its = obj.y[x], heros = obj.y[HERO];
    return its >= heros ? its - heros : heros - its;
}

static bool comes_before(u8 page, u8 at, u8 heros)
{
    return page == 0 ? at < heros : (s8)page < 0;
}

/* Bit 0: the hero is to the right, bit 1: below. */
u8 way_to_hero(u8 x)
{
    tmp[0] = comes_before(obj.x_page[x], obj.x[x], obj.x[HERO]) ? TO_THE_RIGHT : 0;
    return tmp[0] | (comes_before(obj.y_page[x], obj.y[x], obj.y[HERO]) ? BELOW : 0);
}

/* A number that can't be foreseen: how far the hero is, and what is in the slots just now, added up. */
static int add_with(int sum, u8 v)           /* as the processor does it: bit 8 is the carry, */
{
    return (u8)sum + v + (sum >> 8);
}
static int subtract_with(int sum, u8 v)      /* and here that nothing was borrowed */
{
    return add_with(sum, v ^ 0xFF);
}
u8 chance_from_objects(u8 x, bool c)
{
    u8 distance = distance_x(x, &c);
    int sum = distance | c << 8;
    sum = add_with(sum, obj.anim_at[0x10]);
    sum = add_with(sum, obj.anim_wait[0x20]);
    sum = add_with(sum, obj.y[0x11]);
    sum = subtract_with(sum, obj.x_part[0x12]);
    sum = subtract_with(sum, obj.y[0x13]);
    sum = add_with(sum, obj.x[0x14]);
    sum = add_with(sum, obj.kind[0x15]);
    sum = subtract_with(sum, obj.kind[0x16]);
    sum = subtract_with(sum, obj.x_part[0x17]);
    sum = add_with(sum, obj.y[0x30]);
    sum = add_with(sum, obj.kind[0x31]);
    sum = subtract_with(sum, obj.x[0x32]);
    sum = subtract_with(sum, obj.y[0x33]);
    return add_with(sum, obj.act[HERO]) - obj.wait[HERO];
}

/* ---- falling ---- */

void gravity(u8 x)
{
    add_speed_y(x, GRAVITY);
}

/* True when it falls as fast as anything can already. */
bool gravity_to_limit(u8 x)
{
    u8 speed = obj.speed_y[x];
    if ((s8)speed >= FASTEST_FALL) return true;
    gravity(x);
    return LEFTOVER(c);
}

/* ---- */

void play_sound_if_seen(u8 sound, u8 x)
{
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0) return;
    play_sound(sound);
}
