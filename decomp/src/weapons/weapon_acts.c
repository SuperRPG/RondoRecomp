/* What a weapon does, step by step, and the odds and ends its code is made of.
 * An act is a list of pictures and of how many frames each is shown; it stops at its end or starts over. The hero's
 * acts work the same way. The box a weapon strikes with goes by its picture. */
#include "weapons.h"

enum { ACT_ENDED = 0xFF, ACT_REPEATS = 0xFE };               /* in place of the frames, at the end of an act */

enum { BOX_OF_PICTURE = 0xDD56, BOXES = 0xDDE8 };            /* a box: middle and half its size, x and y each */

/* ---- acts ---- */

/* False when the act has ended (or shows nothing). */
bool weapon_act_goes_on(u8 x, u16 acts)
{
    return !weapon_act_step(x, acts);
}

bool weapon_act_ended(u8 x, u16 acts)
{
    weapon_act_step(x, acts);
    return obj.wait[x] == ACT_ENDED;
}

bool weapon_act_step(u8 x, u16 acts)
{
    if (obj.wait[x] == ACT_ENDED) return true;
    if (--obj.wait[x] != 0) return weapon_act_picture(x, weapon_act_find(x, acts));
    act_step[x]++;
    return weapon_act_show(x, acts);
}

void weapon_act_start(u8 act, u8 x, u16 acts)
{
    obj.act[x] = act;
    weapon_act_restart(x, acts);
}

void weapon_act_restart(u8 x, u16 acts)
{
    act_step[x] = 0;
    weapon_act_show(x, acts);
}

bool weapon_act_show(u8 x, u16 acts)
{
    u8 at = weapon_act_find(x, acts);
    u8 frames = rd(PTR(tmp[0]) + at);
    obj.wait[x] = frames;
    if (frames == ACT_ENDED) return true;
    if (frames == ACT_REPEATS) {
        weapon_act_restart(x, acts);
        return LEFTOVER(z);
    }
    return weapon_act_picture(x, at);
}

/* takes the list in tmp[0], tmp[1] */
bool weapon_act_picture(u8 x, u8 at)
{
    obj.picture[x] = rd(PTR(tmp[0]) + (u8)(at + 1));
    return obj.picture[x] == 0;
}

/* Where its step is in the act's list; gives the list in tmp[0], tmp[1]. */
u8 weapon_act_find(u8 x, u16 acts)
{
    SET16(tmp[0], nth(acts, obj.act[x]));
    return act_step[x] << 1;
}

/* ---- Richter's: the box it strikes with ---- */

void weapon_strikes(u8 x)
{
    obj.side[x] = 1;
    weapon_box_by_picture(x);
}

void weapon_box_by_picture(u8 x)
{
    u8 box = rd(BOX_OF_PICTURE + obj.picture[x]);
    weapon_box_set(box, x, box == 0);
}

/* Without a box it can't hit anything. */
void weapon_box_set(u8 box, u8 x, bool none)
{
    if (none) {
        obj.side[x] = 0;
        return;
    }
    u16 at = BOXES + (u8)(box << 2);
    obj.box_x[x] = rd(at);
    obj.box_y[x] = rd(at + 1);
    obj.box_w[x] = rd(at + 2);
    obj.box_h[x] = rd(at + 3);
}

/* ---- Richter's: places and speeds ---- */

/* At its speed, and with the room as the camera goes; but not on the river to the falls. */
void weapon_moves(u8 x)
{
    if (layers.background != WATERFALL) weapon_scrolls(x);
    object_moves_yx(x);
}

void weapon_at_hero(u8 x)
{
    SET16(tmp[0], AT_X(HERO));
    SET16(tmp[2], AT_Y(HERO));
    weapon_at_place(x);
}

/* takes the place in tmp[0] to tmp[3] */
void weapon_at_place(u8 x)
{
    set_x(x, PTR(tmp[0]));
    set_y(x, PTR(tmp[2]));
}

/* a new one in slot `other`, where x is */
void weapon_new_at(u8 x, u8 other)
{
    object_clear(other);
    set_x(other, AT_X(x));
    set_y(other, AT_Y(x));
}

u8 weapon_angle_to(u8 x, u8 target)
{
    SET16(tmp[0], AT_X(target) - AT_X(x));
    SET16(tmp[2], AT_Y(target) - AT_Y(x));
    return angle_of_way();
}

void weapon_speed_by_side(u8 x)
{
    if (obj.left[x] != 0) turn_speed_x(x);
}

/* (Nobody calls these two.) */
void weapon_turns_x(u8 x)
{
    turn_speed_x(x);
}

void weapon_turns_y(u8 x)
{
    turn_speed_y(x);
}

/* ---- both heroes' ---- */

/* When the room changes: all of them, but the whip that is being swung. */
void weapons_clear_but_whip(void)
{
    for (u8 x = EFFECTS; x < WEAPONS_END; x++) {
        if (x == WHIP_SLOT && obj.kind[x] == 1) x++;
        object_clear(x);
    }
    game.slowed = 0;
    hero.kept_select = 0;
    hero.kept_buttons = 0;
}

void maria_crash_flashes(u8 number)
{
    colors_flash(number, 3);
}
