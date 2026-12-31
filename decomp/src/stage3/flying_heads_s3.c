/* What flies at the hero in stage 3: the medusa heads around the bell tower, and the flaming skulls in the cave of
 * candles. */
#include "objects.h"
#include "../hero/hero.h"

/* ---- who sends the medusa heads: an invisible object, while the hero is in its part of the room ---- */

#define next_head_in_high obj.timer
#define next_head_in obj.v1                                  /* frames */

void medusa_heads_s3_come(u8 x)
{
    enum { MEDUSA_HEAD = 0x27 };                             /* a kind */
    enum { HEADS = 0x30, HEADS_END = 0x33 };                 /* slots: three at once at most */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if ((next_head_in_high[x] | next_head_in[x]) != 0) {
        add_pair(&next_head_in_high[x], &next_head_in[x], -1);
        return;
    }
    if (!medusa_heads_s3_in_reach(x)) return;
    for (u8 head = HEADS; head < HEADS_END; head++) {
        if (obj.kind[head] != 0) continue;
        object_clear(head);
        object_make(MEDUSA_HEAD, x, head);
        set_pair(&next_head_in_high[x], &next_head_in[x], 0x80);
        return;
    }
}

/* (It adds the page of this object, not of the hero, to where the hero is; both are on the screen, mostly.) */
bool medusa_heads_s3_in_reach(u8 x)
{
    enum { PARTS = 0xC626 };                                 /* by obj.param: from where to where in the level */

    u16 part = PARTS + (u8)(obj.param[x] << 2);
    u16 at = ((layers.x_page[0] + obj.x_page[x]) << 8) + layers.x[0] + obj.x[HERO];
    return at >= rd16(part) && at < rd16(part + 2);
}

/* ---- a medusa head: across the screen in waves ---- */

#define wave_at obj.timer
#define wave_at_part obj.v1
#define petrifies obj.v2

/* From the side the hero looks at, or from the farther one when they are near the edge. One in eight of those from
 * the right turns who it hits to stone. */
void medusa_head_s3_works(u8 x)
{
    enum { HARM = 0x21, OTHER_COLOR = 0x8D };

    if (obj.state[x] != 0) {
        if (animate(x, 0xC6EF) && (s8)obj.speed_y[x] < 0) obj.picture[x] += 2;
        object_moves_x(x);
        SET16(tmp[0], 0x0240);
        cosine_times(wave_at[x]);
        set_speed_y(x, PTR(arg[4]));
        object_moves_y(x);
        add_pair(&wave_at[x], &wave_at_part[x], 0x0280);
        return;
    }
    object_set_up(x, NULL);
    set_y(x, AT_Y(HERO) + 12);
    if (obj.x[HERO] >= 0xC0 || (obj.x[HERO] >= 0x40 && obj.left[HERO] != 0)) {
        obj.left[x] = 1;
        set_x(x, -0x0010);
        from_the_edge(x);
        set_speed_x(x, 0x0120);
        return;
    }
    set_x(x, 0x0110);
    from_the_edge(x);
    set_speed_x(x, -0x0120);
    if ((chance_from_objects(x, false) & 7) != 0) return;
    obj.harm[x] = HARM;
    petrifies[x] = 1;
    obj.palette[x] = OTHER_COLOR;
}

/* ---- a flaming skull ---- */

#define lights_up_at obj.param                               /* how far across the screen, in steps of $10 */
#define skull_course obj.v1                                  /* an angle */
#define skull_speed obj.v2
#define skull_speed_part obj.v3
#define is_knocked_for obj.v4                                /* frames */
enum { CHASES = 3, IS_KNOCKED };                             /* its states */

static void skull_flies(u8 x)
{
    SET16(tmp[0], skull_speed[x] << 8 | skull_speed_part[x]);
    set_speed_by_angle(skull_course[x], x);
    object_moves(x);
}

void flame_skull_works(u8 x)
{
    flame_skull_is_hit(x);
    /* 0 object_set_up, 1 flame_skull_waits, 2 flame_skull_lights_up, 3 flame_skull_chases, 4 flame_skull_is_knocked */
    run_nth(0xDCD2, obj.state[x], x);
}

void flame_skull_is_hit(u8 x)
{
    if (obj.hit_by[x] < 2 || obj.state[x] == IS_KNOCKED) return;
    obj.state[x] = IS_KNOCKED;
    obj.step[x] = 0;
}

/* Until the camera has brought it to its place. */
void flame_skull_waits(u8 x)
{
    if (obj.x_page[x] == 0 && (obj.x[x] & 0xF0) == lights_up_at[x]) obj.state[x]++;
}

void flame_skull_lights_up(u8 x)
{
    if (!animation_ended(x, 0xDD22)) return;
    obj.side[x] = 2;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

/* Faster and faster, but it turns slowly. */
void flame_skull_chases(u8 x)
{
    enum { FASTEST = 0x0180 };

    animate(x, 0xDD89);
    obj.left[x] = way_to_hero(x) & 1;
    u8 wanted = angle_to_hero(x);
    tmp[0] = 1;
    tmp[1] = skull_course[x];
    tmp[2] = wanted;
    skull_course[x] = turn_angle_towards();
    if (skull_speed[x] == 0 || skull_speed_part[x] < (FASTEST & 0xFF)) {
        add_pair(&skull_speed[x], &skull_speed_part[x], 4);
    }
    skull_flies(x);
}

/* Back, the way it came from. */
void flame_skull_is_knocked(u8 x)
{
    if (obj.step[x] == 0) {
        skull_course[x] = angle_to_hero(x) + 0x80;
        set_pair(&skull_speed[x], &skull_speed_part[x], 0x0180);
        is_knocked_for[x] = 0x14;
        obj.step[x]++;
        return;
    }
    skull_flies(x);
    if (--is_knocked_for[x] != 0) return;
    obj.state[x] = CHASES;
    set_pair(&skull_speed[x], &skull_speed_part[x], 0);
}
