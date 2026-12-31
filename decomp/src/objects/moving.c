/* What all objects have in common in their slots: empty them, move them by their speed, and send them toward something.
 *
 * Angles go round in 256 steps: 0 to the right, $40 down, $80 to the left, $C0 up. */
#include "objects.h"

enum { FIRST_OBJECT = 0x10, OBJECTS_CLEARED_TO = 0x54 };     /* the slots before are the hero and the weapons */

#define place_x(slot) (obj.x_page[slot] << 8 | obj.x[slot])
#define place_y(slot) (obj.y_page[slot] << 8 | obj.y[slot])

/* ---- an empty slot ---- */

void object_clear(u8 x)
{
    obj.kind[x] = 0;
    obj.state[x] = 0;
    obj.sheet[x] = 0;
    obj.picture[x] = 0;
    set_x(x, 0);
    obj.x_part[x] = 0;
    set_y(x, 0);
    obj.y_part[x] = 0;
    obj.left[x] = 0;
    obj.palette[x] = 0;
    obj.step[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.act[x] = 0;
    obj.layer[x] = 0;
    obj.wait[x] = 0;
    obj.behind[x] = 0;
    obj.param[x] = 0;
    obj.number[x] = 0;
    obj.flags[x] = 0;
    obj.class[x] = 0;
    obj.traits[x] = 0;
    obj.traits2[x] = 0;
    obj.side[x] = 0;
    obj.life[x] = 0;
    obj.score[x] = 0;
    obj.harm[x] = 0;
    obj.hit_by[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.timer[x] = 0;
    obj.v1[x] = 0;
    obj.v2[x] = 0;
    obj.v3[x] = 0;
    obj.v4[x] = 0;
    obj.v5[x] = 0;
    obj.v6[x] = 0;
    obj.v7[x] = 0;
    obj.v8[x] = 0;
    obj.v9[x] = 0;
    obj.weapon[x] = 0;
    obj.hit[x] = 0;
    obj.v10[x] = 0;
    obj.box_x[x] = 0;
    obj.box_w[x] = 0;
    obj.box_y[x] = 0;
    obj.box_h[x] = 0;
    obj.v11[x] = 0;
    obj.palette_kept[x] = 0;
}

void objects_clear(void)
{
    for (u8 x = FIRST_OBJECT; x < OBJECTS_CLEARED_TO; x++) object_clear(x);
}

/* ---- by their speed ---- */

void object_moves(u8 x)
{
    object_moves_x(x);
    object_moves_y(x);
}

void object_moves_x(u8 x)
{
    int part = obj.x_part[x] + obj.speed_x_part[x];
    obj.x_part[x] = part;
    add_x(x, (s8)obj.speed_x[x] + (part >> 8));
}

void object_moves_y(u8 x)
{
    int part = obj.y_part[x] + obj.speed_y_part[x];
    obj.y_part[x] = part;
    add_y(x, (s8)obj.speed_y[x] + (part >> 8));
}

/* The other way, as fast as before. True if it stood still. */
bool turn_speed_x(u8 x)
{
    int speed = obj.speed_x[x] << 8 | obj.speed_x_part[x];
    set_speed_x(x, -speed);
    return speed == 0;
}

void turn_speed_y(u8 x)
{
    set_speed_y(x, -(obj.speed_y[x] << 8 | obj.speed_y_part[x]));
}

/* ---- toward something ---- */

/* It goes at this angle, at the speed in tmp[0] and tmp[1]. */
void set_speed_by_angle(u8 angle, u8 x)
{
    cosine_times(angle);
    set_speed_x(x, PTR(arg[4]));
    sine_times(angle);
    set_speed_y(x, PTR(arg[4]));
}

static u8 angle_to(int to_x, int to_y, u8 x)
{
    SET16(tmp[0], to_x - place_x(x));
    SET16(tmp[2], to_y - place_y(x));
    return angle_of_way();
}

u8 angle_to_hero(u8 x)
{
    return angle_to(place_x(HERO), place_y(HERO), x);
}

/* To a place so far from the hero: tmp[8] and tmp[9] across, tmp[0xA] and tmp[0xB] down. */
u8 angle_to_hero_offset(u8 x)
{
    return angle_to(place_x(HERO) + PTR(tmp[8]), place_y(HERO) + PTR(tmp[0xA]), x);
}

/* To a place of the picture, given the same way. */
u8 angle_to_point(u8 x)
{
    return angle_to(PTR(tmp[8]), PTR(tmp[0xA]), x);
}

/* An angle that follows another: tmp[1] goes to tmp[2] by tmp[0], the shorter way round. */
u8 turn_angle_towards(void)
{
    u8 now = tmp[1], wanted = tmp[2];
    if (now == wanted) return now;
    return (u8)(wanted - now) <= 0x80 ? now + tmp[0] : now - tmp[0];
}
