/* The lanterns in the halls at the end of stage 3. Two moths flutter around each; when it is broken its glass flies
 * off burning, what is in it drops, and the moths go for the hero, until they find another lantern. */
#include "objects.h"
#include "../weapons/weapons.h"

enum { LANTERN = 0xC9, SHARD, MOTH, FLAMES = 0x9B, SMALL_FLAMES };       /* kinds */
enum { PICTURES = 6 };                                       /* obj.sheet */
enum { MOTHS = 0x38, MOTHS_END = 0x40 };                     /* slots */

/* ---- a lantern ---- */

#define item_in_lantern obj.param

void moth_lantern_works(u8 x)
{
    enum { SHARDS = 3 };
    u8 piece;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        game.sprite_order = 4;
        moth_lantern_sends_moth(x);
        moth_lantern_sends_moth(x);
        obj.box_h[x] = 0x0C;
        obj.sheet[x] = PICTURES;
        moth_lantern_flickers(x);
        return;
    }
    moth_lantern_flickers(x);
    if (obj.hit_by[x] < AS_WHIP) return;
    mark_gone(x);
    obj.kind[x] = item_in_lantern[x];
    obj.v11[x] = 0x10;                                       /* it can't be taken at once */
    obj.state[x] = 0;
    play_sound(0x19);
    for (int n = 0; n < SHARDS; n++) {
        if (!free_slot_from_30(&piece, NULL)) return;
        object_make(SHARD, x, piece);
        obj.timer[piece] = n;
    }
    if (!free_slot_from_30(&piece, NULL)) return;
    object_make(SMALL_FLAMES, x, piece);
}

void moth_lantern_flickers(u8 x)
{
    animate(x, 0xB7B8);
}

void moth_lantern_sends_moth(u8 x)
{
    u8 moth;

    if (!slot_for_moth(&moth)) return;
    object_make(MOTH, x, moth);
    obj.param[moth] = x;
}

bool slot_for_moth(u8 *r_slot)
{
    u8 slot = MOTHS;
    while (slot < MOTHS_END && obj.kind[slot] != 0) slot++;
    if (r_slot) *r_slot = slot;
    if (slot == MOTHS_END) return false;
    object_clear(slot);
    return true;
}

/* ---- a piece of its glass, with a trail of flames ---- */

void lantern_shard_works(u8 x)
{
    u8 flames;

    if (obj.state[x] == 0) {
        u8 which = obj.timer[x];
        object_set_up(x, NULL);
        obj.sheet[x] = PICTURES;
        obj.picture[x] = rd(0xB80F + which);
        set_speed_x(x, nth(0xB812, which));
        set_speed_y(x, nth(0xB818, which));
        return;
    }
    object_moves_x(x);
    object_moves_y(x);
    gravity_to_limit(x);
    if ((game.frame & 3) != 0) return;
    if (!free_slot_from_20(&flames)) return;
    object_make(FLAMES, x, flames);
    obj.palette[flames] = 0x10;
}

/* ---- a moth ---- */

#define circles_around obj.param                             /* the slot of a lantern, or the hero's */
#define moth_course obj.timer                                /* an angle, in steps of $10 */
#define moth_speed obj.v1
#define moth_speed_part obj.v2
#define heads_for obj.v3                                     /* one of eight places around the lantern */
#define heads_there_for obj.v4                               /* frames */
#define looks_in obj.v10                                     /* frames until it looks for a lantern: 256 */
enum { AT_LANTERN, AT_HERO };                                /* obj.step */

/* Slower where it has to turn, faster straight on: that makes it flutter. */
static void moth_changes_speed(u8 x, bool turns)
{
    enum { SLOWEST = 0x50, FASTEST = 0x0410, CHANGE = 0x20 };

    if (turns) {
        if (moth_speed[x] == 0 && moth_speed_part[x] < SLOWEST) return;
        add_pair(&moth_speed[x], &moth_speed_part[x], -CHANGE);
    } else if (moth_speed[x] >= (FASTEST >> 8) && moth_speed_part[x] >= (FASTEST & 0xFF)) {
        set_pair(&moth_speed[x], &moth_speed_part[x], FASTEST);
    } else {
        add_pair(&moth_speed[x], &moth_speed_part[x], CHANGE);
    }
}

void moth_works(u8 x)
{
    enum { PLACES = 0xB950 };                                /* across and down: 8 at a lantern, 8 at the hero */
    enum { TURNS_BY = 0x10 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = PICTURES;
        obj.class[x] |= 0x78;
        return;
    }
    moth_finds_lantern(x);
    animate(x, 0xB94B);
    obj.left[x] = way_to_hero(x) & 1;
    if (heads_there_for[x] == 0) {
        random_next(NULL);
        heads_there_for[x] = (game.random & 0x0F) + 0x10;
        random_next(NULL);
        heads_for[x] = game.random & 7;
    }
    heads_there_for[x]--;
    SET16(tmp[0], moth_speed[x] << 8 | moth_speed_part[x]);
    set_speed_by_angle(moth_course[x], x);
    object_moves(x);

    u8 center = circles_around[x];
    u16 place = PLACES + (u8)((heads_for[x] + (center == HERO ? 8 : 0)) << 2);
    SET16(tmp[8], AT_X(center) + rd16(place));
    SET16(tmp[0xA], AT_Y(center) + rd16(place + 2));
    u8 wanted = angle_to_point(x);
    tmp[0] = TURNS_BY;
    tmp[1] = moth_course[x];
    tmp[2] = wanted;
    moth_course[x] = turn_angle_towards() & 0xF0;
    moth_changes_speed(x, (u8)(moth_course[x] - wanted + TURNS_BY) >= 2 * TURNS_BY);
}

void moth_finds_lantern(u8 x)
{
    enum { FIRST = 0x10, END = 0x50 };

    if (obj.step[x] == AT_LANTERN) {
        if (obj.kind[circles_around[x]] != 0) return;
        circles_around[x] = HERO;
        looks_in[x] = 0;
        obj.step[x]++;
        return;
    }
    if (--looks_in[x] != 0) return;
    for (u8 slot = FIRST; slot != END; slot++) {
        if (obj.kind[slot] != LANTERN) continue;
        circles_around[x] = slot;
        obj.step[x] = AT_LANTERN;
        return;
    }
}
